// Headless entry points. No AppKit event loop, recording devices or activation.
static NSString *jsonText(id obj) {
  NSData *data = [NSJSONSerialization dataWithJSONObject:obj options:0 error:nil];
  return [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
}
static NSString *stringValue(id v) { return [v isKindOfClass:NSString.class] ? v : @""; }
static NSDictionary *dictionary(id v) { return [v isKindOfClass:NSDictionary.class] ? v : @{}; }
static double numericValue(id v) { return [v isKindOfClass:NSNumber.class] ? [v doubleValue] : 0; }

static NSDictionary *transcribeURL(NSURL *url, NSString *model, NSString *language, Engine *e,
                                   AVAudioFile *record) {
  if (!url.isFileURL || ![installed() containsObject:model])
    return nil;
  AVURLAsset *asset = [AVURLAsset URLAssetWithURL:url options:nil];
  dispatch_semaphore_t loaded = dispatch_semaphore_create(0);
  __block AVAssetTrack *track = nil;
  [asset loadTracksWithMediaType:AVMediaTypeAudio
               completionHandler:^(NSArray *tracks, NSError *err) {
                 track = tracks.firstObject;
                 dispatch_semaphore_signal(loaded);
               }];
  if (dispatch_semaphore_wait(loaded, dispatch_time(DISPATCH_TIME_NOW, 15 * NSEC_PER_SEC)) ||
      !track)
    return nil;
  AVAssetReader *reader = [[AVAssetReader alloc] initWithAsset:asset error:nil];
  AVAssetReaderTrackOutput *out =
      [[AVAssetReaderTrackOutput alloc] initWithTrack:track outputSettings:pcmSettings()];
  if (![reader canAddOutput:out])
    return nil;
  [reader addOutput:out];
  if (![reader startReading])
    return nil;
  e->key = model;
  e->prefs = @{@"language" : language, @"idle" : @"Per clip", @"hints" : VAL(hints)};
  NSMutableArray *parts = [NSMutableArray array];
  NSMutableData *pending = [NSMutableData data];
  NSUInteger total = 0;
  for (;;)
    @autoreleasepool {
      if (e.cancelled)
        return nil;
      CMSampleBufferRef sample = [out copyNextSampleBuffer];
      if (sample) {
        CMBlockBufferRef block = CMSampleBufferGetDataBuffer(sample);
        size_t size = block ? CMBlockBufferGetDataLength(block) : 0;
        NSUInteger offset = pending.length;
        [pending increaseLengthBy:size];
        BOOL ok = size && !(size % 2) &&
                  CMBlockBufferCopyDataBytes(block, 0, size,
                                             (uint8_t *)pending.mutableBytes + offset) == 0;
        CFRelease(sample);
        if (!ok)
          return nil;
      } else if (reader.status != AVAssetReaderStatusCompleted)
        return nil;
      while (pending.length && (!sample || pending.length >= 800000)) {
        unsigned frames = (unsigned)aura_media_chunk(pending.length / 2);
        NSString *path = temp(@"wav");
        AVAudioFile *audio = [[AVAudioFile alloc] initForWriting:[NSURL fileURLWithPath:path]
                                                        settings:pcmSettings()
                                                    commonFormat:AVAudioPCMFormatInt16
                                                     interleaved:YES
                                                           error:nil];
        if (!audio)
          return nil;
        AVAudioPCMBuffer *buffer =
            [[AVAudioPCMBuffer alloc] initWithPCMFormat:audio.processingFormat
                                          frameCapacity:frames];
        buffer.frameLength = frames;
        memcpy(buffer.int16ChannelData[0], pending.bytes, frames * 2);
        BOOL wrote = [audio writeFromBuffer:buffer error:nil] &&
                     (!record || [record writeFromBuffer:buffer error:nil]);
        [audio close];
        NSString *text = wrote ? [e decode:path] : nil;
        clean(path);
        if (!text || (record && total + frames > 16000 * 3600))
          return nil;
        if (text.length)
          [parts addObject:@{
            @"start" : @(total / 16000.),
            @"end" : @((total + frames) / 16000.),
            @"text" : text
          }];
        total += frames;
        [pending replaceBytesInRange:NSMakeRange(0, frames * 2) withBytes:NULL length:0];
      }
      if (!sample)
        break;
    }
  if (!total)
    return nil;
  return @{
    @"transcript" : [[parts valueForKey:@"text"] componentsJoinedByString:@" "],
    @"durationMs" : @(total / 16),
    @"segments" : parts,
    @"model" : model
  };
}

static NSString *meetingSource(NSString *dir, NSString *name) {
  NSString *path = join(dir, name);
  if (!EQ(path, path.stringByResolvingSymlinksInPath))
    return nil;
  NSDictionary *attrs = [FM attributesOfItemAtPath:path error:nil];
  return EQ(attrs.fileType, NSFileTypeRegular) && attrs.fileSize <= 8388608 ? path : nil;
}
static NSArray *meetingIndex(void) {
  NSMutableArray *rows = [NSMutableArray array];
  for (NSString *uuid in [FM contentsOfDirectoryAtPath:file(@"meetings") error:nil]) {
    NSString *dir = join(file(@"meetings"), uuid);
    if (!meetingFolder(dir))
      continue;
    NSString *meta = meetingSource(dir, @"tracks.json");
    NSString *title = meta ? stringValue(dictionary(load(meta))[@"title"]) : @"";
    NSDate *date = [FM attributesOfItemAtPath:dir error:nil].fileCreationDate;
    [rows addObject:@{
      @"meeting_id" : uuid,
      @"title" : title.length ? title : uuid,
      @"created" : @(date.timeIntervalSince1970)
    }];
  }
  [rows sortUsingDescriptors:@[ [NSSortDescriptor sortDescriptorWithKey:@"created" ascending:NO] ]];
  return rows;
}
static NSString *meetingRead(NSString *dir, NSString *name) {
  NSString *p = meetingSource(dir, name);
  return p ? readText(p) ?: @"" : @"";
}
static id meetingQuery(NSString *name, NSDictionary *args) {
  unsigned tool = aura_meeting_tool(BYTES(name));
  if (tool == 1)
    return meetingIndex();
  if (tool == 2) {
    NSString *q = trim(stringValue(args[@"query"]));
    if (!q.length || q.length > 256)
      return nil;
    NSMutableArray *matches = [NSMutableArray array];
    for (NSDictionary *row in meetingIndex())
      @autoreleasepool {
        NSString *dir = join(file(@"meetings"), row[@"meeting_id"]);
        NSString *body = [NSString stringWithFormat:@"%@\n%@", meetingRead(dir, @"transcript.md"),
                                                    meetingRead(dir, @"notes.md")];
        unsigned score = aura_relevance(BYTES(q), BYTES(row[@"title"]), BYTES(body));
        if (!score)
          continue;
        NSMutableDictionary *hit = row.mutableCopy;
        hit[@"score"] = @(score);
        for (NSString *line in [body componentsSeparatedByString:@"\n"])
          if ([line localizedCaseInsensitiveContainsString:q]) {
            hit[@"excerpt"] = line;
            break;
          }
        [matches addObject:hit];
      }
    [matches
        sortUsingDescriptors:@[ [NSSortDescriptor sortDescriptorWithKey:@"score" ascending:NO] ]];
    return matches;
  }
  NSString *uuid = stringValue(args[@"meeting_id"]);
  if (![[NSUUID alloc] initWithUUIDString:uuid])
    return nil;
  NSString *dir = join(file(@"meetings"), uuid);
  if (!meetingFolder(dir))
    return nil;
  if (tool == 4)
    return @{@"notes" : meetingRead(dir, @"notes.md")};
  if (tool == 5) {
    NSMutableArray *chapters = [NSMutableArray array];
    for (NSString *line in [meetingRead(dir, @"notes.md") componentsSeparatedByString:@"\n"])
      if ([line hasPrefix:@"## "])
        [chapters addObject:[line substringFromIndex:3]];
    return chapters;
  }
  if (tool != 3)
    return nil;
  NSString *path = meetingSource(dir, @"segments.json");
  id rows = path ? load(path) : nil;
  if (![rows isKindOfClass:NSArray.class])
    return nil;
  for (id row in rows)
    if (![row isKindOfClass:NSDictionary.class] || ![row[@"start"] isKindOfClass:NSNumber.class] ||
        ![row[@"end"] isKindOfClass:NSNumber.class])
      return nil;
  NSString *speaker = stringValue(args[@"speaker"]);
  return O(aura_turns(H(rows), BYTES(speaker), numericValue(args[@"start"]),
                      numericValue(args[@"end"])));
}

// Stage an import privately. A cancelled import never publishes a partial meeting.
static NSString *importRecording(NSString *path, Engine *job, NSString *model, NSString *language) {
  NSString *uuid = NSUUID.UUID.UUIDString;
  NSString *stage = join(file(@"tmp"), uuid);
  NSString *dest = join(file(@"meetings"), uuid);
  if (!mkdirs(stage))
    return nil;
  @try {
    AVAudioFile *out =
        [[AVAudioFile alloc] initForWriting:[NSURL fileURLWithPath:meetingFile(stage, @"system")]
                                   settings:pcmSettings()
                               commonFormat:AVAudioPCMFormatInt16
                                interleaved:YES
                                      error:nil];
    if (!out)
      return nil;
    NSDictionary *reply = transcribeURL([NSURL fileURLWithPath:path], model, language, job, out);
    [out close];
    if (!reply || job.cancelled)
      return nil;
    NSString *title = path.lastPathComponent.stringByDeletingPathExtension;
    NSMutableArray *turns = [NSMutableArray array];
    NSMutableString *markdown = [NSMutableString stringWithFormat:@"# %@\n", title];
    for (NSDictionary *row in reply[@"segments"]) {
      NSMutableDictionary *turn = row.mutableCopy;
      turn[@"track"] = @"system";
      turn[@"speaker"] = @"Imported audio";
      [turns addObject:turn];
      [markdown appendFormat:@"\n[%.1fs] %@\n", [row[@"start"] doubleValue], row[@"text"]];
    }
    if (!turns.count ||
        !save(
            @{@"title" : title,
              @"starts" : @{},
              @"imported" : @YES},
            join(stage, @"tracks.json")) ||
        !save(turns, join(stage, @"segments.json")))
      return nil;
    for (NSString *name in @[ @"transcript.md", @"notes.md" ])
      if (![markdown writeToFile:join(stage, name)
                      atomically:YES
                        encoding:NSUTF8StringEncoding
                           error:nil])
        return nil;
    if (job.cancelled || ![FM moveItemAtPath:stage toPath:dest error:nil])
      return nil;
    return uuid;
  } @finally {
    [FM removeItemAtPath:stage error:nil];
  }
}
@implementation Host (MeetingImport)
- (void)importMedia {
  NSString *path = pick(@"Import a recording up to one hour", NSHomeDirectory(), NO);
  if (!path || self.busy)
    return;
  NSString *model = VAL(model), *lang = VAL(language);
  if (![installed() containsObject:model]) {
    [self bloodNotice:@"Choose an installed speech model."];
    return;
  }
  if (ask(@"Save audio and transcript in Meetings?",
          @"Only import recordings you have permission to keep. Meeting retention applies.",
          @"Cancel|Import") != 1001 ||
      self.busy)
    return;
  [self bloodAdvance:4];
  [self bloodStatus:@"Importing meeting…"];
  Engine *job = [Engine new];
  engine = job;
  dispatch_async(BG, ^{
    NSString *uuid = importRecording(path, job, model, lang);
    dispatch_async(UI, ^{
      if (job != engine)
        return;
      engine = nil;
      [self bloodFinish:uuid ? nil : @"Cannot import audio. Check length, model and media format."];
      if (uuid)
        [self view:@"Imported transcript"
              text:meetingRead(join(file(@"meetings"), uuid), @"notes.md")
              path:join(join(file(@"meetings"), uuid), @"notes.md")];
    });
  });
}
- (void)searchMeetings {
  NSTextField *query = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 330, 26)];
  if (aura_dialog(H(@"Search meetings"), H(@"Find titles, transcripts or notes."), H(query),
                  BYTES(@"Search|Cancel")) != 1000)
    return;
  NSString *q = query.stringValue;
  dispatch_async(BG, ^{
    NSArray *matches = meetingQuery(@"search_transcripts", @{@"query" : q});
    dispatch_async(UI, ^{
      if (!matches.count) {
        [self bloodNotice:@"No matching meetings."];
        return;
      }
      long i = aura_picker(H(@"Matching meetings"), H(q), H([matches valueForKey:@"title"]), 0);
      if (i < 0 || i >= matches.count)
        return;
      NSString *dir = join(file(@"meetings"), matches[i][@"meeting_id"]);
      if (meetingFolder(dir))
        [self view:matches[i][@"title"] text:meetingRead(dir, @"transcript.md") path:nil];
    });
  });
}
@end
static NSArray *meetingTools(void) {
  NSMutableArray *tools = [NSMutableArray array];
  for (NSString *name in @[
         @"list_meetings", @"search_transcripts", @"get_transcript", @"get_meeting_notes",
         @"get_chapters"
       ]) {
    unsigned kind = aura_meeting_tool(BYTES(name));
    NSString *key = kind == 1 ? nil : kind == 2 ? @"query" : @"meeting_id";
    NSMutableDictionary *props = [NSMutableDictionary dictionary];
    if (key)
      props[key] = @{@"type" : @"string"};
    if (kind == 3) {
      props[@"speaker"] = @{@"type" : @"string"};
      for (NSString *s in @[ @"start", @"end" ])
        props[s] = @{@"type" : @"number", @"description" : @"Seconds from start"};
    }
    [tools addObject:@{
      @"name" : name,
      @"description" : [@"Read local meeting data · " stringByAppendingString:name],
      @"inputSchema" :
          @{@"type" : @"object", @"properties" : props, @"required" : key ? @[ key ] : @[]},
      @"annotations" : @{@"readOnlyHint" : @YES, @"openWorldHint" : @NO}
    }];
  }
  return tools;
}
static NSDictionary *mcpResult(NSString *method, NSDictionary *args) {
  if (EQ(method, @"initialize"))
    return @{
      @"protocolVersion" : @"2025-03-26",
      @"capabilities" : @{@"tools" : @{}, @"resources" : @{}},
      @"serverInfo" : @{
        @"name" : @"aurascribe-native",
        @"version" : NSBundle.mainBundle.infoDictionary[@"CFBundleShortVersionString"]
      }
    };
  if (EQ(method, @"ping"))
    return @{};
  if (EQ(method, @"tools/list"))
    return @{@"tools" : meetingTools()};
  if (EQ(method, @"tools/call")) {
    id answer = meetingQuery(stringValue(args[@"name"]), dictionary(args[@"arguments"]));
    return @{
      @"isError" : @(!answer),
      @"content" : @[ @{
        @"type" : @"text",
        @"text" : answer ? jsonText(answer)
                         : @"Unknown meeting, invalid arguments or data unavailable."
      } ]
    };
  }
  NSString *prefix = @"aurascribe-meeting://";
  if (EQ(method, @"resources/list")) {
    NSMutableArray *items = [NSMutableArray array];
    for (NSDictionary *row in meetingIndex())
      [items addObject:@{
        @"uri" : [prefix stringByAppendingString:row[@"meeting_id"]],
        @"name" : row[@"title"],
        @"mimeType" : @"text/markdown"
      }];
    return @{@"resources" : items};
  }
  NSString *uri = stringValue(args[@"uri"]);
  if (EQ(method, @"resources/read") && [uri hasPrefix:prefix]) {
    NSString *dir = join(file(@"meetings"), [uri substringFromIndex:prefix.length]);
    if (!meetingFolder(dir))
      return nil;
    NSString *text = [NSString stringWithFormat:@"%@\n\n%@", meetingRead(dir, @"notes.md"),
                                                meetingRead(dir, @"transcript.md")];
    return @{@"contents" : @[ @{@"uri" : uri, @"mimeType" : @"text/markdown", @"text" : text} ]};
  }
  return nil;
}
static int mcpLoop(void) {
  char line[65538];
  while (fgets(line, sizeof line, stdin))
    @autoreleasepool {
      if (!strchr(line, '\n') && !feof(stdin))
        return 65;
      NSDictionary *request = dictionary(json([NSData dataWithBytes:line length:strlen(line)]));
      NSString *method = stringValue(request[@"method"]);
      id ident = request[@"id"];
      if (!ident && method.length)
        continue;
      NSDictionary *result = mcpResult(method, dictionary(request[@"params"]));
      NSDictionary *reply =
          result ? @{@"jsonrpc" : @"2.0", @"id" : ident ?: NSNull.null, @"result" : result} : @{
            @"jsonrpc" : @"2.0",
            @"id" : ident ?: NSNull.null,
            @"error" : @{
              @"code" : @(method.length ? -32601 : -32700),
              @"message" : @"Invalid or unsupported request"
            }
          };
      puts(jsonText(reply).UTF8String);
      fflush(stdout);
    }
  return 0;
}
#import "LocalAPI.inc"
static int headless(int argc, const char **argv) {
  NSString *cmd = @(argv[1]);
  if (EQ(cmd, @"--help")) {
    puts("AuraNative status | transcribe FILE [--model ID] [--language CODE] [--json] | meetings "
         "list|search|show|import [ARG] | mcp | serve [MODEL]");
    return 0;
  }
  if (!prepare(nil))
    return 70;
  if (EQ(cmd, @"serve"))
    return serve(argc == 3 ? @(argv[2]) : VAL(model));
  if (EQ(cmd, @"mcp"))
    return mcpLoop();
  if (EQ(cmd, @"meetings") && argc >= 3) {
    NSString *action = @(argv[2]), *arg = argc > 3 ? @(argv[3]) : @"";
    id answer = nil;
    if (EQ(action, @"list"))
      answer = meetingIndex();
    if (EQ(action, @"search"))
      answer = meetingQuery(@"search_transcripts", @{@"query" : arg});
    if (EQ(action, @"show"))
      answer = meetingQuery(@"get_transcript", @{@"meeting_id" : arg});
    if (EQ(action, @"import") && arg.length) {
      NSString *uuid = importRecording(arg, [Engine new], VAL(model), VAL(language));
      if (uuid)
        answer = @{@"meeting_id" : uuid};
    }
    if (!answer)
      return 2;
    puts(jsonText(answer).UTF8String);
    return 0;
  }
  if (EQ(cmd, @"status")) {
    puts(jsonText(@{
           @"model" : VAL(model),
           @"installed" : installed(),
           @"language" : VAL(language),
           @"running" :
               @([NSRunningApplication
                     runningApplicationsWithBundleIdentifier:NSBundle.mainBundle.bundleIdentifier]
                     .count > 0)
         })
             .UTF8String);
    return 0;
  }
  if (EQ(cmd, @"transcribe") && argc >= 3) {
    NSString *model = VAL(model), *lang = VAL(language);
    BOOL asJSON = NO;
    for (int i = 3; i < argc; i++) {
      NSString *flag = @(argv[i]);
      if (EQ(flag, @"--json"))
        asJSON = YES;
      else if (EQ(flag, @"--model") && i + 1 < argc)
        model = @(argv[++i]);
      else if (EQ(flag, @"--language") && i + 1 < argc)
        lang = @(argv[++i]);
      else
        return 64;
    }
    NSDictionary *result =
        transcribeURL([NSURL fileURLWithPath:@(argv[2])], model, lang, [Engine new], nil);
    if (!result) {
      fprintf(stderr, "Cannot decode audio or load installed model.\n");
      return 2;
    }
    puts([(asJSON ? jsonText(result) : result[@"transcript"]) UTF8String]);
    return 0;
  }
  fprintf(stderr, "AuraNative status | transcribe FILE [--model ID] [--language CODE] [--json] | "
                  "meetings list|search|show|import [ARG] | mcp | serve [MODEL]\n");
  return 64;
}
