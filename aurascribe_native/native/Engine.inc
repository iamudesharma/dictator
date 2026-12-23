// All blocking process operations run off the main queue. Each operation owns its children.
static NSTask *process(NSString *name, NSArray *args) {
  NSTask *p = [NSTask new];
  p.executableURL = [NSURL
      fileURLWithPath:join(NSBundle.mainBundle.executablePath.stringByDeletingLastPathComponent,
                           name)];
  p.arguments = args;
  p.standardError = NSFileHandle.fileHandleWithNullDevice;
  p.standardOutput = NSFileHandle.fileHandleWithNullDevice;
  NSMutableDictionary *env = [NSProcessInfo.processInfo.environment mutableCopy];
  env[@"TMPDIR"] = file(@"tmp");
  env[@"XDG_CACHE_HOME"] = file(@"cache");
  p.environment = env;
  p.currentDirectoryURL = [NSURL fileURLWithPath:file(@"cache")];
  return p;
}
static void terminate(NSTask *p) {
  if (p.running) {
    [p terminate];
    later(1, ^{
      if (p.running)
        kill(p.processIdentifier, SIGKILL);
    });
  }
}
static NSTask *warm;
static NSString *exchange;
static dispatch_queue_t serial;
static NSUInteger lease;
static void retire(void) {
  lease++;
  terminate(warm);
  warm = nil;
  if (exchange)
    [FM removeItemAtPath:exchange error:nil];
  exchange = nil;
}
@interface Engine : NSObject {
@public
  NSString *key, *failure, *bundle, *folder, *published, *prefix;
  NSDictionary *prefs;
  AVAudioFile *track;
  NSTask *child;
  NSPipe *clipGate;
  NSMutableArray *owned;
}
@property(atomic) BOOL cancelled;
@property(atomic) uint64_t peak;
- (NSString *)decode:(NSString *)path;
- (NSString *)gemma:(uint32_t)kind
             source:(NSString *)text
           argument:(NSString *)arg
              audio:(NSString *)path;
- (NSString *)apply:(NSString *)input raw:(BOOL)raw;
@end
@implementation Engine
- (instancetype)init {
  if ((self = [super init])) {
    prefs = D.dictionaryRepresentation;
    key = VAL(model);
    bundle = @"";
    owned = [NSMutableArray array];
  }
  return self;
}
- (void)cancel {
  self.cancelled = YES;
  @synchronized(self) {
    terminate(child);
  }
}
- (NSString *)run:(NSString *)name args:(NSArray *)args {
  NSTask *p = process(name, args);
  NSPipe *pipe = NSPipe.pipe;
  p.standardOutput = pipe;
  if (clipGate && [args.lastObject isEqual:@"recording"])
    p.standardInput = clipGate.fileHandleForReading;
  @synchronized(self) {
    if (self.cancelled)
      return nil;
    child = p;
    NSError *e = nil;
    if (![p launchAndReturnError:&e]) {
      failure = e.localizedDescription;
      return nil;
    }
  }
  self.peak = 0;
  dispatch_queue_t probeQueue = dispatch_queue_create("org.aurascribe.rss", DISPATCH_QUEUE_SERIAL);
  dispatch_source_t probe = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, probeQueue);
  dispatch_source_set_timer(probe, DISPATCH_TIME_NOW, 25 * NSEC_PER_MSEC, 3 * NSEC_PER_MSEC);
  dispatch_source_set_event_handler(probe, ^{
    struct proc_taskinfo info;
    if (p.running &&
        proc_pidinfo(p.processIdentifier, PROC_PIDTASKINFO, 0, &info, sizeof(info)) == sizeof(info))
      self.peak = MAX(self.peak, info.pti_resident_size);
  });
  dispatch_resume(probe);
  __weak Engine *owner = self;
  __weak NSTask *processRef = p;
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 600LL * NSEC_PER_SEC), BG, ^{
    Engine *e = owner;
    NSTask *t = processRef;
    if (e && t && t.running)
      terminate(t);
  });
  NSData *d = [pipe.fileHandleForReading readDataToEndOfFile];
  [p waitUntilExit];
  dispatch_source_cancel(probe);
  dispatch_sync(probeQueue, ^{
                });
  if (self.cancelled)
    return nil;
  if (p.terminationStatus) {
    failure = [NSString stringWithFormat:@"%@ stopped (%d). Check installed weights and audio.",
                                         name, p.terminationStatus];
    return nil;
  }
  return trim(utf(d.bytes, d.length));
}
- (NSString *)retained:(NSString *)path seconds:(unsigned)seconds {
  __block NSString *answer;
  dispatch_sync(serial, ^{
    if (self.cancelled)
      return;
    if (!warm.running) {
      retire();
      NSString *modelDir = weight(@"moonshine").stringByDeletingLastPathComponent;
      if (!modelDir)
        return;
      exchange = temp(@"worker");
      if (!mkdirs(exchange)) {
        exchange = nil;
        return;
      }
      warm = process(@"recognize", @[ @"warm", modelDir, exchange ]);
      if (![warm launchAndReturnError:nil]) {
        retire();
        return;
      }
    }
    NSUInteger generation = ++lease;
    NSString *dest = join(exchange, @"result");
    if (path) {
      NSString *staged = join(exchange, @"next");
      if (![FM copyItemAtPath:path toPath:staged error:nil] ||
          ![FM moveItemAtPath:staged toPath:join(exchange, @"input.wav") error:nil]) {
        retire();
        return;
      }
    } else
      dest = join(exchange, @"ready");
    double deadline = NOW + 120;
    while (![FM fileExistsAtPath:dest]) {
      if (self.cancelled || !warm.running || NOW > deadline) {
        retire();
        return;
      }
      usleep(10000);
    }
    answer = readText(dest);
    if (path)
      [FM removeItemAtPath:dest error:nil];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)seconds * NSEC_PER_SEC), serial, ^{
      if (aura_warm_expire(lease, generation, false, false))
        retire();
    });
  });
  return answer;
}
- (NSString *)decode:(NSString *)path {
  if (aura_engine(BYTES(key)) == 8) {
    NSString *problem = nil;
    NSString *text = appleDecode(path, prefs[@"language"], ^BOOL{ return self.cancelled; }, &problem);
    failure = problem;
    return text;
  }
  NSString *model = weight(key);
  if (!model) {
    failure = @"Select an installed model.";
    return nil;
  }
  NSString *lang = prefs[@"language"] ?: @"en", *hints = prefs[@"hints"] ?: @"",
           *idle = prefs[@"idle"] ?: @"";
  unsigned seconds = aura_idle(BYTES(idle));
  unsigned route = aura_route(BYTES(key), 0, seconds, NO);
  if (route == 5)
    return [self retained:path seconds:seconds];
  if (route == 1)
    return [self gemma:0 source:@"" argument:@"" audio:path];
  unsigned direct = aura_direct(BYTES(key), BYTES(lang), BYTES(hints));
  if (direct == 1)
    return [self run:@"sherpa" args:@[ model.stringByDeletingLastPathComponent, path ]];
  if (direct == 2)
    return [self run:@"inference" args:@[ model, path ]];
  if (route == 2)
    return [self run:@"recognize" args:@[ key, model.stringByDeletingLastPathComponent, path ]];
  NSString *arch = [catalog[key] firstObject][@"architecture"];
  uint8_t buf[8192];
  size_t n = aura_args(BYTES(key), BYTES(arch), BYTES(lang), BYTES(hints), buf, sizeof buf);
  if (!n) {
    failure = @"Invalid vocabulary.";
    return nil;
  }
  NSString *out = temp(@"txt");
  NSMutableArray *args = [@[ @"-m", model ] mutableCopy];
  [args addObjectsFromArray:[utf(buf, n) componentsSeparatedByString:@"\n"]];
  [args addObjectsFromArray:@[ @"-o", out, path ]];
  NSString *cli = aura_hex_runtime(BYTES(key), BYTES(arch)) ? @"transcribe-hex" : @"transcribe";
  NSString *answer = [self run:cli args:args] ? trim(readText(out)) : nil;
  [FM removeItemAtPath:out error:nil];
  return answer;
}
- (NSString *)gemma:(uint32_t)kind
             source:(NSString *)text
           argument:(NSString *)arg
              audio:(NSString *)path {
  NSString *m = path ? weight(@"gemma") : (weight(@"grammar") ?: weight(@"gemma"));
  if (!m) {
    failure = @"Install Gemma first.";
    return nil;
  }
  uint8_t buf[65536];
  size_t n = aura_prompt(kind, BYTES(text), BYTES(arg), buf, sizeof buf);
  if (!n)
    return nil;
  NSMutableArray *parts = [NSMutableArray array];
  if (path) {
    NSData *wav = [NSData dataWithContentsOfFile:path];
    if (!wav)
      return nil;
    [parts addObject:@{@"type" : @"audio", @"blob" : [wav base64EncodedStringWithOptions:0]}];
  }
  [parts addObject:@{@"type" : @"text", @"text" : utf(buf, n)}];
  NSString *input = temp(@"json");
  if (!save(@{@"role" : @"user", @"content" : parts}, input))
    return nil;
  NSString *value =
      [self run:@"gemma" args:@[ path ? @"audio" : @"text", m, input, file(@"cache") ]];
  [FM removeItemAtPath:input error:nil];
  NSDictionary *response = json([value dataUsingEncoding:NSUTF8StringEncoding]);
  NSMutableString *reply = [NSMutableString string];
  for (NSDictionary *r in response[@"content"])
    if (r[@"text"])
      [reply appendString:r[@"text"]];
  if (!reply.length)
    return nil;
  n = aura_reply(kind, BYTES(reply), BYTES(text), buf, sizeof buf);
  return n ? utf(buf, n) : nil;
}
- (NSString *)rewrite:(uint32_t)kind input:(NSString *)text instruction:(NSString *)arg {
  if (![prefs[@"openCode"] boolValue] || !FLAG(openCode) || testing) {
    failure = @"Enable OpenCode in Labs to use this step.";
    return nil;
  }
  uint8_t buffer[65536];
  size_t n = aura_prompt(kind, BYTES(text), BYTES(arg), buffer, sizeof buffer);
  if (!n) {
    failure = @"Text is too long for this rewrite.";
    return nil;
  }
  NSString *response = generateText(utf(buffer, n), ^BOOL {
    return self.cancelled || !FLAG(openCode);
  });
  if (!response.length) {
    failure = @"Check your running OpenCode V2 service and default model.";
    return nil;
  }
  n = aura_reply(kind, BYTES(response), BYTES(text), buffer, sizeof buffer);
  return n ? utf(buffer, n) : nil;
}
// No shell interpolation. Only an explicitly approved program may receive
// text. Unlink the data files before writing and close both on every return.
- (NSString *)externalOutput:(NSString *)text {
  return [self runApprovedProgram:prefs[@"outputScript"]
                         matching:[D dictionaryForKey:@"outputScript"]
                             text:text];
}
- (NSString *)runApprovedProgram:(NSDictionary *)approval
                        matching:(NSDictionary *)allowed
                            text:(NSString *)text {
  NSString *path = approval[@"path"];
  if (!path.length || !EQ(approval, allowed) || ![FM isExecutableFileAtPath:path] ||
      !EQ(sha(path), approval[@"sha"])) {
    failure = @"Choose or reapprove a trusted output script in Output.";
    return nil;
  }
  NSFileHandle *handles[2];
  for (int i = 0; i < 2; i++) {
    NSString *name = temp(@"pipe");
    int fd = open(name.fileSystemRepresentation, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0)
      return nil;
    if (unlink(name.fileSystemRepresentation)) {
      close(fd);
      return nil;
    }
    handles[i] = [[NSFileHandle alloc] initWithFileDescriptor:fd closeOnDealloc:YES];
  }
  NSData *input = [text dataUsingEncoding:NSUTF8StringEncoding];
  if (![handles[0] writeData:input error:nil] || ![handles[0] seekToOffset:0 error:nil])
    return nil;
  NSTask *task = [NSTask new];
  task.executableURL = [NSURL fileURLWithPath:path];
  task.standardInput = handles[0];
  task.standardOutput = handles[1];
  task.standardError = NSFileHandle.fileHandleWithNullDevice;
  task.currentDirectoryURL = [NSURL fileURLWithPath:file(@"tmp")];
  task.environment = @{
    @"PATH" : @"/usr/bin:/bin:/opt/homebrew/bin:/usr/local/bin",
    @"LANG" : @"en_US.UTF-8",
    @"TMPDIR" : file(@"tmp")
  };
  @synchronized(self) {
    if (self.cancelled || ![task launchAndReturnError:nil])
      return nil;
    child = task;
  }
  double deadline = NOW + 10;
  while (task.running) {
    if (self.cancelled || NOW > deadline || handles[1].offsetInFile > 1048576) {
      terminate(task);
      failure = @"Output script cancelled or exceeded its limits.";
      return nil;
    }
    usleep(10000);
  }
  if (task.terminationStatus || self.cancelled || ![handles[1] seekToOffset:0 error:nil])
    return nil;
  NSData *output = [handles[1] readDataOfLength:1048577];
  if (!output.length || output.length > 1048576)
    return nil;
  return trim(utf(output.bytes, output.length));
}
- (NSString *)bloodStage:(uint32_t)kind text:(NSString *)text argument:(NSString *)arg {
  NSString *result = nil;
  if (kind == 11)
    result = [self externalOutput:text];
  else if (kind == 1)
    result = trim(text);
  else if (kind <= 4)
    result = [self rewrite:kind == 3 ? 1 : kind input:text instruction:arg];
  else {
    NSString *rules = kind == 7 ? @""
                      : kind == 8
                          ? (prefs[@"rules"] ?: @"")
                          : [arg stringByReplacingOccurrencesOfString:@"=" withString:@"=>"];
    NSMutableData *d = [NSMutableData dataWithLength:1048576];
    size_t n =
        aura_output(BYTES(text), BYTES(bundle), BYTES(rules), kind == 7, d.mutableBytes, d.length);
    if (n)
      result = utf(d.bytes, n);
  }
  if (result)
    [owned addObject:result];
  return result;
}
- (NSString *)apply:(NSString *)input raw:(BOOL)raw {
  if (!input.length || self.cancelled)
    return nil;
  NSString *profiles = prefs[@"profiles"] ?: @"", *lang = prefs[@"language"] ?: @"en";
  NSMutableData *d = [NSMutableData dataWithLength:profiles.length * 4 + 1024];
  size_t n = aura_plan(BYTES(profiles), BYTES(bundle), raw, NO,
                       aura_numbers(BYTES(key), BYTES(lang), [prefs[@"numbers"] boolValue]),
                       d.mutableBytes, d.length);
  if ([utf(d.bytes, n) hasPrefix:@"error "]) {
    failure = utf(d.bytes, n);
    return nil;
  }
  if (!raw && (EQ(lang, @"en") || [lang hasPrefix:@"en-"] || EQ(key, @"moonshine") || EQ(key, @"tiny.en"))) {
    input = [self cleanEnglish:input];
    if (!input.length) return @"";
  }
  return O(aura_apply(H(self), H(input), d.bytes, n));
}
- (NSString *)cleanEnglish:(NSString *)result {
  unsigned flags = 0, bit = 1;
  for (NSString *option in @[@"fillers", @"autoCorrect", @"dedupe", @"spokenSymbols", @"spokenFormatting", @"smartSpacing"]) {
    if ([prefs[option] boolValue]) flags |= bit;
    bit <<= 1;
  }
  if (!flags) return result;
  NSMutableData *cleaned = [NSMutableData dataWithLength:result.length * 6 + 16];
  size_t length = aura_clean_english(BYTES(result), flags, cleaned.mutableBytes, cleaned.length);
  if (length > cleaned.length) return result;
  return length ? utf(cleaned.bytes,length) : @"";
}
@end
static int benchmark(int argc, const char **argv) {
  if (argc != 4)
    return 64;
  Engine *e = [Engine new];
  e->key = @(argv[2]);
  e->prefs = @{@"language" : @"en"};
  NSString *source = [NSURL fileURLWithPath:@(argv[3])].path;
  if (![FM isReadableFileAtPath:source])
    return 66;
  NSString *t = [e decode:source];
  if (!t.length) {
    NSLog(@"%@", e->failure);
    return 2;
  }
  puts(t.UTF8String);
  return 0;
}
