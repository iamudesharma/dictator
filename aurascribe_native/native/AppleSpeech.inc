// Speech.framework owns its models. Never fall back to the network or ask
// permission during launch, a comparison run or an automation request.
static NSString *const appleID = @"apple_speech";
static BOOL appleEnabled(void) {
  return FLAG(appleSpeechEnabled) &&
         SFSpeechRecognizer.authorizationStatus == SFSpeechRecognizerAuthorizationStatusAuthorized;
}
static SFSpeechRecognizer *offlineRecognizer(NSString *language) {
  NSLocale *locale = !language.length || EQ(language, @"auto")
                         ? NSLocale.currentLocale
                         : [NSLocale localeWithLocaleIdentifier:language];
  SFSpeechRecognizer *recognizer = [[SFSpeechRecognizer alloc] initWithLocale:locale];
  return recognizer.supportsOnDeviceRecognition ? recognizer : nil;
}

// Called on a background decode queue. Keep callbacks off the main thread
// so cancellation and headless file transcription can finish independently.
static NSString *appleDecode(NSString *path, NSString *language, BOOL (^cancelled)(void),
                             NSString **error) {
  if (!appleEnabled()) {
    *error = @"Select Apple Speech again to enable Speech Recognition.";
    return nil;
  }
  SFSpeechRecognizer *recognizer = offlineRecognizer(language);
  if (!recognizer) {
    *error = @"Apple Speech is unavailable offline for this language.";
    return nil;
  }
  NSOperationQueue *callbacks = [NSOperationQueue new];
  callbacks.maxConcurrentOperationCount = 1;
  recognizer.queue = callbacks;
  SFSpeechURLRecognitionRequest *request =
      [[SFSpeechURLRecognitionRequest alloc] initWithURL:[NSURL fileURLWithPath:path]];
  request.requiresOnDeviceRecognition = YES;
  request.shouldReportPartialResults = NO;
  dispatch_semaphore_t done = dispatch_semaphore_create(0);
  __block NSString *answer = nil, *problem = nil;
  SFSpeechRecognitionTask *task =
      [recognizer recognitionTaskWithRequest:request resultHandler:^(SFSpeechRecognitionResult *r, NSError *e) {
        if ((!r.final && !e) || answer || problem) return;
        if (r.final) answer = r.bestTranscription.formattedString ?: @"";
        else problem = e.localizedDescription;
        dispatch_semaphore_signal(done);
      }];
  double deadline = NOW + 120;
  while (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC))) {
    if (cancelled() || NOW >= deadline || !task) {
      [task cancel];
      if (!cancelled()) *error = @"Apple Speech could not complete offline recognition.";
      return nil;
    }
  }
  *error = problem;
  return answer;
}
