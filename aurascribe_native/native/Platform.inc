static id axRead(id field, CFStringRef key) {
  if (!field)
    return nil;
  CFTypeRef v = NULL;
  if (AXUIElementCopyAttributeValue((__bridge AXUIElementRef)field, key, &v) != kAXErrorSuccess)
    return nil;
  return CFBridgingRelease(v);
}
static id focus(NSRunningApplication *a) {
  if (!a || !a.active || a.processIdentifier == getpid() || !AXIsProcessTrusted())
    return nil;
  id app = CFBridgingRelease(AXUIElementCreateApplication(a.processIdentifier));
  id v = axRead(app, kAXFocusedUIElementAttribute);
  if (aura_chat_editor(BYTES(a.bundleIdentifier ?: @"")) &&
      ![@[ @"AXTextArea", @"AXTextField", @"AXComboBox" ]
          containsObject:axRead(v, kAXRoleAttribute)])
    return nil;
  return EQ(axRead(v, kAXSubroleAttribute), @"AXSecureTextField") ? nil : v;
}
static void keyPress(CGKeyCode code, CGEventFlags flags, NSString *s) {
  for (int i = 0; i < 2; i++) {
    CGEventRef ev = CGEventCreateKeyboardEvent(NULL, code, !i);
    if (!ev)
      continue;
    CGEventSetFlags(ev, flags);
    if (s.length) {
      UniChar u[32];
      [s getCharacters:u range:NSMakeRange(0, s.length)];
      CGEventKeyboardSetUnicodeString(ev, s.length, u);
    }
    CGEventPost(kCGHIDEventTap, ev);
    CFRelease(ev);
  }
}
static OSStatus chord(EventHandlerCallRef c, EventRef event, void *data) {
  Host *h = (__bridge Host *)data;
  EventHotKeyID eid;
  if (GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, NULL, sizeof eid, NULL,
                        &eid) != noErr ||
      eid.signature != 'AuNa')
    return eventNotHandledErr;
  NSNumber *n = h->hotkeys[@(eid.id)][1];
  if (n) {
    // A held modifier can be the first key of a registered shortcut.
    if (aura_chord_interrupt(n.unsignedIntValue, h->phase, h->modifierStart,
                             (uint64_t)(MAX(0, NOW - h->started) * 1000)))
      aura_cancel(H(h), h->phase);
    aura_chord(H(h), n.unsignedIntValue, h->phase);
  }
  return noErr;
}
static AudioObjectPropertyAddress volumeAddress = {
    kAudioHardwareServiceDeviceProperty_VirtualMainVolume, kAudioObjectPropertyScopeOutput,
    kAudioObjectPropertyElementMain};
static NSArray *backupItems(NSPasteboard *pb) {
  NSMutableArray *items = [NSMutableArray array];
  for (NSPasteboardItem *old in pb.pasteboardItems) {
    NSPasteboardItem *copy = [NSPasteboardItem new];
    for (NSString *t in old.types) {
      NSData *d = [old dataForType:t];
      if (!d || ![copy setData:d forType:t])
        return nil;
    }
    [items addObject:copy];
  }
  return items;
}
static void restoreItems(NSPasteboard *pb, NSInteger expected, NSArray *items) {
  if (expected != pb.changeCount)
    return;
  [pb clearContents];
  if (items.count)
    [pb writeObjects:items];
}
#import "TextTools.inc"
@implementation Host (Platform)
// ChatGPT exposes no focused element until its renderer publishes the AX tree.
// Request it on activation, off the audio/startup path. A timeout can still
// mean the renderer is building its tree. Never use the window as a paste target.
- (void)prepareEditor:(NSNotification *)note {
  if (monitorTrusted != AXIsProcessTrusted())
    [self registerKeys];
  NSRunningApplication *a = WS.frontmostApplication;
  if (pinWindow && a.processIdentifier != owner.processIdentifier)
    pinInterrupted = YES;
  if (!a || !aura_chat_editor(BYTES(a.bundleIdentifier ?: @"")) || !AXIsProcessTrusted())
    return;
  dispatch_async(BG, ^{
    if (a.terminated)
      return;
    AXUIElementRef app = AXUIElementCreateApplication(a.processIdentifier);
    AXUIElementSetMessagingTimeout(app, .35);
    if (![axRead((__bridge id)app, CFSTR("AXEnhancedUserInterface")) boolValue])
      AXUIElementSetAttributeValue(app, CFSTR("AXEnhancedUserInterface"), kCFBooleanTrue);
    CFRelease(app);
  });
}
- (BOOL)sameWindow {
  if (!pinWindow || !owner.active || owner.terminated || !AXIsProcessTrusted())
    return NO;
  id app = CFBridgingRelease(AXUIElementCreateApplication(owner.processIdentifier));
  return EQ(pinWindow, axRead(app, kAXFocusedWindowAttribute));
}
- (void)retryPin:(NSUInteger)generation since:(double)start {
  if (generation != pinGeneration || pinned ||
      !aura_pin_retry(self.sameWindow, pinInterrupted, (uint64_t)((NOW - start) * 1000)))
    return;
  pinned = focus(owner);
  if (!pinned)
    later(.12, ^{
      [self retryPin:generation since:start];
    });
}
- (void)clearPin {
  pinGeneration++;
  if (pinMonitor)
    [NSEvent removeMonitor:pinMonitor];
  pinMonitor = pinWindow = pinned = nil;
  pinInterrupted = NO;
  owner = nil;
}
- (void)pin {
  [self clearPin];
  owner = WS.frontmostApplication;
  target = owner.bundleIdentifier ?: @"";
  pinned = focus(owner);
  if (!aura_chat_editor(BYTES(target)) || !owner.active || !AXIsProcessTrusted())
    return;
  id app = CFBridgingRelease(AXUIElementCreateApplication(owner.processIdentifier));
  pinWindow = axRead(app, kAXFocusedWindowAttribute);
  if (!pinWindow) {
    pinned = nil;
    return;
  }
  if (pinned)
    return;
  id initial = axRead(app, kAXFocusedUIElementAttribute);
  if (EQ(axRead(initial, kAXSubroleAttribute), @"AXSecureTextField"))
    return;
  [self prepareEditor:nil];
  __weak Host *weakHost = self;
  pinMonitor =
      [NSEvent addGlobalMonitorForEventsMatchingMask:NSEventMaskLeftMouseDown |
                                                     NSEventMaskRightMouseDown | NSEventMaskKeyDown
                                             handler:^(NSEvent *event) {
                                               Host *h = weakHost;
                                               if (h && !h->pinned)
                                                 h->pinInterrupted = YES;
                                             }];
  if (pinMonitor)
    [self retryPin:pinGeneration since:NOW];
}
- (void)endTarget {
  [self hideIndicator];
  [self clearPin];
}
- (void)hideIndicator {
  [hudSpinner stopAnimation:nil];
  [hud orderOut:nil];
}
- (void)updateWave:(double)level {
  if (!waveBars[0] || waveBars[0].hidden || WS.accessibilityDisplayShouldReduceMotion)
    return;
  CGFloat next = aura_wave_height(level, NSHeight(waveBars[6].frame));
  for (int i = 0; i < 7; i++) {
    CGFloat height = i == 6 ? next : NSHeight(waveBars[i + 1].frame);
    waveBars[i].frame = NSMakeRect(16 + 5 * i, 20 - height / 2, 3, height);
  }
}
- (void)show:(NSString *)s {
  [self displayIndicator:s listening:NO busy:NO];
}
- (void)displayIndicator:(NSString *)s listening:(BOOL)listening busy:(BOOL)busy {
  if (!hud) {
    hud = [[NSPanel alloc]
        initWithContentRect:NSMakeRect(0, 0, 240, 34)
                  styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                    backing:NSBackingStoreBuffered
                      defer:NO];
    hud.level = NSStatusWindowLevel;
    hud.hidesOnDeactivate = NO;
    hud.ignoresMouseEvents = YES;
    hud.collectionBehavior =
        NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary;
    hud.opaque = NO;
    hud.backgroundColor = NSColor.clearColor;
    hud.contentView.wantsLayer = YES;
    hud.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    hud.contentView.layer.backgroundColor =
        [NSColor colorWithSRGBRed:0.095 green:0.105 blue:0.135 alpha:0.98].CGColor;
    hud.contentView.layer.cornerRadius = 20;
    hud.contentView.layer.borderWidth = 1;
    hud.contentView.layer.borderColor = [NSColor colorWithWhite:1 alpha:0.16].CGColor;
    for (int i = 0; i < 7; i++) {
      NSView *bar = [[NSView alloc] initWithFrame:NSZeroRect];
      bar.wantsLayer = YES;
      bar.layer.cornerRadius = 1.5;
      bar.layer.backgroundColor =
          [NSColor colorWithSRGBRed:0.35 green:0.9 blue:0.78 alpha:1].CGColor;
      [hud.contentView addSubview:bar];
      waveBars[i] = bar;
    }
    hudSpinner = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(17, 12, 16, 16)];
    hudSpinner.style = NSProgressIndicatorStyleSpinning;
    hudSpinner.controlSize = NSControlSizeSmall;
    hudSpinner.indeterminate = YES;
    hudSpinner.displayedWhenStopped = YES;
    [hud.contentView addSubview:hudSpinner];
    hudText = [NSTextField labelWithString:@""];
    hudText.textColor = NSColor.whiteColor;
    hudText.font = [NSFont systemFontOfSize:14 weight:NSFontWeightMedium];
    hudText.alignment = NSTextAlignmentCenter;
    hudText.maximumNumberOfLines = 1;
    [hud.contentView addSubview:hudText];
  }
  BOOL reset = !hud.visible || waveBars[0].hidden;
  CGFloat seed[] = {5, 11, 17, 9, 21, 13, 6};
  for (int i = 0; i < 7; i++) {
    waveBars[i].hidden = !listening;
    if (listening && reset)
      waveBars[i].frame = NSMakeRect(16 + 5 * i, 20 - seed[i] / 2, 3, seed[i]);
  }
  hudSpinner.hidden = !busy;
  if (busy && !WS.accessibilityDisplayShouldReduceMotion)
    [hudSpinner startAnimation:nil];
  else
    [hudSpinner stopAnimation:nil];
  hudText.lineBreakMode = listening ? NSLineBreakByTruncatingHead : NSLineBreakByTruncatingTail;
  hudText.stringValue = s;
  CGFloat left = listening ? 56 : busy ? 40 : 16;
  NSRect frame = NSScreen.mainScreen.visibleFrame;
  CGFloat w = MIN(MIN(620, NSWidth(frame) - 32), MAX(148, ceil(hudText.intrinsicContentSize.width) + left + 16));
  [hud setFrame:NSMakeRect(round(NSMidX(frame) - w / 2),
                           FLAG(top) ? NSMaxY(frame) - 61 : NSMinY(frame) + 22, w, 40)
        display:NO];
  CGFloat height = ceil(hudText.intrinsicContentSize.height);
  hudText.frame = NSMakeRect(left, round((40 - height) / 2), w - left - 16, height);
  [hud orderFrontRegardless];
}
- (void)previewIndicator {
  [self displayIndicator:@"Listening" listening:YES busy:NO];
  later(2, ^{
    if (!phase && !waveBars[0].hidden)
      [self hideIndicator];
  });
}
- (void)permission {
  AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)
                                    @{(__bridge NSString *)kAXTrustedCheckOptionPrompt : @YES});
}
- (void)microphone {
  [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio
                           completionHandler:^(BOOL ok) {
                             dispatch_async(UI, ^{
                               [self bloodNotice:ok ? @"Microphone ready"
                                                    : @"Enable Microphone in Privacy & Security."];
                             });
                           }];
}
- (void)screenPermission {
  CGRequestScreenCaptureAccess();
}
- (void)bloodLogin:(NSNumber *)enabled {
  NSError *e = nil;
  if (enabled.boolValue)
    [SMAppService.mainAppService registerAndReturnError:&e];
  else
    [SMAppService.mainAppService unregisterAndReturnError:&e];
  if (e)
    [self bloodNotice:e.localizedDescription];
  [self redraw];
}
- (void)bloodDuck {
  if (FLAG(pauseBrowser)) {
    NSString *browser = WS.frontmostApplication.bundleIdentifier;
    NSString *token = [@"__aura_" stringByAppendingString:NSUUID.UUID.UUIDString];
    if (browser && browserMedia(browser, token, NO)) {
      pausedBrowser = browser;
      mediaToken = token;
    }
  }
  NSString *action = VAL(duck);
  if (EQ(action, @"unchanged"))
    return;
  AudioObjectPropertyAddress a = {kAudioHardwarePropertyDefaultOutputDevice,
                                  kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
  UInt32 n = 4;
  if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &n, &volumeDevice) ||
      AudioObjectGetPropertyData(volumeDevice, &volumeAddress, 0, NULL, &n, &originalVolume))
    return;
  if (FLAG(speakersOnly) && !internalSpeakers(volumeDevice)) return;
  changedVolume = EQ(action, @"mute") ? 0 : MIN(originalVolume, MAX(0, VAL(duckLevel).floatValue));
  ducked =
      AudioObjectSetPropertyData(volumeDevice, &volumeAddress, 0, NULL, 4, &changedVolume) == 0;
}
- (void)restore {
  if (pausedBrowser) {
    browserMedia(pausedBrowser, mediaToken, YES);
    pausedBrowser = mediaToken = nil;
  }
  if (!ducked)
    return;
  ducked = NO;
  UInt32 n = 4;
  float v;
  if (!AudioObjectGetPropertyData(volumeDevice, &volumeAddress, 0, NULL, &n, &v) &&
      fabs(v - changedVolume) < .005)
    AudioObjectSetPropertyData(volumeDevice, &volumeAddress, 0, NULL, n, &originalVolume);
}
- (BOOL)stillPinned {
  return pinned && !pinInterrupted && (!pinWindow || self.sameWindow) && EQ(pinned, focus(owner));
}
- (void)send:(NSString *)text completion:(void (^)(BOOL, BOOL))completion {
  if (!text.length || !self.stillPinned) {
    completion(NO, NO);
    return;
  }
  NSString *v = [[NSBundle bundleWithURL:owner.bundleURL]
      objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
  BOOL chrome = [@[ @"com.google.Chrome", @"org.chromium.Chromium", @"com.microsoft.edgemac" ]
                    containsObject:target] &&
                (v.integerValue == 155 || v.integerValue == 156);
  BOOL terminal = [@[ @"com.apple.Terminal", @"com.googlecode.iterm2", @"com.mitchellh.ghostty" ]
      containsObject:target];
  if (chrome || (terminal && !FLAG(terminal))) {
    for (NSUInteger i = 0; i < text.length;) {
      NSRange r = [text rangeOfComposedCharacterSequenceAtIndex:i];
      if (r.length > 32 || !owner.active) {
        completion(NO, NO);
        return;
      }
      NSString *c = [text substringWithRange:r];
      if (EQ(c, @"\n"))
        keyPress(36, kCGEventFlagMaskShift, nil);
      else
        keyPress(0, 0, c);
      i = NSMaxRange(r);
    }
    completion(YES, NO);
    return;
  }
  NSPasteboard *pb = NSPasteboard.generalPasteboard;
  BOOL restore = [self bloodFlag:@"restore"];
  NSInteger initial = pb.changeCount;
  NSArray *backup = restore ? backupItems(pb) : @[];
  if (!backup) {
    completion(NO, NO);
    return;
  }
  if (!self.stillPinned || initial != pb.changeCount) {
    completion(NO, NO);
    return;
  }
  [pb clearContents];
  BOOL ok = [pb setString:text forType:NSPasteboardTypeString];
  NSInteger change = pb.changeCount;
  if (ok && self.stillPinned) {
    keyPress(9, kCGEventFlagMaskCommand, nil);
    if (releasedAt && timings)
      timings = [timings stringByAppendingFormat:@" · paste dispatched %.0f ms after stop",
                                                 (NOW - releasedAt) * 1000];
  } else
    ok = NO;
  later(.25, ^{
    if (restore)
      restoreItems(pb, change, backup);
    completion(ok, terminal);
  });
}
- (void)bloodInsert:(NSString *)text explicit:(BOOL)manual {
  // Returning to an app never authorizes pasting into a different field.
  if (!manual && pinned && !owner.active && !owner.terminated && [self bloodFlag:@"returnToApp"]) {
    NSUInteger generation = pinGeneration;
    [owner activateWithOptions:0];
    later(.25, ^{
      if (generation != pinGeneration || self->phase != 3) return;
      if (self->owner.active && (!self->pinWindow || self.sameWindow) && EQ(self->pinned,focus(self->owner)))
        self->pinInterrupted = NO;
      [self deliverPinned:text];
    });
    return;
  }
  [self deliverPinned:text];
}
- (void)deliverPinned:(NSString *)text {
  if (self.stillPinned && [self bloodFlag:@"smartSpacing"] && !raw)
    text = spacedInsertion(pinned,text);
  [self send:text
      completion:^(BOOL ok, BOOL fallback) {
        aura_insertion(H(self), !ok, fallback);
      }];
}
- (void)bloodSendLive:(NSString *)s final:(BOOL)done {
  NSMutableDictionary *session = typing;
  [self send:s
      completion:^(BOOL ok, BOOL fallback) {
        if (typing == session)
          aura_ack(H(self), H(session), done, !ok);
      }];
}
- (void)bloodDelay:(NSString *)text seconds:(double)s {
  later(s, ^{
    aura_test_target(H(self), H(text));
  });
}
- (void)bloodTestPaste:(NSString *)text {
  [self send:text
      completion:^(BOOL ok, BOOL f) {
        aura_test_sent(H(self), H(text), !ok);
      }];
}
- (void)paste {
  aura_paste(H(self));
}
- (void)copyLast {
  if (last) {
    [NSPasteboard.generalPasteboard clearContents];
    [NSPasteboard.generalPasteboard setString:last forType:NSPasteboardTypeString];
  }
}
- (void)smartCommand {
  [self pin];
  selection = axRead(pinned, kAXSelectedTextAttribute);
  selectionRange = axRead(pinned, kAXSelectedTextRangeAttribute);
  aura_selected(H(self), H(selection));
}
- (void)replacePinnedSelection {
  [owner activateWithOptions:0];
  later(.25, ^{
    if (!self.stillPinned || !selectionRange ||
        !EQ(selectionRange, axRead(pinned, kAXSelectedTextRangeAttribute)) ||
        !EQ(selection, axRead(pinned, kAXSelectedTextAttribute))) {
      [self bloodFinish:@"Selection changed. Use Paste last dictation."];
      return;
    }
    [self bloodInsert:last explicit:NO];
  });
}
- (void)keyEvent:(NSEvent *)event {
  if (event.type != NSEventTypeFlagsChanged) {
    tapCount = 0;
    return;
  }
  unsigned code = event.keyCode;
  BOOL down = CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, code);
  if (!down && (code == 59 || code == 62)) {
    tapCount = NOW - tapped < .45 ? tapCount + 1 : 1;
    tapped = NOW;
  }
  unsigned op = aura_key_event(BYTES(VAL(binding)), code, down, tapCount);
  if (op == 3)
    tapCount = 0;
  if (op) {
    NSEventModifierFlags modifiers =
        event.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl |
                               NSEventModifierFlagOption | NSEventModifierFlagShift);
    if (op == 1 && modifiers && (modifiers & (modifiers - 1)))
      return;
    BOOL starting = op == 1 && !phase;
    aura_modifier_event(H(self), phase, op == 2);
    if (starting && phase == 1)
      modifierStart = YES;
  }
}
- (BOOL)applyChords:(NSArray *)list {
  if (list.count != 10 && list.count != 24)
    return NO;
  NSMutableDictionary *next = [NSMutableDictionary dictionary];
  NSMutableArray *fresh = [NSMutableArray array];
  for (unsigned i = 0; i < list.count / 2; i++) {
    if (EQ(list[2 * i + 1], @"Off"))
      continue;
    NSString *s = [NSString stringWithFormat:@"%@:%@", list[i * 2], list[i * 2 + 1]];
    unsigned key = aura_shortcut(BYTES(s));
    if (!key || next[@(key)])
      goto reject;
    EventHotKeyRef ref = [hotkeys[@(key)][0] pointerValue];
    if (!ref) {
      if (RegisterEventHotKey(key & 255, key >> 8, (EventHotKeyID){'AuNa', key},
                              GetApplicationEventTarget(), 0, &ref))
        goto reject;
      [fresh addObject:[NSValue valueWithPointer:ref]];
    }
    next[@(key)] = @[ [NSValue valueWithPointer:ref], @(i) ];
  }
  for (NSNumber *k in hotkeys)
    if (!next[k])
      UnregisterEventHotKey([hotkeys[k][0] pointerValue]);
  hotkeys = next;
  return YES;
reject:
  for (NSValue *v in fresh)
    UnregisterEventHotKey(v.pointerValue);
  [self bloodNotice:@"Shortcut conflict. Previous bindings kept."];
  return NO;
}
- (void)registerKeys {
  monitorTrusted = AXIsProcessTrusted();
  if (globalMonitor)
    [NSEvent removeMonitor:globalMonitor];
  if (localMonitor)
    [NSEvent removeMonitor:localMonitor];
  globalMonitor = localMonitor = nil;
  if (!keyboardHandler) {
    EventTypeSpec spec = {kEventClassKeyboard, kEventHotKeyPressed};
    InstallEventHandler(GetApplicationEventTarget(), chord, 1, &spec, (__bridge void *)self,
                        &keyboardHandler);
    NSArray *a = [D arrayForKey:@"chords"];
    if (a)
      [self applyChords:a];
  }
  if (EQ(VAL(binding), @"Disabled"))
    return;
  NSEventMask mask = NSEventMaskFlagsChanged | NSEventMaskKeyDown;
  globalMonitor = [NSEvent addGlobalMonitorForEventsMatchingMask:mask
                                                         handler:^(NSEvent *e) {
                                                           [self keyEvent:e];
                                                         }];
  localMonitor = [NSEvent addLocalMonitorForEventsMatchingMask:mask
                                                       handler:^NSEvent *(NSEvent *e) {
                                                         [self keyEvent:e];
                                                         return e;
                                                       }];
}
- (void)assignShortcut {
  NSArray *currentKeys =
      [D arrayForKey:@"chords"]
          ?: @[ @"⌃⌥", @"Off", @"⌃⌥", @"Off", @"⌃⌥", @"Off", @"⌃⌥", @"Off", @"⌃⌥", @"Off" ];
  if (currentKeys.count != 10 && currentKeys.count != 24)
    return;
  while (currentKeys.count < 24)
    currentKeys = [currentKeys arrayByAddingObjectsFromArray:@[ @"⌃⌥⌘", @"Off" ]];
  NSMutableArray *list = [NSMutableArray array];
  if (aura_shortcuts(H(currentKeys), H(list)) && [self applyChords:list])
    [D setObject:list forKey:@"chords"];
}
- (void)appModel {
  NSString *path = pick(@"Choose an app to match for dictation", @"/Applications", NO);
  if (!path)
    return;
  NSString *bundle = [NSBundle bundleWithPath:path].bundleIdentifier;
  if (!bundle.length || !EQ(path.pathExtension, @"app")) {
    [self bloodNotice:@"Choose a macOS app."];
    return;
  }
  NSString *key = [@"appModel." stringByAppendingString:bundle];
  NSArray *choices = [@[ @"Use keyboard or default" ] arrayByAddingObjectsFromArray:installed()];
  NSInteger i = [choices indexOfObject:[D stringForKey:key] ?: @""];
  long n = aura_picker(H(@"Speech model for this application"), H(bundle), H(choices),
                       i == NSNotFound ? 0 : i);
  if (n == 0)
    [D removeObjectForKey:key];
  if (n > 0 && n < choices.count)
    [D setObject:choices[n] forKey:key];
}
- (void)keyboardModel {
  NSString *k = keyboard();
  NSArray *options = [@[ @"Use default" ] arrayByAddingObjectsFromArray:installed()];
  long n = aura_picker(H(@"Keyboard model"), H(k), H(options), 0);
  NSString *name = [@"modelFor." stringByAppendingString:k];
  if (n == 0)
    [D removeObjectForKey:name];
  else if (n > 0 && n < options.count)
    [D setObject:options[n] forKey:name];
}
- (void)device:(NSString *)key {
  NSMutableArray *labels = [NSMutableArray arrayWithObject:@"System default"],
                 *ids = [NSMutableArray arrayWithObject:@""];
  for (AVCaptureDevice *d in [AVCaptureDeviceDiscoverySession
           discoverySessionWithDeviceTypes:@[
             AVCaptureDeviceTypeMicrophone, AVCaptureDeviceTypeExternal
           ]
                                 mediaType:AVMediaTypeAudio
                                  position:AVCaptureDevicePositionUnspecified]
           .devices) {
    [labels addObject:d.localizedName];
    [ids addObject:d.uniqueID];
  }
  long n = aura_picker(H(@"Audio input"), H(@""), H(labels), 0);
  if (n >= 0 && n < ids.count)
    [D setObject:ids[n] forKey:key];
}
- (void)microphoneDevice {
  [self device:@"inputUID"];
}
- (void)filterDevice {
  [self device:@"filterUID"];
}
@end
