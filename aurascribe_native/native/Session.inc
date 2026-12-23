static NSDictionary *pcmSettings(void) {
  return @{
    AVFormatIDKey : @(kAudioFormatLinearPCM),
    AVSampleRateKey : @16000,
    AVNumberOfChannelsKey : @1,
    AVLinearPCMBitDepthKey : @16,
    AVLinearPCMIsFloatKey : @NO,
    AVLinearPCMIsBigEndianKey : @NO
  };
}
static void clean(NSString *p) {
  if (p)
    for (NSString *ext in @[ @"", @".live", @".live.next", @".next", @".done" ])
      [FM removeItemAtPath:[p stringByAppendingString:ext] error:nil];
}
@interface Track : NSObject {
@public
  AVAudioEngine *input;
  AVAudioFile *output;
  AVAudioConverter *converter;
  dispatch_queue_t writer;
  dispatch_semaphore_t slots;
  BOOL closed;
  uint64_t frames;
}
@property(atomic) BOOL paused, muted;
@property(atomic) double level;
@property(atomic) BOOL failed;
- (BOOL)start:(NSString *)path uid:(NSString *)uid echo:(BOOL)echo;
- (void)stop;
@end
static BOOL selectMic(AVAudioIONode *node, NSString *uid) {
  if (!uid.length)
    return YES;
  CFStringRef name = (__bridge CFStringRef)uid;
  AudioDeviceID dev = 0;
  UInt32 n = sizeof dev;
  AudioObjectPropertyAddress a = {kAudioHardwarePropertyTranslateUIDToDevice,
                                  kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
  if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, sizeof name, &name, &n, &dev) ||
      !dev)
    return NO;
  return AudioUnitSetProperty(node.audioUnit, kAudioOutputUnitProperty_CurrentDevice,
                              kAudioUnitScope_Global, 0, &dev, n) == noErr;
}
@implementation Track
- (BOOL)start:(NSString *)path uid:(NSString *)uid echo:(BOOL)echo {
  writer = dispatch_queue_create("org.aurascribe.pcm", DISPATCH_QUEUE_SERIAL);
  slots = dispatch_semaphore_create(8);
  self.level = -100;
  input = [AVAudioEngine new];
  AVAudioInputNode *node = input.inputNode;
  if (!selectMic(node, uid))
    return NO;
  if (echo && ![node setVoiceProcessingEnabled:YES error:nil])
    return NO;
  AVAudioFormat *fmt = [node outputFormatForBus:0];
  if (!fmt.channelCount || fmt.sampleRate < 8000)
    return NO;
  if (path) {
    output = [[AVAudioFile alloc] initForWriting:[NSURL fileURLWithPath:path]
                                        settings:pcmSettings()
                                           error:nil];
    if (!output)
      return NO;
  }
  AVAudioFormat *target =
      output ? output.processingFormat
             : [[AVAudioFormat alloc] initStandardFormatWithSampleRate:16000 channels:1];
  converter = [[AVAudioConverter alloc] initFromFormat:fmt toFormat:target];
  if (!converter)
    return NO;
  __weak Track *weak = self;
  [node installTapOnBus:0
             bufferSize:2048
                 format:fmt
                  block:^(AVAudioPCMBuffer *b, AVAudioTime *t) {
                    @autoreleasepool {
                      Track *x = weak;
                      if (!x || x.paused)
                        return;
                      // Keep conversion and file writes off the audio tap. Never wait for a free
                      // slot.
                      if (dispatch_semaphore_wait(x->slots, DISPATCH_TIME_NOW)) {
                        x.failed = YES;
                        return;
                      }
                      if (!b.frameLength || ![b.format isEqual:fmt]) {
                        x.failed = YES;
                        dispatch_semaphore_signal(x->slots);
                        return;
                      }
                      AVAudioPCMBuffer *copy =
                          [[AVAudioPCMBuffer alloc] initWithPCMFormat:fmt
                                                        frameCapacity:b.frameLength];
                      if (!copy) {
                        x.failed = YES;
                        dispatch_semaphore_signal(x->slots);
                        return;
                      }
                      BOOL mute = x.muted;
                      copy.frameLength = b.frameLength;
                      for (UInt32 i = 0; i < b.audioBufferList->mNumberBuffers; i++) {
                        AudioBuffer from = b.audioBufferList->mBuffers[i],
                                    to = copy.mutableAudioBufferList->mBuffers[i];
                        if (from.mDataByteSize > to.mDataByteSize) {
                          x.failed = YES;
                          dispatch_semaphore_signal(x->slots);
                          return;
                        }
                        if (mute)
                          memset(to.mData, 0, from.mDataByteSize);
                        else
                          memcpy(to.mData, from.mData, from.mDataByteSize);
                      }
                      dispatch_async(x->writer, ^{
                        @autoreleasepool {
                          if (!x->closed)
                            [x consume:copy format:fmt];
                          dispatch_semaphore_signal(x->slots);
                        }
                      });
                    }
                  }];
  if (![input startAndReturnError:nil]) {
    [self stop];
    return NO;
  }
  return YES;
}
- (void)consume:(AVAudioPCMBuffer *)b format:(AVAudioFormat *)fmt {
  Track *x = self;
  AVAudioPCMBuffer *dest = [[AVAudioPCMBuffer alloc]
      initWithPCMFormat:x->converter.outputFormat
          frameCapacity:ceil(b.frameLength * 16000 / fmt.sampleRate) + 128];
  __block BOOL used = NO;
  AVAudioConverterOutputStatus status =
      [x->converter convertToBuffer:dest
                              error:nil
                 withInputFromBlock:^AVAudioBuffer *(AVAudioPacketCount count,
                                                     AVAudioConverterInputStatus *s) {
                   if (used) {
                     *s = AVAudioConverterInputStatus_NoDataNow;
                     return nil;
                   }
                   used = YES;
                   *s = AVAudioConverterInputStatus_HaveData;
                   return b;
                 }];
  if (status == AVAudioConverterOutputStatus_Error) {
    x.failed = YES;
    return;
  }
  if (dest.frameLength) {
    float sum = 0;
    float *data = dest.floatChannelData[0];
    for (unsigned i = 0; i < dest.frameLength; i++)
      sum += data[i] * data[i];
    x.level = 10 * log10(MAX(1e-10, sum / dest.frameLength));
    x->frames += dest.frameLength;
    if (x->output && ![x->output writeFromBuffer:dest error:nil])
      x.failed = YES;
  }
}
- (void)stop {
  [input stop];
  [input.inputNode removeTapOnBus:0];
  input = nil;
  if (writer)
    dispatch_sync(writer, ^{
      closed = YES;
      [output close];
      output = nil;
      converter = nil;
    });
}
@end

@implementation Host (Session)
// Explicit diagnostic mode. No WAV writer, recognizer or meter log.
- (void)micCheck {
  if (self.busy)
    return;
  [self bloodAdvance:4];
  result.stringValue = @"Awaiting microphone";
  [AVCaptureDevice
      requestAccessForMediaType:AVMediaTypeAudio
              completionHandler:^(BOOL ok) {
                dispatch_async(UI, ^{
                  Track *t = [Track new];
                  void (^finish)(BOOL) = ^(BOOL ran) {
                    BOOL good = ran && !t.failed && t->frames > 0;
                    save(
                        @{
                          @"pid" : @(getpid()),
                          @"permission" : @(ok),
                          @"frames" : @(t->frames),
                          @"rate" : @16000,
                          @"passed" : @(good)
                        },
                        file(@"reports/input-check.json"));
                    [self bloodFinish:good ? nil
                                           : (ok ? @"Check your microphone input."
                                                 : @"Microphone permission required.")];
                    result.stringValue = good ? @"Microphone ready" : @"Check microphone";
                  };
                  if (!ok || ![t start:nil uid:VAL(inputUID) echo:NO]) {
                    finish(NO);
                    return;
                  }
                  result.stringValue = @"Checking input…";
                  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), BG, ^{
                    [t stop];
                    dispatch_async(UI, ^{
                      finish(YES);
                    });
                  });
                });
              }];
}
- (void)compareSample {
  NSString *sample = join(shared, @"benchmarks/memory/fixture.wav");
  NSArray *models = [installed() sortedArrayUsingSelector:@selector(compare:)];
  if (!models.count || ![FM fileExistsAtPath:sample]) {
    [self bloodFinish:@"Sample or installed weights unavailable."];
    return;
  }
  Engine *job = [Engine new];
  job->prefs = @{@"language" : @"en", @"idle" : @"Per clip"};
  engine = job;
  result.stringValue = @"Comparing…";
  dispatch_async(BG, ^{
    NSMutableArray *rows = [NSMutableArray array];
    NSMutableString *text = [NSMutableString
        stringWithString:
            @"Same sample · fresh workers · English\nWorker RSS is sampled every 25 ms.\n"];
    for (NSString *k in models) {
      @autoreleasepool {
        if (job.cancelled)
          return;
        dispatch_async(UI, ^{
          if (engine == job)
            result.stringValue = k;
        });
        job->key = k;
        job->failure = nil;
        double start = NOW;
        NSString *answer = [job decode:sample];
        double ms = 1000 * (NOW - start);
        double peak = job.peak / 1048576.;
        if (job.cancelled)
          return;
        [rows addObject:@{
          @"model" : k,
          @"ms" : @(ms),
          @"workerPeakMiB" : @(peak),
          @"characters" : @(answer.length)
        }];
        [text appendFormat:@"\n%@    %.0f ms    %.1f MiB\n%@\n", k, ms, peak,
                           answer.length ? answer : (job->failure ?: @"Empty output")];
      }
    }
    dispatch_async(UI, ^{
      if (engine != job)
        return;
      engine = nil;
      BOOL saved = save(rows, file(@"reports/sample-comparison.json"));
      [self bloodFinish:saved ? nil : @"Report could not be saved."];
      result.stringValue = @"Comparison complete";
      if (!testing)
        [self view:@"Model comparison" text:text path:nil];
    });
  });
}
- (BOOL)bloodSelectModel {
  NSString *src = keyboard();
  NSArray *ids = installed();
  return aura_resolve_model(H(self), H(src), H(ids), H(WS.frontmostApplication.bundleIdentifier));
}
- (void)bloodSetModel:(NSString *)name {
  current = name;
}
- (void)bloodTarget:(BOOL)plain local:(BOOL)private {
  raw = plain;
  local = private;
  if (local)
    target = NSBundle.mainBundle.bundleIdentifier;
  else
    [self pin];
}
- (BOOL)bloodRecord {
  snapshot = D.dictionaryRepresentation;
  NSString *profiles = VAL(profiles);
  if (!local && !raw && FLAG(siteRules) && [profiles.lowercaseString containsString:@"site:"]) {
    NSString *domain = @"";
    id node = pinned;
    for (int i = 0; node && i < 18; i++) {
      if (EQ(axRead(node, kAXRoleAttribute), @"AXWebArea")) {
        id url = axRead(node, kAXURLAttribute);
        if ([url isKindOfClass:NSURL.class])
          domain = [url host] ?: @"";
        break;
      }
      node = axRead(node, kAXParentAttribute);
    }
    if (profiles.length > 65536 || target.length > 256) {
      [self bloodFinish:@"Output profile too large."];
      return NO;
    }
    NSUInteger size = profiles.length * 4 + ([profiles componentsSeparatedByString:@"\n"].count) *
                                                (4 * target.length + 4);
    NSMutableData *data = [NSMutableData dataWithLength:MIN(size, 1048576)];
    size_t n = aura_site_profiles(BYTES(profiles), BYTES(domain), BYTES(target), data.mutableBytes,
                                  data.length);
    profiles = utf(data.bytes, n) ?: @"";
    NSMutableDictionary *prefs = snapshot.mutableCopy;
    prefs[@"profiles"] = profiles;
    snapshot = prefs;
  }
  BOOL finalOnly = FLAG(copyOnly) || FLAG(skipPauses) || FLAG(smartSpacing) ||
      FLAG(fillers) || FLAG(autoCorrect) || FLAG(spokenSymbols) || FLAG(spokenFormatting) || FLAG(dedupe);
  unsigned mode = aura_session_mode(BYTES(current), BYTES(profiles), BYTES(target), FLAG(live) && !finalOnly,
                                    raw || notes != nil);
  if (mode == 3) {
    [self bloodFinish:@"Fix the output profile before recording."];
    return NO;
  }
  recordPath = temp(@"wav");
  mic = [Track new];
  if (![mic start:recordPath uid:VAL(inputUID) echo:NO]) {
    clean(recordPath);
    mic = nil;
    [self bloodFinish:@"Cannot start the selected microphone."];
    return NO;
  }
  if (local) {
    recordButton.title = @"Stop";
    result.stringValue = @"Listening…";
  }
  if (mode == 2 || mode == 4)
    typing = [@{@"numbers" : @(aura_numbers(BYTES(current), BYTES(VAL(language)), FLAG(numbers)))}
        mutableCopy];
  unsigned route = aura_route(BYTES(current), mode, 0, false);
  BOOL early = !FLAG(deferModel) && !FLAG(skipPauses) && !FLAG(liveText) &&
               aura_early_load(BYTES(current), BYTES(VAL(language)), BYTES(VAL(hints)), mode != 0);
  if (early || route == 6 || route == 7) {
    Engine *job = [Engine new];
    stream = job;
    job->key = current;
    dispatch_group_t group = dispatch_group_create();
    streamDone = group;
    if (early)
      job->clipGate = NSPipe.pipe;
    NSArray *args = early ? @[ weight(current) ?: @"", recordPath, @"recording" ] : @[
      route == 6 ? @"live" : @"moonlive", weight(current).stringByDeletingLastPathComponent,
      recordPath
    ];
    dispatch_group_async(group, BG, ^{
      @autoreleasepool {
        NSString *v = [job run:early ? @"inference" : @"recognize" args:args];
        if (v)
          @synchronized(job) {
            job->published = v;
          }
      }
    });
  }
  started = NOW;
  lastVoice = 0;
  streamText = nil;
  partialAt = 0;
  return YES;
}
- (void)bloodPhase:(NSString *)name {
  [self bloodStatus:name];
  if (FLAG(indicator))
    [self displayIndicator:EQ(name, @"recording") ? @"Listening" : @"Transcribing"
                 listening:EQ(name, @"recording") busy:EQ(name, @"transcribing")];
}
- (void)bloodMeter {
  timer = [NSTimer timerWithTimeInterval:0.08
                                  target:self
                                selector:@selector(tick:)
                                userInfo:nil
                                 repeats:YES];
  [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
  [NSRunLoop.mainRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
}
- (void)submit:(NSString *)text elapsed:(int64_t)ms {
  if (ms < 0 && phase == 1 && text.length && [snapshot[@"liveText"] boolValue] && FLAG(indicator)) {
    streamText = text;
    [self displayIndicator:text listening:YES busy:NO];
  }
  if (typing && text.length)
    aura_submit(H(self), H(typing), BYTES(text), ms);
}
- (void)tick:(NSTimer *)sender {
  if (phase != 1)
    return;
  if (stream && !stream->clipGate) {
    NSString *v = readText([recordPath stringByAppendingString:@".live"]);
    if (v.length) {
      item.button.toolTip = v;
      [self submit:v elapsed:-1];
    }
  }
  double db = mic.level;
  if (hud.visible)
    [self updateWave:db];
  lastVoice = aura_meter_tick(H(self), (uint64_t)((NOW - started) * 1000), lastVoice, db,
                              mic->input.running && !mic.failed);
}
- (void)bloodPartial {
  if (preview || NOW - partialAt < 0.9)
    return;
  partialAt = NOW;
  Engine *job = [Engine new];
  preview = job;
  job->key = current;
  job->prefs = snapshot;
  NSString *p = recordPath;
  dispatch_async(BG, ^{
    @autoreleasepool {
      NSMutableData *bytes = [NSMutableData dataWithContentsOfFile:p];
      NSString *out = temp(@"wav");
      NSString *v = nil;
      size_t len = aura_snapshot(bytes.mutableBytes, bytes.length);
      if (len) {
        bytes.length = len;
        if ([bytes writeToFile:out atomically:NO])
          v = [job decode:out];
      }
      clean(out);
      dispatch_async(UI, ^{
        if (preview == job) {
          preview = nil;
          [self submit:v elapsed:-1];
        }
      });
    }
  });
}
- (void)closeMic {
  [timer invalidate];
  timer = nil;
  streamText = nil;
  [preview cancel];
  preview = nil;
  [mic stop];
  mic = nil;
  [self restore];
}
- (void)stop {
  aura_end(H(self), phase);
}
- (void)bloodDecode {
  releasedAt = NOW;
  Track *source = mic;
  [self closeMic];
  BOOL failed = !source || source.failed || !source->frames;
  if (failed) {
    [self cancelResources];
    [self bloodFinish:@"Audio interrupted. Check the device and retry."];
    return;
  }
  if (local)
    result.stringValue = @"Transcribing…";
  // Track.stop finalized the WAV. Release the waiting worker exactly once.
  if (stream && stream->clipGate) {
    [stream->clipGate.fileHandleForWriting closeFile];
  } else if (stream && ![[NSData data] writeToFile:[recordPath stringByAppendingString:@".done"]
                                        atomically:YES]) {
    [stream cancel];
  }
  [self runClip:recordPath dictation:YES];
  recordPath = nil;
}
- (void)sampleClip {
  aura_sample(H(self));
}
- (void)decodeSample {
  [self runClip:join(shared, @"benchmarks/memory/fixture.wav") dictation:YES];
}
- (void)runClip:(NSString *)path dictation:(BOOL)dictation {
  Engine *job = stream ?: [Engine new];
  engine = job;
  job->key = dictation ? current : VAL(model);
  job->bundle = target ?: @"";
  if (snapshot)
    job->prefs = snapshot;
  if (testing)
    job->prefs = @{@"language" : @"en", @"numbers" : @NO};
  dispatch_group_t group = streamDone;
  streamDone = nil;
  stream = nil;
  BOOL bypass = !dictation || raw || typing || notes || testing;
  BOOL temporary = [path hasPrefix:[file(@"tmp") stringByAppendingString:@"/"]];
  double start = NOW;
  NSUInteger token = ++epoch;
  dispatch_async(BG, ^{
    @autoreleasepool {
      NSString *v = nil;
      if (group) {
        if (dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 120LL * NSEC_PER_SEC)))
          [job cancel];
        else
          v = job->published;
      }
      if (!v.length && !job.cancelled) {
        if (temporary && !bypass && [job->prefs[@"skipPauses"] boolValue]) {
          NSMutableData *wave = [NSMutableData dataWithContentsOfFile:path];
          size_t count = aura_compact(wave.mutableBytes,wave.length);
          if (count) {
            wave.length = count;
            [wave writeToFile:path atomically:YES];
          }
        }
        v = [job decode:path];
      }
      NSString *out = [job apply:v raw:bypass];
      if (temporary)
        clean(path);
      dispatch_async(UI, ^{
        unsigned dest =
            aura_destination(dictation, local, engine == job && aura_newest(epoch, token, false));
        if (!dest)
          return;
        engine = nil;
        if (!out.length) {
          [self bloodFinish:job->failure ?: @"No speech detected."];
          return;
        }
        int64_t ms = (NOW - start) * 1000;
        if (dictation && releasedAt)
          timings = [NSString stringWithFormat:@"Stop to dispatch %.0f ms · transcription %lld ms",
                                               (start - releasedAt) * 1000, ms];
        [self bloodStatus:[NSString stringWithFormat:@"%@ · %lld ms", job->key, ms]];
        if (dest == 3 && FLAG(history) && FLAG(keepRaw))
          originalText = v;
        aura_complete(H(self), dest, H(out), ms);
      });
    }
  });
}
- (void)bloodBenchmark:(NSString *)text elapsed:(int64_t)ms {
  struct rusage usage = {0};
  getrusage(RUSAGE_SELF, &usage);
  NSMutableDictionary *r = [@{
    @"elapsedMs" : @(ms),
    @"date" : self.bloodDate,
    @"model" : VAL(model),
    @"characters" : @(text.length),
    @"appOnlyPeakRSS" : @(usage.ru_maxrss)
  } mutableCopy];
  if (FLAG(benchmarkText))
    r[@"transcript"] = text;
  save(r, join(file(@"reports"), [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"json"]));
  [self bloodFinish:nil];
  [self view:message text:text path:nil];
}
- (void)bloodLive:(NSString *)t elapsed:(int64_t)ms {
  [self submit:t elapsed:ms];
}
- (void)bloodAppendLocal:(NSString *)t {
  NSTextView *v = notes ?: editor;
  [v insertText:t replacementRange:v.selectedRange];
}
- (void)bloodLocal:(NSString *)t elapsed:(int64_t)ms {
  [self bloodAppendLocal:t];
  result.stringValue = [NSString stringWithFormat:@"%lld ms", ms];
  [self bloodFinish:nil];
}
- (void)bloodRevision:(NSString *)text {
  [self view:@"Revised transcript" text:text path:nil];
}
- (void)bloodResetLocal:(NSString *)err {
  recordButton.title = @"Record";
  if (err)
    result.stringValue = @"Failed";
}
- (void)bloodRemember:(NSString *)v {
  aura_remember(H(self), H(v));
}
- (void)bloodBuffer:(NSString *)v seconds:(double)s {
  last = v;
  NSUInteger n = ++expiry;
  later(s, ^{
    if (expiry == n)
      last = nil;
  });
}
- (void)cancel {
  aura_cancel(H(self), phase);
}
- (void)cancelResources {
  epoch++;
  [self closeMic];
  [stream cancel];
  [engine cancel];
  engine = nil;
  stream = nil;
  streamDone = nil;
  clean(recordPath);
  recordPath = nil;
}
- (void)releaseSession {
  originalText = nil;
  modifierStart = NO;
  releasedAt = 0;
  snapshot = nil;
  local = raw = NO;
  typing = nil;
  target = nil;
  current = nil;
  selection = nil;
  selectionRange = nil;
}
- (void)releaseWorker {
  dispatch_async(serial, ^{
    retire();
  });
}
- (void)preloadWorker {
  unsigned sec = aura_idle(BYTES(VAL(idle)));
  if (sec && weight(@"moonshine") && EQ(VAL(model), @"moonshine"))
    dispatch_async(BG, ^{
      [[Engine new] retained:nil seconds:sec];
    });
}
@end
