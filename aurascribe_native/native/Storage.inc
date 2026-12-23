#import "Transfer.inc"
static NSDictionary *tokenItem(void) {
  return @{
    (__bridge id)kSecClass : (__bridge id)kSecClassGenericPassword,
    (__bridge id)kSecAttrService : @"org.aurascribe.native.blood.huggingface",
    (__bridge id)kSecAttrAccount : @"model-access"
  };
}
static NSString *tokenRead(void) {
  NSMutableDictionary *q = [tokenItem() mutableCopy];
  q[(__bridge id)kSecReturnData] = @YES;
  CFTypeRef r = NULL;
  if (SecItemCopyMatching((__bridge CFDictionaryRef)q, &r))
    return nil;
  return [[NSString alloc] initWithData:CFBridgingRelease(r) encoding:NSUTF8StringEncoding];
}
static NSString *inspect(NSString *p) {
  NSData *head = [[NSFileHandle fileHandleForReadingAtPath:p] readDataOfLength:16777216];
  uint8_t out[128];
  size_t n = aura_arch(head.bytes, head.length, [FM attributesOfItemAtPath:p error:nil].fileSize,
                       out, sizeof out);
  return n ? utf(out, n) : nil;
}
static void reveal(NSString *p) { [WS openURL:[NSURL fileURLWithPath:p]]; }
@implementation Host (Storage)
- (void)credentials {
  aura_credentials(H(self));
}
- (void)bloodToken:(NSString *)token {
  token = trim(token);
  NSDictionary *q = tokenItem();
  OSStatus code;
  if (!token.length) {
    code = SecItemDelete((__bridge CFDictionaryRef)q);
    if (code == errSecItemNotFound)
      code = 0;
  } else {
    NSDictionary *data =
        @{(__bridge id)kSecValueData : [token dataUsingEncoding:NSUTF8StringEncoding]};
    code = SecItemUpdate((__bridge CFDictionaryRef)q, (__bridge CFDictionaryRef)data);
    if (code == errSecItemNotFound) {
      NSMutableDictionary *request = q.mutableCopy;
      [request addEntriesFromDictionary:data];
      code = SecItemAdd((__bridge CFDictionaryRef)request, NULL);
    }
  }
  if (code)
    [self bloodNotice:@"Keychain change failed."];
}
- (void)reveal {
  reveal(root);
}
- (void)modelFiles {
  reveal(file(@"models"));
}
- (void)benchmarks {
  reveal(file(@"reports"));
}
- (void)meetingFiles {
  reveal(file(@"meetings"));
}
- (void)captureFiles {
  reveal(file(@"captures"));
}
- (void)diagnostics {
  NSString *p = file(@"reports/diagnostics.json");
  if (save(@{
        @"date" : self.bloodDate,
        @"os" : NSProcessInfo.processInfo.operatingSystemVersionString,
        @"installed" : @(installed().count),
        @"phase" : @(phase),
        @"trusted" : @(AXIsProcessTrusted()),
        @"microphone" : @([self bloodFlag:@"permission"])
      },
           p))
    [WS activateFileViewerSelectingURLs:@[ [NSURL fileURLWithPath:p] ]];
}
- (void)benchmark {
  NSString *p = pick(@"Benchmark 16 kHz mono WAV", shared, NO);
  if (!p || self.busy)
    return;
  NSData *h = [[NSFileHandle fileHandleForReadingAtPath:p] readDataOfLength:12];
  if (!aura_benchmark_input(h.bytes, h.length, [FM attributesOfItemAtPath:p error:nil].fileSize)) {
    [self bloodNotice:@"Choose a WAV up to 8 MiB."];
    return;
  }
  [self bloodAdvance:4];
  [self runClip:p dictation:NO];
}
- (void)exportCommands {
  NSSavePanel *p = NSSavePanel.savePanel;
  p.nameFieldStringValue = @"commands.txt";
  if ([p runModal] == NSModalResponseOK &&
      ![VAL(commands) writeToURL:p.URL atomically:YES encoding:NSUTF8StringEncoding error:nil])
    [self bloodNotice:@"Export failed."];
}
- (void)reloadCommands {
  NSString *p = pick(@"Replace personal commands", root, NO);
  if (!p)
    return;
  NSString *s = readText(p);
  uint8_t out[2048];
  size_t n = aura_validate(BYTES(s), YES, out, sizeof out);
  if (!s || !EQ(utf(out, n), @"OK")) {
    [self bloodNotice:@"Invalid commands."];
    return;
  }
  [D setObject:s forKey:@"commands"];
  [self redraw];
}
- (void)migrate {
  int choice = aura_import_dialog();
  if (!choice)
    return;
  NSMutableDictionary *source =
      [[D persistentDomainForName:@"com.aurascribe.voiceToText"] mutableCopy];
  if (!source) {
    [self bloodNotice:@"Flutter preferences unavailable."];
    return;
  }
  NSMutableDictionary *out = [NSMutableDictionary dictionary];
  NSArray *ids = catalog.allKeys;
  @try {
    id keyboardMap =
        json([source[@"flutter.keyboard_models"] dataUsingEncoding:NSUTF8StringEncoding]);
    if ([keyboardMap isKindOfClass:NSDictionary.class])
      source[@"keyboard"] = keyboardMap;
    for (NSString *k in @[ @"pipelines", @"commands" ]) {
      NSString *p = join(shared, [NSString stringWithFormat:@"output/%@.json", k]);
      if (![FM fileExistsAtPath:p])
        continue;
      NSArray *items = load(p);
      if (![items isKindOfClass:NSArray.class])
        @throw @"invalid";
      for (id r in items) {
        if (![r isKindOfClass:NSDictionary.class])
          @throw @"invalid";
        if (r[@"steps"]) {
          if (![r[@"steps"] isKindOfClass:NSArray.class])
            @throw @"invalid";
          for (id step in r[@"steps"])
            if (![step isKindOfClass:NSDictionary.class])
              @throw @"invalid";
        }
      }
      source[k] = items;
    }
    if (!aura_import_data(H(source), H(out), H(ids)))
      @throw @"invalid";
    NSArray *history = choice == 2 ? load(join(shared, @"history/dictations.json")) : nil;
    if (history) {
      if (![history isKindOfClass:NSArray.class])
        @throw @"invalid";
      for (id row in history)
        if (![row isKindOfClass:NSDictionary.class] || ![row[@"text"] isKindOfClass:NSString.class])
          @throw @"invalid";
    }
    for (NSString *k in out)
      [D setObject:out[k] forKey:k];
    if (history)
      aura_merge_history(H(self), H(history));
    [self redraw];
    [self bloodStatus:@"Settings imported"];
  } @catch (id exception) {
    [self bloodNotice:@"Unable to import these settings."];
  }
}
- (void)importGGUF {
  NSString *p = pick(@"Import GGUF", shared, NO);
  if (!p || self.busy)
    return;
  [self bloodAdvance:4];
  dispatch_async(BG, ^{
    NSString *arch = inspect(p);
    NSString *hash = arch ? sha(p) : nil;
    NSString *k = [@"custom-" stringByAppendingString:hash ?: @""];
    NSString *dir = join(file(@"models/gguf"), k);
    NSString *name = [k stringByAppendingPathExtension:@"gguf"];
    NSString *dest = join(dir, name);
    BOOL ok = hash.length == 64 && mkdirs(dir);
    if (ok) {
      if (![FM fileExistsAtPath:dest]) {
        NSString *stage = temp(@"gguf");
        ok = [FM copyItemAtPath:p toPath:stage error:nil] && EQ(sha(stage), hash) &&
             EQ(inspect(stage), arch) && [FM moveItemAtPath:stage toPath:dest error:nil];
        [FM removeItemAtPath:stage error:nil];
      } else
        ok = EQ(sha(dest), hash);
    }
    NSDictionary *r = ok ? @{
      @"name" : p.lastPathComponent,
      @"id" : k,
      @"filename" : name,
      @"architecture" : arch,
      @"sha256" : hash,
      @"bytes" : @([FM attributesOfItemAtPath:dest error:nil].fileSize)
    }
                         : nil;
    BOOL stored = ok && save(r, join(file(@"models"), [k stringByAppendingPathExtension:@"json"]));
    dispatch_async(UI, ^{
      [self bloodFinish:stored ? nil : @"Unsupported or damaged GGUF."];
      if (stored) {
        catalog[k] = @[ r ];
        aura_model_ready(H(self), BYTES(k));
      }
    });
  });
}
- (void)clearModels {
  [self releaseWorker];
  NSURL *u = [NSURL fileURLWithPath:file(@"models")];
  if (![FM trashItemAtURL:u resultingItemURL:nil error:nil]) {
    [self bloodNotice:@"Trash failed."];
    return;
  }
  if (!mkdirs(file(@"models"))) {
    [self bloodNotice:@"Model folder unavailable."];
    return;
  }
  for (NSString *k in catalog.allKeys)
    if ([k hasPrefix:@"custom-"])
      [catalog removeObjectForKey:k];
  [self redraw];
}
- (void)cancelDownload {
  [transfer cancel];
  [self bloodStatus:@"Pausing download…"];
}
- (void)fetch:(NSString *)k {
  if (weight(k)) {
    aura_model_ready(H(self), BYTES(k));
    return;
  }
  NSDictionary *row = nil;
  for (NSDictionary *r in catalog[k])
    if (!location(r)) {
      row = r;
      break;
    }
  if (!row || !row[@"repo"]) {
    [self bloodNotice:@"Reimport the complete model."];
    return;
  }
  NSString *dest = join(file(@"models"), relative(row));
  if (!mkdirs(dest.stringByDeletingLastPathComponent)) {
    [self bloodNotice:@"Model storage unavailable."];
    return;
  }
  Transfer *download = [Transfer new];
  download->size = [row[@"bytes"] unsignedLongLongValue];
  download->digest = row[@"sha256"];
  download->path = [dest stringByAppendingString:@".partial"];
  if (!EQ(download->path, download->path.stringByResolvingSymlinksInPath)) {
    [self bloodNotice:@"Unsafe model path."];
    return;
  }
  download->have = [FM attributesOfItemAtPath:download->path error:nil].fileSize;
  if (download->have > download->size) {
    [self bloodNotice:@"Unexpected partial file size."];
    return;
  }
  uint64_t freeBytes = [[FM attributesOfFileSystemForPath:root error:nil][NSFileSystemFreeSize]
      unsignedLongLongValue];
  if (aura_download(download->have, download->size, freeBytes, false) == 3) {
    [self bloodNotice:@"Insufficient disk space."];
    return;
  }
  NSString *s = [NSString stringWithFormat:@"https://huggingface.co/%@/resolve/%@/%@", row[@"repo"],
                                           row[@"revision"], row[@"filename"]];
  NSMutableURLRequest *q = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:s]];
  q.timeoutInterval = 120;
  if (download->have)
    [q setValue:[NSString stringWithFormat:@"bytes=%llu-", download->have]
        forHTTPHeaderField:@"Range"];
  NSString *part = download->path;
  download->progress = ^(NSURLSessionTask *t, int percent) {
    dispatch_async(UI, ^{
      if (transfer == t)
        [self bloodStatus:[NSString stringWithFormat:@"%@ · %d%%", k, percent]];
    });
  };
  download->done = ^(NSURLSessionTask *t, BOOL valid) {
    dispatch_async(UI, ^{
      if (transfer != t)
        return;
      transfer = nil;
      if (valid && rename(part.fileSystemRepresentation, dest.fileSystemRepresentation) == 0)
        [self fetch:k];
      else
        [self bloodNotice:@"Download incomplete. Choose the model again to resume."];
    });
  };
  NSURLSession *session =
      [NSURLSession sessionWithConfiguration:NSURLSessionConfiguration.ephemeralSessionConfiguration
                                    delegate:download
                               delegateQueue:nil];
  NSURLSessionDataTask *t = [session dataTaskWithRequest:q];
  transfer = t;
  [self bloodStatus:[@"Downloading " stringByAppendingString:k]];
  if (download->have == download->size) {
    dispatch_async(BG, ^{
      BOOL valid = [download verify];
      download->done(t, valid);
      [session invalidateAndCancel];
    });
    return;
  }
  [t resume];
  [session finishTasksAndInvalidate];
}
- (void)bloodInstall:(NSString *)key {
  if (transfer || self.busy)
    return;
  if (EQ(key, appleID)) {
    if (!offlineRecognizer(VAL(language))) {
      [self bloodNotice:@"Apple Speech is unavailable offline for this language."];
      return;
    }
    [SFSpeechRecognizer requestAuthorization:^(SFSpeechRecognizerAuthorizationStatus status) {
      dispatch_async(UI, ^{
        if (status != SFSpeechRecognizerAuthorizationStatusAuthorized) {
          [self bloodNotice:@"Allow Speech Recognition in Privacy & Security."];
          return;
        }
        if (self.busy || transfer) return;
        [D setBool:YES forKey:@"appleSpeechEnabled"];
        aura_model_ready(H(self), BYTES(appleID));
      });
    }];
    return;
  }
  if (weight(key)) {
    aura_model_ready(H(self), BYTES(key));
    return;
  }
  uint64_t size = missingBytes(key);
  NSString *title = [catalog[key] firstObject][@"name"];
  if (title && aura_model_consent(H(self), H(title), size))
    [self fetch:key];
}
@end
