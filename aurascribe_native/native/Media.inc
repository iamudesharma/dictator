static NSString *meetingFile(NSString *dir, NSString *name) {
  return join(dir, [name stringByAppendingString:@".wav"]);
}
static BOOL meetingFolder(NSString *p) {
  BOOL dir = NO;
  return inside(p, @"meetings") && [[NSUUID alloc] initWithUUIDString:p.lastPathComponent] &&
         [FM fileExistsAtPath:p isDirectory:&dir] && dir;
}
@implementation Engine (Meetings)
- (NSString *)bloodTitle {
  return load(join(folder, @"tracks.json"))[@"title"] ?: @"";
}
- (NSDictionary *)bloodStarts {
  return load(join(folder, @"tracks.json"))[@"starts"] ?: @{};
}
- (int64_t)bloodTrack:(NSString *)name {
  NSString *p = meetingFile(folder, name);
  if (![FM fileExistsAtPath:p])
    return 0;
  if (!EQ(p, p.stringByResolvingSymlinksInPath))
    return -1;
  track = [[AVAudioFile alloc] initForReading:[NSURL fileURLWithPath:p] error:nil];
  if (!track || track.processingFormat.sampleRate != 16000 ||
      track.processingFormat.channelCount != 1 || track.length > 16000 * 3610)
    return -1;
  return track.length;
}
- (NSArray *)bloodDiarize:(NSString *)name {
  NSString *base = weight(@"speakers").stringByDeletingLastPathComponent;
  if (!base) {
    failure = @"Install speaker models first.";
    return nil;
  }
  NSString *s = [self run:@"recognize" args:@[ @"diarize", base, meetingFile(folder, name) ]];
  return json([s dataUsingEncoding:NSUTF8StringEncoding]);
}
- (NSString *)bloodFragment:(NSString *)name offset:(uint64_t)offset frames:(uint64_t)frames {
  if (self.cancelled || !frames || frames > 400000 || offset + frames > track.length)
    return nil;
  NSString *p = temp(@"wav");
  BOOL ok = NO;
  @autoreleasepool {
    track.framePosition = offset;
    AVAudioPCMBuffer *b = [[AVAudioPCMBuffer alloc] initWithPCMFormat:track.processingFormat
                                                        frameCapacity:(unsigned)frames];
    AVAudioFile *out = [[AVAudioFile alloc] initForWriting:[NSURL fileURLWithPath:p]
                                                  settings:pcmSettings()
                                                     error:nil];
    ok = [track readIntoBuffer:b frameCount:(unsigned)frames error:nil] &&
         b.frameLength == frames && [out writeFromBuffer:b error:nil];
  }
  NSString *t = ok ? [self decode:p] : nil;
  clean(p);
  if (t)
    [owned addObject:t];
  return t;
}
- (BOOL)bloodPublish:(NSArray *)rows markdown:(NSString *)text {
  if (self.cancelled)
    return NO;
  published = text;
  return save(rows, join(folder, [prefix stringByAppendingString:@"segments.json"])) &&
         [text writeToFile:join(folder, [prefix stringByAppendingString:@"transcript.md"])
                atomically:YES
                  encoding:NSUTF8StringEncoding
                     error:nil];
}
- (NSString *)bloodSummarize:(NSString *)input {
  NSString *t = [self rewrite:3 input:input instruction:@""];
  if (t)
    [owned addObject:t];
  return t;
}
- (void)bloodNotes:(NSString *)text {
  published = text;
}
@end
@interface SessionAudio : NSObject <SCStreamOutput, SCStreamDelegate> {
@public
  Track *voice;
  AVAudioFile *systemFile;
  SCStream *screen;
  dispatch_queue_t queue;
  double micStart, sysStart;
  AVAudioEngine *source, *sink, *monitor;
  AVAudioPlayerNode *player, *headphones;
}
@property(atomic) BOOL paused;
@property(atomic) BOOL failed;
@property(atomic) int pending;
@end
@implementation SessionAudio
- (void)stream:(SCStream *)stream didStopWithError:(NSError *)err {
  self.failed = YES;
}
- (void)stream:(SCStream *)stream
    didOutputSampleBuffer:(CMSampleBufferRef)sample
                   ofType:(SCStreamOutputType)type {
  if (self.paused || type != SCStreamOutputTypeAudio || !systemFile ||
      !CMSampleBufferDataIsReady(sample))
    return;
  const AudioStreamBasicDescription *f =
      CMAudioFormatDescriptionGetStreamBasicDescription(CMSampleBufferGetFormatDescription(sample));
  CMBlockBufferRef data = CMSampleBufferGetDataBuffer(sample);
  CMItemCount count = CMSampleBufferGetNumSamples(sample);
  if (!f || !data || f->mChannelsPerFrame != 1 || f->mSampleRate != 16000 ||
      !(f->mFormatFlags & kAudioFormatFlagIsFloat) || f->mBitsPerChannel != 32 || count < 1 ||
      count > 16000) {
    self.failed = YES;
    return;
  }
  if (!sysStart)
    sysStart = NOW - count / 16000.;
  AVAudioPCMBuffer *b = [[AVAudioPCMBuffer alloc] initWithPCMFormat:systemFile.processingFormat
                                                      frameCapacity:(unsigned)count];
  b.frameLength = (unsigned)count;
  if (CMBlockBufferCopyDataBytes(data, 0, count * 4, b.floatChannelData[0]) ||
      ![systemFile writeFromBuffer:b error:nil])
    self.failed = YES;
}
@end
@implementation Host (Media)
- (void)bloodName:(NSString *)name {
  meetingName = name;
}
- (void)bloodMeeting:(BOOL)wantMic system:(BOOL)system echo:(BOOL)echo timeout:(double)seconds {
  if (wantMic && ![self bloodFlag:@"permission"]) {
    [self bloodFinish:nil];
    [self microphone];
    return;
  }
  NSString *dir = join(file(@"meetings"), NSUUID.UUID.UUIDString);
  if (!mkdirs(dir)) {
    [self bloodFinish:@"Meeting storage unavailable."];
    return;
  }
  SessionAudio *a = [SessionAudio new];
  audio = a;
  a->queue = dispatch_queue_create("org.aurascribe.system", DISPATCH_QUEUE_SERIAL);
  void (^ready)(BOOL) = ^(BOOL valid) {
    dispatch_async(UI, ^{
      BOOL ok = valid;
      if (a != audio)
        return;
      if (ok && wantMic) {
        a->voice = [Track new];
        ok = [a->voice start:meetingFile(dir, @"microphone") uid:VAL(inputUID) echo:echo];
        a->micStart = NOW;
      }
      if (!ok) {
        [a->screen stopCaptureWithCompletionHandler:nil];
        audio = nil;
        [self bloodFinish:@"Recording device unavailable. Check permissions."];
        return;
      }
      meetingMuted = meetingPaused = NO;
      meetingHasMic = wantMic;
      meetingPath = dir;
      aura_device_ready(H(self), true);
      double deadline = NOW + seconds;
      meetingTimer =
          [NSTimer scheduledTimerWithTimeInterval:1
                                          repeats:YES
                                            block:^(NSTimer *t) {
                                              if (NOW >= deadline || a.failed || a->voice.failed)
                                                aura_toggle_meeting(H(self));
                                            }];
    });
  };
  if (!system) {
    ready(YES);
    return;
  }
  [SCShareableContent
      getShareableContentExcludingDesktopWindows:YES
                             onScreenWindowsOnly:YES
                               completionHandler:^(SCShareableContent *c, NSError *error) {
                                 if (!c.displays.count) {
                                   ready(NO);
                                   return;
                                 }
                                 SCContentFilter *f =
                                     [[SCContentFilter alloc] initWithDisplay:c.displays.firstObject
                                                             excludingWindows:@[]];
                                 SCStreamConfiguration *cfg = [SCStreamConfiguration new];
                                 cfg.capturesAudio = YES;
                                 cfg.excludesCurrentProcessAudio = YES;
                                 cfg.sampleRate = 16000;
                                 cfg.channelCount = 1;
                                 cfg.width = 16;
                                 cfg.height = 16;
                                 cfg.minimumFrameInterval = CMTimeMake(1, 1);
                                 a->screen = [[SCStream alloc] initWithFilter:f
                                                                configuration:cfg
                                                                     delegate:a];
                                 a->systemFile = [[AVAudioFile alloc]
                                     initForWriting:[NSURL
                                                        fileURLWithPath:meetingFile(dir, @"system")]
                                           settings:pcmSettings()
                                              error:nil];
                                 if (!a->systemFile ||
                                     ![a->screen addStreamOutput:a
                                                            type:SCStreamOutputTypeAudio
                                              sampleHandlerQueue:a->queue
                                                           error:nil]) {
                                   ready(NO);
                                   return;
                                 }
                                 [a->screen startCaptureWithCompletionHandler:^(NSError *err) {
                                   ready(!err);
                                 }];
                               }];
}
- (void)meetingPause {
  if (!meetingPath || !audio)
    return;
  meetingPaused = !meetingPaused;
  audio.paused = meetingPaused;
  audio->voice.paused = meetingPaused;
  [self bloodStatus:meetingPaused  ? @"Meeting paused"
                    : meetingMuted ? @"Meeting · mic muted"
                                   : @"Recording meeting"];
}
- (void)meetingMute {
  if (!meetingPath || !audio || !audio->voice)
    return;
  meetingMuted = !meetingMuted;
  audio->voice.muted = meetingMuted;
  [self bloodStatus:meetingPaused  ? @"Meeting paused"
                    : meetingMuted ? @"Meeting · mic muted"
                                   : @"Recording meeting"];
}
- (void)stopMeeting {
  [meetingTimer invalidate];
  meetingTimer = nil;
  SessionAudio *a = audio;
  if (!a || !meetingPath)
    return;
  [a->voice stop];
  NSString *dir = meetingPath;
  meetingPath = nil;
  void (^complete)(NSError *) = ^(NSError *err) {
    dispatch_async(a->queue, ^{
      [a->systemFile close];
      a->systemFile = nil;
      dispatch_async(UI, ^{
        meetingPath = nil;
        audio = nil;
        BOOL ok = save(
            @{
              @"title" : meetingName ?: @"",
              @"starts" : @{@"microphone" : @(a->micStart), @"system" : @(a->sysStart)}
            },
            join(dir, @"tracks.json"));
        if (err || !ok || a.failed || a->voice.failed || (a->screen && !a->sysStart)) {
          [self bloodFinish:@"Recording incomplete. Available tracks retained for recovery."];
          return;
        }
        [self processMeeting:dir transcript:nil recorded:YES];
      });
    });
  };
  if (a->screen)
    [a->screen stopCaptureWithCompletionHandler:complete];
  else
    complete(nil);
}
- (void)processMeeting:(NSString *)dir transcript:(NSString *)src recorded:(BOOL)ready {
  aura_meeting_job(H(self), H(dir), H(src), ready);
}
- (void)bloodProcess:(NSString *)dir
          transcript:(NSString *)src
               model:(NSString *)model
            language:(NSString *)lang
            speakers:(BOOL)speakers
             summary:(BOOL)summary {
  Engine *job = [Engine new];
  engine = job;
  job->folder = dir;
  job->key = model;
  job->prefix = (src || [FM fileExistsAtPath:join(dir, @"transcript.md")] ||
                 [FM fileExistsAtPath:join(dir, @"notes.md")])
                    ? [NSUUID.UUID.UUIDString stringByAppendingString:@"-"]
                    : @"";
  dispatch_async(BG, ^{
    BOOL ok =
        src ? aura_regenerate(H(job), H(src)) : aura_transcribe_meeting(H(job), speakers, summary);
    NSString *p = join(dir, [job->prefix stringByAppendingString:@"notes.md"]);
    if (ok && !job.cancelled)
      ok = [job->published writeToFile:p atomically:YES encoding:NSUTF8StringEncoding error:nil];
    dispatch_async(UI, ^{
      if (engine != job)
        return;
      engine = nil;
      [self
          bloodFinish:ok ? nil : (job->failure ?: @"Meeting processing failed. Tracks retained.")];
      if (ok && FLAG(showNotes))
        [self view:@"Meeting notes" text:job->published path:p];
    });
  });
}
- (void)reprocess {
  NSString *d = pick(@"Select a meeting folder", file(@"meetings"), YES);
  if (meetingFolder(d))
    [self processMeeting:d transcript:nil recorded:NO];
}
- (void)meetingNotes {
  NSString *p = pick(@"Select notes or transcript", file(@"meetings"), NO);
  if (!meetingFolder(p.stringByDeletingLastPathComponent) ||
      !EQ(p, p.stringByResolvingSymlinksInPath) || !EQ(p.pathExtension, @"md"))
    return;
  NSString *t = readText(p);
  if (!t)
    return;
  switch (aura_notes_action(H(self), FLAG(openCode) && [p hasSuffix:@"transcript.md"])) {
  case 1:
    [self view:@"Meeting notes" text:t path:p];
    break;
  case 2:
    [self processMeeting:p.stringByDeletingLastPathComponent transcript:t recorded:NO];
    break;
  }
}
- (void)expireMeetings {
  if (self.busy)
    return;
  for (NSString *n in [FM contentsOfDirectoryAtPath:file(@"meetings") error:nil]) {
    NSString *p = join(file(@"meetings"), n);
    NSDate *d = [FM attributesOfItemAtPath:p error:nil].fileModificationDate;
    if (meetingFolder(p) && d.timeIntervalSinceNow < 0 &&
        aura_retire(BYTES(VAL(retention)), -d.timeIntervalSinceNow))
      [FM trashItemAtURL:[NSURL fileURLWithPath:p] resultingItemURL:nil error:nil];
  }
}
- (void)trashMeeting {
  NSString *d = pick(@"Select meeting to move to Trash", file(@"meetings"), YES);
  if (meetingFolder(d) && ask(@"Move this meeting to Trash?", d, @"Cancel|Move to Trash") == 1001 &&
      !self.busy && ![FM trashItemAtURL:[NSURL fileURLWithPath:d] resultingItemURL:nil error:nil])
    [self bloodNotice:@"Could not move to Trash."];
}
- (void)installer {
  NSString *p = join(RES, @"AuraScribeMicrophone.pkg");
  if (![FM fileExistsAtPath:p] || ![WS openURL:[NSURL fileURLWithPath:p]])
    [self bloodNotice:@"Build the optional driver package first."];
}
- (void)stopFilter {
  if (!filtering)
    return;
  filtering = NO;
  SessionAudio *a = audio;
  audio = nil;
  [a->source stop];
  [a->source.inputNode removeTapOnBus:0];
  [a->player stop];
  [a->sink stop];
  [a->headphones stop];
  [a->monitor stop];
  [self redraw];
}
- (void)startFilter {
  if (![self bloodFlag:@"permission"]) {
    [self bloodFinish:nil];
    [self microphone];
    return;
  }
  SessionAudio *a = [SessionAudio new];
  a->source = [AVAudioEngine new];
  a->sink = [AVAudioEngine new];
  a->player = [AVAudioPlayerNode new];
  AVAudioInputNode *node = a->source.inputNode;
  if (!selectMic(node, VAL(filterUID)) ||
      (FLAG(voiceProcessing) && ![node setVoiceProcessingEnabled:YES error:nil])) {
    [self bloodFinish:@"Cannot configure microphone."];
    return;
  }
  if (FLAG(voiceProcessing))
    node.voiceProcessingAGCEnabled = FLAG(automaticGain);
  if (!FLAG(preview) && !selectMic(a->sink.outputNode, @"com.aurascribe.microphone.sink")) {
    [self bloodFinish:@"Install the virtual microphone or enable Preview."];
    return;
  }
  AVAudioFormat *f = [node outputFormatForBus:0];
  AVAudioFormat *out = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000 channels:1];
  AVAudioConverter *c = f.channelCount && f.sampleRate > 0
                            ? [[AVAudioConverter alloc] initFromFormat:f toFormat:out]
                            : nil;
  if (!c) {
    [self bloodFinish:@"Unsupported microphone format."];
    return;
  }
  [a->sink attachNode:a->player];
  [a->sink connect:a->player to:a->sink.mainMixerNode format:out];
  if (![a->sink startAndReturnError:nil]) {
    [self bloodFinish:@"Output unavailable."];
    return;
  }
  if (!FLAG(preview) && FLAG(monitor)) {
    a->monitor = [AVAudioEngine new];
    a->headphones = [AVAudioPlayerNode new];
    [a->monitor attachNode:a->headphones];
    [a->monitor connect:a->headphones to:a->monitor.mainMixerNode format:out];
    if (![a->monitor startAndReturnError:nil]) {
      [a->sink stop];
      [self bloodFinish:@"Headphone monitor unavailable."];
      return;
    }
    [a->headphones play];
  }
  [a->player play];
  __weak SessionAudio *weak = a;
  float gain = VAL(gain).floatValue, gate = VAL(gate).floatValue;
  [node installTapOnBus:0
             bufferSize:1024
                 format:f
                  block:^(AVAudioPCMBuffer *b, AVAudioTime *t) {
                    @autoreleasepool {
                      SessionAudio *x = weak;
                      if (!x || x.pending >= 5)
                        return;
                      AVAudioPCMBuffer *dest = [[AVAudioPCMBuffer alloc]
                          initWithPCMFormat:out
                              frameCapacity:ceil(b.frameLength * 48000 / f.sampleRate) + 128];
                      __block BOOL used = NO;
                      [c convertToBuffer:dest
                                       error:nil
                          withInputFromBlock:^AVAudioBuffer *(AVAudioPacketCount count,
                                                              AVAudioConverterInputStatus *s) {
                            *s = used ? AVAudioConverterInputStatus_NoDataNow
                                      : AVAudioConverterInputStatus_HaveData;
                            if (used)
                              return nil;
                            used = YES;
                            return b;
                          }];
                      if (!dest.frameLength)
                        return;
                      float *data = dest.floatChannelData[0];
                      float sum = 0;
                      for (unsigned i = 0; i < dest.frameLength; i++)
                        sum += data[i] * data[i];
                      float level = 10 * log10(MAX(1e-10, sum / dest.frameLength));
                      for (unsigned i = 0; i < dest.frameLength; i++)
                        data[i] = level < gate ? 0 : fmaxf(-1, fminf(1, data[i] * gain));
                      @synchronized(x) {
                        x.pending += x->headphones ? 2 : 1;
                      }
                      [x->headphones scheduleBuffer:dest
                                  completionHandler:^{
                                    @synchronized(x) {
                                      x.pending--;
                                    }
                                  }];
                      [x->player scheduleBuffer:dest
                              completionHandler:^{
                                @synchronized(x) {
                                  x.pending--;
                                }
                              }];
                      dispatch_async(UI, ^{
                        if (audio == x)
                          filterLevel.stringValue =
                              [NSString stringWithFormat:@"Input %.1f dB", level];
                      });
                    }
                  }];
  if (![a->source startAndReturnError:nil]) {
    [node removeTapOnBus:0];
    [a->player stop];
    [a->sink stop];
    [a->headphones stop];
    [a->monitor stop];
    [self bloodFinish:@"Microphone start failed."];
    return;
  }
  audio = a;
  filtering = YES;
  aura_device_ready(H(self), false);
}
@end
