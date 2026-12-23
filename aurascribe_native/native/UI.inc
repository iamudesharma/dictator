static void exercise(Host *);
// Two strokes of the Aura mark, optically spaced for a 1x menu bar.
// A template lets AppKit choose the color for selection and light/dark menus.
static NSImage *auraMark(void) {
  static NSImage *mark;
  static dispatch_once_t once;
  dispatch_once(&once, ^{
    mark = [NSImage imageWithSize:NSMakeSize(20, 18) flipped:NO drawingHandler:^BOOL(NSRect rect) {
      NSBezierPath *path = [NSBezierPath bezierPath];
      [path moveToPoint:NSMakePoint(1.5, 3)];
      [path curveToPoint:NSMakePoint(11, 16) controlPoint1:NSMakePoint(5, 3)
           controlPoint2:NSMakePoint(6, 16)];
      [path curveToPoint:NSMakePoint(18, 8) controlPoint1:NSMakePoint(14, 16)
           controlPoint2:NSMakePoint(16, 12)];
      [path moveToPoint:NSMakePoint(6, 2)];
      [path curveToPoint:NSMakePoint(13, 8) controlPoint1:NSMakePoint(9, 3)
           controlPoint2:NSMakePoint(10, 8)];
      [path curveToPoint:NSMakePoint(18.5, 3) controlPoint1:NSMakePoint(16, 8)
           controlPoint2:NSMakePoint(17, 3)];
      path.lineWidth = 2.4;
      path.lineCapStyle = NSLineCapStyleRound;
      [NSColor.blackColor setStroke];
      [path stroke];
      return YES;
    }];
    mark.template = YES;
    mark.accessibilityDescription = @"AuraScribe Native";
  });
  return mark;
}
@implementation Host
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
  serial = dispatch_queue_create("org.aurascribe.native.worker", DISPATCH_QUEUE_SERIAL);
  item = [NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
  item.menu = [NSMenu new];
  item.menu.delegate = self;
  item.menu.autoenablesItems = NO;
  [self bloodStatus:@"Ready"];
  hotkeys = [NSMutableDictionary dictionary];
  if (testing) {
    if (![NSProcessInfo.processInfo.arguments containsObject:@"--measure"])
      dispatch_async(UI, ^{
        exercise(self);
      });
    return;
  }
  opening = YES;
  [self practice];
  [self connect:nil];
}
- (void)connect:(NSString *)chosen {
  result.stringValue = @"Opening project…";
  [self bloodStatus:result.stringValue];
  for (NSView *v in practice.contentView.subviews)
    if ([v isKindOfClass:NSButton.class])
      [(NSButton *)v setEnabled:NO];
  editor.editable = NO;
  later(2, ^{
    if (opening)
      result.stringValue = @"Check volume access";
  });
  dispatch_async(BG, ^{
    BOOL ok = prepare(chosen);
    dispatch_async(UI, ^{
      if (!ok) {
        NSInteger choice =
            ask(@"Project storage unavailable",
                @"Choose the writable AuraScribe project containing .aurascribe/models. Check "
                @"external volume access in System Settings.",
                @"Choose project…|Retry|Quit");
        if (choice == 1001) {
          [self connect:chosen];
          return;
        }
        NSString *p = choice == 1000 ? pick(@"Choose the project containing .aurascribe",
                                            NSHomeDirectory(), YES)
                                     : nil;
        if (!p) {
          [NSApp terminate:nil];
          return;
        }
        [self connect:join(p, @".aurascribe")];
        return;
      }
      if (chosen)
        [D setObject:chosen forKey:@"storage"];
      opening = NO;
      for (NSView *v in practice.contentView.subviews)
        if ([v isKindOfClass:NSButton.class])
          [(NSButton *)v setEnabled:YES];
      editor.editable = YES;
      [self ready];
    });
  });
}
- (void)ready {
  NSArray *available = installed();
  if (![available containsObject:VAL(model)] && available.count) {
    NSString *k = [available containsObject:@"moonshine"] ? @"moonshine" : available.firstObject;
    [D setObject:k forKey:@"model"];
  }
  result.stringValue = available.count ? @"Ready" : @"Choose a model";
  practiceModel.title = VAL(model);
  [self bloodStatus:@"Ready"];
  [self registerKeys];
  [WS.notificationCenter addObserver:self
                            selector:@selector(prepareEditor:)
                                name:NSWorkspaceDidActivateApplicationNotification
                              object:nil];
  [self prepareEditor:nil];
  aura_startup(H(self));
  pressure = dispatch_source_create(DISPATCH_SOURCE_TYPE_MEMORYPRESSURE, 0,
                                    DISPATCH_MEMORYPRESSURE_WARN | DISPATCH_MEMORYPRESSURE_CRITICAL,
                                    serial);
  dispatch_source_set_event_handler(pressure, ^{
    retire();
  });
  dispatch_resume(pressure);
  [NSTimer scheduledTimerWithTimeInterval:43200
                                  repeats:YES
                                    block:^(NSTimer *t) {
                                      [self expireText];
                                      [self bloodInvoke:@"expireShots"];
                                      if (FLAG(updates))
                                        [self bloodInvoke:@"checkAtLaunch"];
                                    }];
  NSArray *args = NSProcessInfo.processInfo.arguments;
  if ([args containsObject:@"--settings"]) {
    [practice orderOut:nil];
    [self settings];
  } else if ([args containsObject:@"--mic-check"])
    [self bloodInvoke:@"micCheck"];
  if ([args containsObject:@"--launch-check"]) {
    NSDictionary *report = @{
      @"pid" : @(getpid()),
      @"visible" : @(practice.visible),
      @"ready" : @(recordButton.enabled),
      @"models" : available,
      @"mic" : @([self bloodFlag:@"permission"]),
      @"ax" : @(AXIsProcessTrusted())
    };
    save(report, file(@"reports/launch.json"));
  }
}
- (BOOL)applicationShouldHandleReopen:(NSApplication *)a hasVisibleWindows:(BOOL)b {
  if (!b)
    [self practice];
  return YES;
}
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)app {
  if (opening)
    return NSTerminateNow;
  if (installing)
    return NSTerminateCancel;
  if (movie || meetingPath || (audio && !filtering)) {
    [self bloodNotice:@"Stop recording before quitting."];
    return NSTerminateCancel;
  }
  [self bloodInvoke:@"cancelResources"];
  [self bloodInvoke:@"stopFilter"];
  [transfer cancel];
  [self restore];
  dispatch_async(serial, ^{
    retire();
  });
  return NSTerminateNow;
}
- (BOOL)busy {
  return movie != nil || aura_busy(phase, meetingPath != nil, filtering);
}
- (void)bloodStatus:(NSString *)s {
  message = s ?: @"Ready";
  NSString *symbol = movie ? @"record.circle.fill"
                     : phase == 1 || meetingPath || filtering ? @"waveform"
                     : phase ? @"ellipsis.circle" : nil;
  item.button.title = movie ? @" REC" : @"";
  item.button.image = symbol ? [NSImage imageWithSystemSymbolName:symbol
                                         accessibilityDescription:message] : auraMark();
  item.button.toolTip = [@"AuraScribe Native · " stringByAppendingString:message];
  item.button.accessibilityLabel = @"AuraScribe Native";
  item.button.accessibilityValue = message;
}
- (void)bloodNotice:(NSString *)s {
  [self bloodStatus:s];
  [self show:s];
  later(4, ^{
    if (!phase && message == s)
      [self hideIndicator];
  });
}
- (void)bloodAdvance:(uint32_t)n {
  phase = aura_step(phase, n);
  [self bloodStatus:message];
  if (page == 7 || page == 8)
    [self redraw];
}
- (void)bloodFinish:(NSString *)err {
  aura_finished(H(self), H(err));
}
- (void)bloodInvoke:(NSString *)key {
  SEL sel = NSSelectorFromString(key);
  if (![self respondsToSelector:sel]) {
    [self bloodNotice:[@"Unavailable action: " stringByAppendingString:key]];
    return;
  }
  ((void (*)(id, SEL))[self methodForSelector:sel])(self, sel);
}
- (void)bloodClick:(id)sender {
  if (opening)
    return;
  NSString *k = [sender identifier];
  aura_click(H(self), BYTES(k), (uint32_t)MAX(0, [sender tag]));
}
- (void)toggle:(NSButton *)b {
  if (opening) {
    b.state = FLAG(live);
    return;
  }
  NSNumber *v = @(b.state == NSControlStateValueOn);
  aura_preference(H(self), BYTES(b.identifier), H(v));
  if (EQ(b.identifier, @"live"))
    for (NSWindow *w in @[ practice ?: NSNull.null, settings ?: NSNull.null ]) {
      if (![w isKindOfClass:NSWindow.class])
        continue;
      for (NSView *control in w.contentView.subviews)
        if (EQ(control.identifier, @"live"))
          [(NSButton *)control setState:FLAG(live)];
    }
}
- (void)choose:(NSPopUpButton *)b {
  NSString *v = b.titleOfSelectedItem;
  BOOL retention = EQ(b.identifier, @"textDays") || EQ(b.identifier, @"shotDays");
  NSString *old = [D stringForKey:b.identifier];
  if (retention && v.integerValue && (!old.integerValue || v.integerValue < old.integerValue) &&
      ask(@"Shorten private history?",
          @"Entries older than the new limit will be removed. Exports stay in place.",
          @"Cancel|Apply") != 1001) {
    [b selectItemWithTitle:old];
    return;
  }
  aura_preference(H(self), BYTES(b.identifier), H(v));
  if (EQ(b.identifier, @"textDays")) {
    [self bloodInvoke:@"expireText"];
    [self redraw];
  }
  if (EQ(b.identifier, @"shotDays"))
    [self bloodInvoke:@"expireShots"];
  if (EQ(b.identifier, @"live"))
    for (NSWindow *w in @[ practice ?: NSNull.null, settings ?: NSNull.null ]) {
      if (![w isKindOfClass:NSWindow.class])
        continue;
      for (NSView *control in w.contentView.subviews)
        if (EQ(control.identifier, @"live"))
          [(NSButton *)control setState:FLAG(live)];
    }
}
- (void)textDidChange:(NSNotification *)n {
  NSTextView *v = n.object;
  NSString *key = v.identifier;
  KEY(draft) {
    draft = v.string;
    return;
  }
  KEY(query) {
    historyQuery = v.string;
    historyView.string = [self bloodValue:@"entries"];
    return;
  }
  if ([@[ @"commands", @"profiles", @"hints", @"rules" ] containsObject:key])
    [D setObject:v.string forKey:key];
}
- (void)bloodBind:(id)v as:(NSString *)key {
  KEY(record) recordButton = v;
  KEY(practiceModel) practiceModel = v;
  KEY(result) result = v;
  KEY(notes) notes = v;
  KEY(practice) editor = v;
  KEY(entries) historyView = v;
  KEY(filterLevel) filterLevel = v;
}
- (void)redraw {
  practiceModel.title = VAL(model);
  if (!settings)
    return;
  settings.contentView.subviews = @[];
  historyView = nil;
  filterLevel = nil;
  aura_render(H(settings.contentView), H(self), page);
}
- (void)bloodPage:(uint32_t)n {
  page = n;
  [self settings];
}
- (void)settings {
  if (!settings) {
    settings = O(aura_window(false));
    settings.delegate = self;
  }
  [self redraw];
  [NSApp activateIgnoringOtherApps:YES];
  [settings makeKeyAndOrderFront:nil];
}
- (void)practice {
  if (!practice) {
    practice = O(aura_window(true));
    practice.delegate = self;
    aura_render(H(practice.contentView), H(self), 14);
  }
  [NSApp activateIgnoringOtherApps:YES];
  [practice makeKeyAndOrderFront:nil];
}
- (void)windowWillClose:(NSNotification *)n {
  if (n.object == settings) {
    settings = nil;
    filterLevel = nil;
    historyView = nil;
  } else if (n.object == practice && local)
    [self bloodInvoke:@"cancel"];
}
- (void)view:(NSString *)title text:(NSString *)text path:(NSString *)p {
  noteSource = text ?: @"";
  [NSApp activateIgnoringOtherApps:YES];
  BOOL ok = aura_viewer(H(self), H(title), p != nil);
  if (local)
    [self bloodInvoke:@"cancel"];
  if (ok && p &&
      ![notes.string writeToFile:p atomically:YES encoding:NSUTF8StringEncoding error:nil])
    [self bloodNotice:@"Could not save notes."];
  notes = nil;
  noteSource = nil;
}
- (BOOL)bloodFlag:(NSString *)key {
  KEY(permission)
  return [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio] ==
         AVAuthorizationStatusAuthorized;
  KEY(trusted) return AXIsProcessTrusted();
  KEY(front) return NSApp.active;
  KEY(visible) return settings.visible || practice.visible || NSApp.modalWindow != nil;
  KEY(screenAllowed) return CGPreflightScreenCaptureAccess();
  KEY(login) return SMAppService.mainAppService.status == SMAppServiceStatusEnabled;
  KEY(busy) return self.busy;
  KEY(download) return transfer != nil;
  KEY(showStatus) return message.length && !EQ(message, @"Ready");
  KEY(movie) return movie != nil;
  KEY(pendingOCR) return pendingOCR.length && NOW < pendingUntil;
  KEY(meetingPaused) return meetingPaused;
  KEY(meetingMuted) return meetingMuted;
  KEY(meetingHasMic) return meetingHasMic;
  KEY(meeting) return meetingPath != nil;
  KEY(filtering) return filtering;
  KEY(last) return last != nil;
  KEY(checking) return checking;
  KEY(worker) return engine != nil;
  KEY(typing) return typing != nil;
  KEY(editorKey) return NSApp.active && (practice.keyWindow || notes != nil);
  KEY(local) return local;
  KEY(localRecording) return local && phase == 1;
  KEY(snapshot) return (typing || [snapshot[@"liveText"] boolValue]) && !stream;
  KEY(textModel) return weight(@"grammar") || weight(@"gemma");
  return [(snapshot[key] ?: [D objectForKey:key]) boolValue];
}
- (void)bloodCopy:(NSString *)value {
  [NSPasteboard.generalPasteboard clearContents];
  [NSPasteboard.generalPasteboard setString:value forType:NSPasteboardTypeString];
}
- (void)expireText {
  NSInteger days = VAL(textDays).integerValue;
  if (!days)
    return;
  NSArray *rows = self.bloodHistory;
  if (![rows isKindOfClass:NSArray.class])
    return;
  NSISO8601DateFormatter *fmt = [NSISO8601DateFormatter new];
  NSMutableArray *kept = [NSMutableArray array];
  for (id row in rows) {
    id value = [row isKindOfClass:NSDictionary.class] ? row[@"date"] : nil;
    NSDate *date = [value isKindOfClass:NSString.class] ? [fmt dateFromString:value] : nil;
    if (!date || -date.timeIntervalSinceNow < days * 86400)
      [kept addObject:row];
  }
  if (kept.count < rows.count)
    [self bloodSaveHistory:kept];
}
- (NSArray *)bloodHistory {
  return [FM fileExistsAtPath:file(@"history.json")] ? load(file(@"history.json")) : @[];
}
- (void)bloodSaveHistory:(NSArray *)rows {
  if (!save(rows, file(@"history.json")))
    [self bloodStatus:@"History save failed."];
}
- (NSString *)bloodDate {
  return [[NSISO8601DateFormatter new] stringFromDate:NSDate.date];
}
- (NSString *)bloodValue:(NSString *)key {
  KEY(originalText) return originalText ?: @"";
  KEY(recovery) return last ?: @"";
  KEY(currentModel) return current ?: VAL(model);
  KEY(sampleModel) return testing ? (current ?: @"moonshine") : VAL(model);
  KEY(heading) return [@"AuraScribe Native · " stringByAppendingString:VAL(binding)];
  KEY(status) return message;
  KEY(modelTitle) return [@"Speech model · " stringByAppendingString:VAL(model)];
  KEY(practice) return @"";
  KEY(notes) return noteSource ?: @"";
  KEY(draft) return draft ?: @"";
  KEY(query) return historyQuery ?: @"";
  KEY(entries) {
    NSMutableArray *rows = [NSMutableArray array];
    for (NSDictionary *r in self.bloodHistory)
      if (!historyQuery.length ||
          [r[@"text"] localizedCaseInsensitiveContainsString:historyQuery] ||
          [r[@"raw"] localizedCaseInsensitiveContainsString:historyQuery])
        [rows addObject:[NSString stringWithFormat:@"%@   ·   %@\n%@", r[@"date"], r[@"model"],
                                                   r[@"text"]]];
    return [rows componentsJoinedByString:@"\n\n"];
  }
  KEY(inventory) {
    NSMutableArray *names = [NSMutableArray array];
    for (NSString *k in installed())
      [names addObject:[catalog[k] firstObject][@"name"]];
    [names sortUsingSelector:@selector(localizedStandardCompare:)];
    return [NSString stringWithFormat:@"Selected · %@\n\n%@", [catalog[VAL(model)] firstObject][@"name"] ?: VAL(model),
                                      [names componentsJoinedByString:@"\n"]];
  }
  KEY(storage)
  return
      [NSString stringWithFormat:@"Private data\n%@\n\nShared read-only weights\n%@", root, shared];
  KEY(runtime)
  return [NSString stringWithFormat:@"%@ · %@\nAccessibility %@ · worker %@\n%@", message,
                                    VAL(model), AXIsProcessTrusted() ? @"ready" : @"off",
                                    engine ? @"running" : @"idle", timings ?: @""];
  return snapshot[key] ?: [D stringForKey:key] ?: @"";
}
- (NSMenu *)modelMenu {
  NSMenu *m = [NSMenu new];
  m.autoenablesItems = NO;
  NSArray *ordered = [catalog.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString *a, NSString *b) {
    NSString *left = [catalog[a] firstObject][@"name"];
    return [left localizedStandardCompare:[catalog[b] firstObject][@"name"]];
  }];
  for (NSString *k in ordered) {
    if (aura_engine(BYTES(k)) == 4)
      continue;
    NSString *t = [catalog[k] firstObject][@"name"];
    aura_model_item(H(m), H(self), BYTES(k), BYTES(t), missingBytes(k), EQ(k, VAL(model)));
  }
  aura_model_item(H(m), H(self), NULL, 0, NULL, 0, false, false);
  return m;
}
- (void)menuNeedsUpdate:(NSMenu *)menu {
  if (menu != item.menu)
    return;
  [menu removeAllItems];
  if (opening) {
    [menu addItemWithTitle:@"Opening project…" action:nil keyEquivalent:@""];
    [menu addItemWithTitle:@"Quit" action:@selector(terminate:) keyEquivalent:@"q"];
    return;
  }
  aura_menu(H(menu), H(self), phase);
}
- (void)selectModel:(NSMenuItem *)m {
  if (!self.busy)
    [self bloodInstall:m.representedObject];
}
- (void)models {
  [self.modelMenu popUpMenuPositioningItem:nil atLocation:NSEvent.mouseLocation inView:nil];
}
- (void)quit {
  [NSApp terminate:nil];
}
- (void)bloodSound:(NSString *)s {
  if (!FLAG(sounds) || testing)
    return;
  sound =
      [[NSSound alloc] initWithContentsOfFile:join(RES, [s stringByAppendingPathExtension:@"wav"])
                                  byReference:YES];
  sound.volume = VAL(volume).floatValue;
  [sound play];
}
@end
