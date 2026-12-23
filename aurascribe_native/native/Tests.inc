static BOOL insideTestRoot(void) {
  return testing && EQ(root.stringByDeletingLastPathComponent, join(shared, @"native-tests")) &&
         [[NSUUID alloc] initWithUUIDString:root.lastPathComponent] != nil;
}
#define CHECK(x)                                                                                   \
  do {                                                                                             \
    if (!(x)) {                                                                                    \
      fprintf(stderr, "failed line %d: %s\n", __LINE__, #x);                                       \
      exit(3);                                                                                     \
    }                                                                                              \
  } while (0)
static void extras(Host *h) {
  CHECK(!signingTeam(NSBundle.mainBundle.bundleURL).length);
  CHECK(!stageRelease(file(@"updates/missing.dmg"), [NSURL fileURLWithPath:temp(@"app")]));
  puts("Ad hoc replacement rejected before mounting");
  CHECK(!catalog[@"nemotron"] && !catalog[@"gemma"] && !catalog[@"grammar"]);
  NSMenu *picker = [h modelMenu];
  CHECK([picker indexOfItemWithRepresentedObject:appleID] >= 0);
  CHECK(!weight(appleID) && !missingBytes(appleID));
  for (NSString *key in @[@"orukeet", @"fluid_speech_pro", @"qwen3_asr_1_7b", @"kb_whisper_medium",
                          @"granite_speech_5", @"cohere_transcribe_2", @"cohere_transcribe_2_nano"]) {
    NSDictionary *row = [catalog[key] firstObject];
    NSString *arch = row[@"architecture"];
    CHECK(row && aura_hex_runtime(BYTES(key), BYTES(arch)));
    NSInteger i = [picker indexOfItemWithRepresentedObject:key];
    CHECK(i >= 0);
    NSMenuItem *entry = [picker itemAtIndex:i];
    CHECK(entry.enabled && entry.target == h && entry.action == @selector(selectModel:));
    CHECK([entry.title hasPrefix:row[@"name"]]);
    CHECK([entry.title containsString:@"↓"] == (missingBytes(key) > 0));
    uint8_t args[512];
    size_t n = aura_args(BYTES(key), BYTES(arch), BYTES(@"en"), BYTES(@""), args, sizeof args);
    CHECK(n && [utf(args,n) containsString:@"--backend\ncpu"]);
    if (EQ(key, @"kb_whisper_medium")) CHECK([utf(args,n) containsString:@"-l\nsv"]);
    if (EQ(arch, @"cohere_v2")) CHECK([utf(args,n) containsString:@"-l\nen"]);
  }
  CHECK(!catalog[@"nemotron_3_5_asr"]);
  puts("All seven added model actions, sizes and decoder routes OK");
  Transfer *d = [Transfer new];
  d->path = temp(@"partial");
  d->size = 6;
  d->have = 3;
  NSData *source = [@"abc" dataUsingEncoding:NSUTF8StringEncoding];
  CHECK([source writeToFile:d->path atomically:YES]);
  d->digest = @"bbb59da3af939f7af5f360f2ceb80a496e3bae1cd87dde426db0ae40677e1c2c";
  NSHTTPURLResponse *response = [[NSHTTPURLResponse alloc]
       initWithURL:[NSURL URLWithString:@"https://example.invalid"]
        statusCode:206
       HTTPVersion:nil
      headerFields:@{@"Content-Range" : @"bytes 3-5/6", @"Content-Length" : @"3"}];
  CHECK([d begin:response]);
  CHECK([d append:source]);
  CHECK([d verify]);
  CHECK(EQ(readText(d->path), @"abcabc"));
  clean(d->path);
  puts("Partial transfer resumed and verified offline");
  NSMutableDictionary *reg = [@{
    @"pid" : @1,
    @"version" : @"2",
    @"url" : @"http://127.0.0.1:2468",
    @"password" : @"fixture"
  } mutableCopy];
  NSString *regFile = temp(@"json");
  CHECK(save(reg, regFile) && privateRegistration(regFile));
  CHECK(serviceMatch(reg, reg));
  CHECK(!serviceMatch(reg, @{@"pid" : @2}));
  for (NSString *endpoint in @[
         @"http://example.invalid:44", @"http://user@localhost:45", @"http://127.0.0.1:80/path"
       ]) {
    reg[@"url"] = endpoint;
    CHECK(!serviceBase(reg));
  }
  chmod(regFile.fileSystemRepresentation, 0644);
  CHECK(!privateRegistration(regFile));
  clean(regFile);
  puts("OpenCode fixture registration, loopback, owner permissions and stale PID checks OK");
  NSArray *surface = @[
#include "Selectors.h"
  ];
  for (NSString *k in surface) {
    SEL sel = NSSelectorFromString(k);
    if (![h respondsToSelector:sel] && ![Engine instancesRespondToSelector:sel]) {
      NSLog(@"Missing %@", k);
      exit(3);
    }
  }
  printf("%lu selectors resolved\n", (unsigned long)surface.count);
  NSPasteboard *pb = [NSPasteboard pasteboardWithUniqueName];
  [pb setString:@"original" forType:NSPasteboardTypeString];
  NSArray *backup = backupItems(pb);
  [pb clearContents];
  [pb setString:@"dictation" forType:NSPasteboardTypeString];
  restoreItems(pb, pb.changeCount, backup);
  CHECK(EQ([pb stringForType:NSPasteboardTypeString], @"original"));
  NSInteger initial = pb.changeCount;
  [pb clearContents];
  [pb setString:@"new copy" forType:NSPasteboardTypeString];
  restoreItems(pb, initial, backup);
  CHECK(EQ([pb stringForType:NSPasteboardTypeString], @"new copy"));
  [pb releaseGlobally];
  NSArray *keys = @[ @"⌃⌥⇧⌘", @"F18", @"⌃", @"Off", @"⌃", @"Off", @"⌃", @"Off", @"⌃", @"Off" ];
  CHECK([h applyChords:keys]);
  CHECK(h->hotkeys.count == 1);
  NSMutableArray *disabled = [keys mutableCopy];
  disabled[1] = @"Off";
  CHECK([h applyChords:disabled]);
  CHECK(!h->hotkeys.count);
  puts("Unique pasteboard restore, concurrent copy guard and Carbon registration OK");
  NSArray *rows = @[ @{@"text" : @"abc"}, @{@"text" : @"xyz"} ];
  NSArray *kept = O(aura_without(H(rows), 0));
  CHECK(kept.count == 1 && EQ(kept[0], rows[1]));
  NSMutableDictionary *out = [NSMutableDictionary dictionary];
  NSDictionary *src = @{@"flutter.language" : @"hi", @"flutter.history_enabled" : @YES};
  CHECK(aura_import_data(H(src), H(out), H(installed())) && EQ(out[@"language"], @"hi") &&
        [out[@"history"] boolValue]);
  NSString *p = temp(@"png");
  NSImage *img = [[NSImage alloc] initWithSize:NSMakeSize(680, 140)];
  [img lockFocus];
  [NSColor.whiteColor setFill];
  NSRectFill(NSMakeRect(0, 0, 680, 140));
  [@"Sample text 12345" drawAtPoint:NSMakePoint(24, 42)
                     withAttributes:@{
                       NSFontAttributeName : [NSFont systemFontOfSize:48],
                       NSForegroundColorAttributeName : NSColor.blackColor
                     }];
  [img unlockFocus];
  NSBitmapImageRep *b = [[NSBitmapImageRep alloc] initWithData:img.TIFFRepresentation];
  CHECK([[b representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:p
                                                                              atomically:YES]);
  NSView *controls = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 510, 44)];
  MovieSession *movie = [MovieSession new];
  movie.ink = [Ink new];
  movie.ink->lines = [NSMutableArray array];
  aura_ink_toolbar(H(controls), H(movie));
  CHECK(controls.subviews.count == 7);
  [movie bloodClick:(NSButton *)controls.subviews[1]];
  CHECK(movie.ink->tool == 1);
  SelectionCanvas *canvas = [[SelectionCanvas alloc] initWithFrame:NSMakeRect(0, 0, 680, 140)];
  canvas.start = NSMakePoint(420, 130);
  canvas.current = NSMakePoint(-5, 30);
  CHECK(NSEqualRects(canvas.area, NSMakeRect(0, 30, 420, 100)));
  NSImage *crop = cropShot(img, canvas.area);
  CHECK(crop && crop.size.width == 420 && crop.size.height == 100);
  puts("Recording toolbar, reverse selection and clipped source pixels OK");
  NSData *jpeg = shotEncode(img, @"JPEG 90%", YES);
  CHECK(jpeg.length && [NSBitmapImageRep imageRepWithData:jpeg].pixelsWide == 680);
  NSData *png = shotEncode(img, @"PNG", YES);
  Ink *ink = [Ink new];
  ink->image = [[NSImage alloc] initWithData:png];
  ink->lines = [@[
    @[ @[ @0, @0 ], @[ @0.1, @0.1 ] ],
    @{@"tool" : @4,
      @"points" : @[ @[ @0.2, @0.2 ], @[ @0.8, @0.8 ] ]},
    @{@"tool" : @5,
      @"points" : @[ @[ @0.25, @0 ], @[ @0.75, @1 ] ]}
  ] mutableCopy];
  NSBitmapImageRep *marked = [NSBitmapImageRep imageRepWithData:[ink flatten]];
  CHECK(marked.pixelsWide == 340 && marked.pixelsHigh == 140);
  CHECK([marked colorAtX:170 y:70].brightnessComponent < 0.01);
  [ink undoLine];
  CHECK([NSBitmapImageRep imageRepWithData:[ink flatten]].pixelsWide == 680);
  NSPasteboard *shotBoard = [NSPasteboard pasteboardWithUniqueName];
  CHECK(shotCopy(shotBoard, png, nil));
  CHECK([[shotBoard dataForType:NSPasteboardTypePNG] isEqual:png]);
  CHECK(![shotBoard stringForType:NSPasteboardTypeFileURL]);
  CHECK(shotCopy(shotBoard, jpeg, p) && [shotBoard stringForType:NSPasteboardTypeFileURL]);
  [shotBoard releaseGlobally];
  NSString *privatePath =
      join(file(@"shot-history"), [NSUUID.UUID.UUIDString stringByAppendingString:@".png"]);
  CHECK([png writeToFile:privatePath atomically:YES]);
  CHECK(shotFiles(NO).count == 1);
  ShotCard *card = [[ShotCard alloc] initWithContentRect:NSMakeRect(0, 0, 398, 450)
                                               styleMask:NSWindowStyleMaskTitled
                                                 backing:NSBackingStoreBuffered
                                                   defer:NO];
  [card configure:h data:nil path:privatePath history:shotFiles(NO) video:NO];
  CHECK(card->preview.image && card.contentView.subviews.count >= 7);
  [card close];
  CHECK(!h->cards.count);
  [FM setAttributes:@{NSFileModificationDate : [NSDate dateWithTimeIntervalSinceNow:-31 * 86400]}
       ofItemAtPath:privatePath
              error:nil];
  CHECK(!shotFiles(NO).count && ![FM fileExistsAtPath:privatePath] && [FM fileExistsAtPath:p]);
  while (disabled.count < 24)
    [disabled addObjectsFromArray:@[ @"⌃⌥⌘", @"Off" ]];
  disabled[23] = @"F18";
  CHECK([h applyChords:disabled] && h->hotkeys.count == 1);
  disabled[23] = @"Off";
  CHECK([h applyChords:disabled] && !h->hotkeys.count);
  puts("Capture card, PNG/JPEG, crop, opaque redaction, undo, private history expiry, image "
       "clipboard and extended chords OK");
  dispatch_async(BG, ^{
    @autoreleasepool {
      Engine *script = [Engine new];
      NSDictionary *approved = @{@"path" : @"/bin/cat", @"sha" : sha(@"/bin/cat")};
      CHECK(EQ([script runApprovedProgram:approved matching:approved text:@"Five & $10"],
               @"Five & $10"));
      CHECK(![script runApprovedProgram:approved matching:nil text:@"Private"]);
      NSDictionary *changed = @{@"path" : @"/bin/cat", @"sha" : @"bad"};
      CHECK(![script runApprovedProgram:changed matching:changed text:@"Private"]);
      puts("Script stdin, disabled approval and changed executable rejected OK");
      Track *track = [Track new];
      NSString *converted = temp(@"wav");
      track->output = [[AVAudioFile alloc] initForWriting:[NSURL fileURLWithPath:converted]
                                                 settings:pcmSettings()
                                                    error:nil];
      AVAudioFormat *fmt =
          [[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000 channels:1];
      track->converter =
          [[AVAudioConverter alloc] initFromFormat:fmt toFormat:track->output.processingFormat];
      AVAudioPCMBuffer *tone = [[AVAudioPCMBuffer alloc] initWithPCMFormat:fmt frameCapacity:4800];
      tone.frameLength = 4800;
      for (int i = 0; i < 4800; i++)
        tone.floatChannelData[0][i] = .2 * sin(i * 2 * M_PI * 440 / 48000);
      for (int i = 0; i < 10; i++)
        [track consume:tone format:fmt];
      CHECK(!track.failed && track.level > -19 && track.level < -15);
      [track->output close];
      track->output = nil;
      AVAudioFile *recorded =
          [[AVAudioFile alloc] initForReading:[NSURL fileURLWithPath:converted] error:nil];
      CHECK(recorded.length > 15800 && recorded.length <= 16000 &&
            recorded.fileFormat.sampleRate == 16000);
      clean(converted);
      puts("Synthetic 48 to 16 kHz capture conversion and meter OK");
      CHECK([recognizeImage(p) containsString:@"12345"]);
      clean(p);
      puts("History deletion, staged preferences and Vision OCR OK");
      NSString *clip = join(shared, @"benchmarks/memory/fixture.wav");
      Engine *e = [Engine new];
      e->key = @"moonshine";
      e->prefs = @{};
      e->prefix = @"test-";
      e->folder = join(file(@"meetings"), NSUUID.UUID.UUIDString);
      mkdirs(e->folder);
      NSDictionary *meta =
          @{@"title" : @"Sync test",
            @"starts" : @{@"microphone" : @100.5, @"system" : @100}};
      CHECK(save(meta, join(e->folder, @"tracks.json")));
      CHECK(save(@[], join(e->folder, @"segments.json")));
      for (NSString *n in @[ @"microphone", @"system" ])
        CHECK([FM copyItemAtPath:clip toPath:meetingFile(e->folder, n) error:nil]);
      CHECK(aura_transcribe_meeting(H(e), false, false));
      NSArray *segments = load(join(e->folder, @"test-segments.json"));
      CHECK(segments.count == 2 && EQ(segments[0][@"track"], @"system") &&
            [segments[1][@"start"] doubleValue] == .5 &&
            [load(join(e->folder, @"segments.json")) count] == 0);
      puts("Two-track alignment, checkpoint and prior version OK");
      CHECK(save(segments, join(e->folder, @"segments.json")));
      NSDictionary *query = @{@"meeting_id" : e->folder.lastPathComponent, @"speaker" : @"You"};
      NSArray *filtered = meetingQuery(@"get_transcript", query);
      CHECK(filtered.count == 1 && EQ(filtered[0][@"track"], @"microphone"));
      CHECK([meetingQuery(@"search_transcripts", @{@"query" : @"Sync test"}) count] == 1);
      CHECK(!meetingQuery(@"get_transcript", @{@"meeting_id" : @"../models"}));
      CHECK([mcpResult(@"tools/list", @{})[@"tools"] count] == 5);
      CHECK(!mcpResult(@"resources/read", @{@"uri" : @"aurascribe-meeting://../models"}));
      puts("Read-only meeting search, speaker filters and MCP path restrictions OK");
      NSString *imported = importRecording(clip, [Engine new], @"moonshine", @"en");
      CHECK(imported && [meetingQuery(@"get_transcript", @{@"meeting_id" : imported}) count] == 1);
      CHECK(meetingIndex().count == 2);
      puts("Audio meeting import and transcript query OK");
      NSString *first = [e retained:clip seconds:1];
      pid_t pid = warm.processIdentifier;
      NSString *second = [e retained:clip seconds:1];
      CHECK(first.length && EQ(first, second) && warm.processIdentifier == pid);
      usleep(1300000);
      dispatch_sync(serial, ^{
        CHECK(!warm);
      });
      puts("Retained worker reuse and idle release OK");
      puts("All practice transcripts delivered without clipboard or history.");
      if (insideTestRoot())
        [FM removeItemAtPath:root error:nil];
      exit(0);
    }
  });
}
static void compareDone(Host *h) {
  if (h.busy) {
    later(.1, ^{
      compareDone(h);
    });
    return;
  }
  NSArray *rows = load(file(@"reports/sample-comparison.json"));
  CHECK(rows.count >= 3);
  int passed = 0;
  for (NSDictionary *r in rows) {
    if ([@[ @"moonshine", @"parakeet_v3", @"tiny.en" ] containsObject:r[@"model"]]) {
      CHECK([r[@"characters"] integerValue] > 40 && [r[@"workerPeakMiB"] doubleValue] > 0 &&
            !r[@"transcript"]);
      passed++;
    }
  }
  CHECK(passed == 3);
  puts("In-app three-model comparison and sampled worker memory OK");
  extras(h);
}
static void testClip(Host *h, int n, int tries) {
  NSArray *ids = @[ @"moonshine", @"parakeet_v3", @"tiny.en" ];
  if (n == 3) {
    NSButton *button = nil;
    for (NSView *v in h->practice.contentView.subviews)
      if (EQ(v.identifier, @"compareSample"))
        button = (NSButton *)v;
    CHECK(button);
    [button performClick:nil];
    compareDone(h);
    return;
  }
  if (!tries) {
    h->current = ids[n];
    h->editor.string = @"";
    [h sampleClip];
  }
  if (h.busy) {
    CHECK(tries < 1200);
    later(.1, ^{
      testClip(h, n, tries + 1);
    });
    return;
  }
  CHECK(h->editor.string.length > 40 && !h->last && !h.bloodHistory.count);
  printf("%s editor %lu characters\n", [ids[n] UTF8String],
         (unsigned long)h -> editor.string.length);
  testClip(h, n + 1, 0);
}
static void exercise(Host *h) {
  setbuf(stdout, NULL);
  alarm(120);
  [h settings];
  h->meetingPath = @"fixture";
  h->audio = [SessionAudio new];
  h->audio->voice = [Track new];
  h->meetingHasMic = YES;
  aura_click(H(h), BYTES(@"meetingPause"), 0);
  CHECK(h->audio.paused && h->audio->voice.paused);
  aura_click(H(h), BYTES(@"meetingMute"), 0);
  aura_click(H(h), BYTES(@"meetingPause"), 0);
  CHECK(!h->audio.paused && !h->audio->voice.paused && h->audio->voice.muted);
  aura_click(H(h), BYTES(@"meetingMute"), 0);
  CHECK(!h->audio->voice.muted);
  h->meetingPath = nil;
  h->audio = nil;
  h->meetingHasMic = NO;
  puts("Meeting pause and independent microphone mute state OK");
  for (int i = 0; i < 14; i++) {
    NSButton *b = nil;
    for (NSView *v in h->settings.contentView.subviews)
      if (EQ(v.identifier, @"page") && v.tag == i)
        b = (NSButton *)v;
    CHECK(b);
    [b performClick:nil];
    CHECK(h->page == i);
    for (NSView *v in h->settings.contentView.subviews) {
      CHECK(NSContainsRect(h->settings.contentView.bounds, v.frame));
    }
  }
  [h bloodStatus:@"Ready"];
  [h menuNeedsUpdate:h->item.menu];
  NSMenu *menu = h->item.menu;
  CHECK(h->item.button.image.isTemplate && !h->item.button.title.length);
  CHECK(menu.numberOfItems == 8);
  for (NSMenuItem *row in menu.itemArray)
    if (row.enabled && !row.separatorItem)
      CHECK(row.image);
  CHECK(EQ([menu itemWithTitle:@"Start dictation"].identifier, @"startNormal"));
  CHECK(EQ([menu itemWithTitle:@"Settings…"].keyEquivalent, @","));
  CHECK(EQ([[menu itemWithTitle:@"Capture"].submenu itemWithTitle:@"Copy text from screen…"].identifier, @"shotOCR"));
  CHECK(EQ([[menu itemWithTitle:@"More actions"].submenu itemWithTitle:@"Record meeting…"].identifier, @"toggleMeeting"));
  CHECK(![menu itemWithTitle:@"Paste last dictation"]);
  h->last = @"fixture";
  [h menuNeedsUpdate:menu];
  CHECK([menu itemWithTitle:@"Paste last dictation"].enabled);
  CHECK([menu itemWithTitle:@"Copy last dictation"].enabled);
  h->last = nil;
  h->phase = 1;
  [h bloodStatus:@"Recording"];
  [h menuNeedsUpdate:menu];
  CHECK([menu itemWithTitle:@"Stop and transcribe"].enabled);
  CHECK([menu itemWithTitle:@"Cancel"].enabled && ![menu itemWithTitle:@"Capture"]);
  h->phase = 0;
  [h bloodStatus:@"Ready"];
  [h menuNeedsUpdate:menu];
  printf("14 pages, %ld menu items\n", h->item.menu.numberOfItems);
  [h practice];
  void (^snapshotHUD)(NSString *) = ^(NSString *name) {
    NSString *dir = NSProcessInfo.processInfo.environment[@"AURA_TEST_HUD_DIR"];
    if (!dir.length) return;
    NSView *view = h->hud.contentView;
    [view layoutSubtreeIfNeeded];
    [view display];
    [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.15]];
    NSBitmapImageRep *rep = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
    [view.layer renderInContext:NSGraphicsContext.currentContext.CGContext];
    [NSGraphicsContext restoreGraphicsState];
    [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
        writeToFile:join(dir, name) atomically:YES];
  };
  [h previewIndicator];
  CHECK(!h->hud.keyWindow && h->hud.ignoresMouseEvents && h->hudSpinner.hidden);
  [h updateWave:-42];
  [h updateWave:-16];
  CHECK(EQ(h->hudText.stringValue, @"Listening") && !h->waveBars[6].hidden);
  snapshotHUD(@"listening.png");
  [h displayIndicator:@"Live preview" listening:YES busy:NO];
  [h updateWave:-36];
  CHECK(EQ(h->hudText.stringValue, @"Live preview"));
  [h displayIndicator:@"Transcribing" listening:NO busy:YES];
  CHECK(!h->hudSpinner.hidden && h->waveBars[0].hidden && !h->hud.keyWindow);
  snapshotHUD(@"transcribing.png");
  [h show:@"Synthetic"];
  CHECK(h->hudSpinner.hidden && h->waveBars[0].hidden);
  puts("Listening waveform, preview, transcription and notice transitions OK");
  CHECK(!h->hud.keyWindow);
  [h endTarget];
  h->local = YES;
  h->typing = [@{@"numbers" : @YES} mutableCopy];
  [h submit:@"café noir" elapsed:-1];
  [h submit:@"café blanc" elapsed:-1];
  CHECK(EQ(h->editor.string, @"café"));
  [h submit:@"café blanc" elapsed:10];
  CHECK(EQ(h->editor.string, @"café blanc") && !h->typing);
  Engine *job = [Engine new];
  job->prefs = @{
    @"language" : @"en",
    @"numbers" : @YES,
    @"profiles" : @"app | uppercase",
    @"rules" : @"mouse => cat"
  };
  job->bundle = @"app";
  CHECK(EQ([job apply:@"five mouse" raw:NO], @"5 CAT"));
  job->prefs = @{@"language":@"en", @"fillers":@YES, @"autoCorrect":@YES, @"dedupe":@YES,
                 @"spokenSymbols":@YES, @"spokenFormatting":@YES, @"rules":@"aura => AuraScribe"};
  NSString *example = @"Um, teh the aura question mark new line i dont know.";
  CHECK(EQ([job apply:example raw:NO], @"The AuraScribe?\nI don't know."));
  CHECK(EQ([job apply:example raw:YES], example));
  CHECK(![job apply:@"Um, uh." raw:NO].length);
  CHECK(![job apply:@"Um... uh!" raw:NO].length);
  job->prefs = @{@"language":@"en", @"autoCorrect":@YES, @"profiles":@"app | lowercase"};
  CHECK(EQ([job apply:@"teh TEST / example" raw:NO], @"the test / example"));
  job->key = @"cohere_transcribe_2_nano";
  job->prefs = @{@"language":@"de", @"fillers":@YES, @"autoCorrect":@YES};
  CHECK(EQ([job apply:@"um vier" raw:NO], @"um vier"));
  puts("Filler suppression, corrections, raw and language bypass OK");
  puts("Live prefix, nonactivating panel and ordered transformations OK");
  testClip(h, 0, 0);
}
