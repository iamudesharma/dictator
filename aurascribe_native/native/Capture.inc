// AppKit owns the transient image data. Unsaved shots never get a public file URL.
static NSScreen *pointerScreen(void) {
  for (NSScreen *screen in NSScreen.screens)
    if (NSPointInRect(NSEvent.mouseLocation, screen.frame))
      return screen;
  return NSScreen.mainScreen;
}
static NSData *shotEncode(NSImage *image, NSString *format, BOOL scale) {
  CGImageRef src = [image CGImageForProposedRect:NULL context:nil hints:nil];
  if (!src)
    return nil;
  BOOL jpeg = [format hasPrefix:@"JPEG"];
  NSInteger w = scale ? round(image.size.width) : CGImageGetWidth(src);
  NSInteger h = scale ? round(image.size.height) : CGImageGetHeight(src);
  if (w < 1 || h < 1 || w * h > 100000000)
    return nil;
  if (!jpeg && !scale) {
    NSBitmapImageRep *original = [[NSBitmapImageRep alloc] initWithCGImage:src];
    original.size = image.size;
    return [original representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
  }
  NSBitmapImageRep *b = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
                                                                pixelsWide:w
                                                                pixelsHigh:h
                                                             bitsPerSample:8
                                                           samplesPerPixel:jpeg ? 3 : 4
                                                                  hasAlpha:!jpeg
                                                                  isPlanar:NO
                                                            colorSpaceName:NSDeviceRGBColorSpace
                                                               bytesPerRow:0
                                                              bitsPerPixel:0];
  if (!b)
    return nil;
  [NSGraphicsContext saveGraphicsState];
  NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithBitmapImageRep:b];
  NSRect r = NSMakeRect(0, 0, w, h);
  if (jpeg) {
    [NSColor.whiteColor setFill];
    NSRectFill(r);
  }
  [image drawInRect:r];
  [NSGraphicsContext restoreGraphicsState];
  return [b representationUsingType:jpeg ? NSBitmapImageFileTypeJPEG : NSBitmapImageFileTypePNG
                         properties:jpeg ? @{
                           NSImageCompressionFactor :
                               @([format.lastPathComponent componentsSeparatedByString:@" "]
                                     .lastObject.doubleValue /
                                 100)
                         }
                                         : @{}];
}
static BOOL shotCopy(NSPasteboard *board, NSData *data, NSString *path) {
  NSPasteboardItem *item = [NSPasteboardItem new];
  if (data.length &&
      ![item setData:data
             forType:((const unsigned char *)data.bytes)[0] == 255 ? @"public.jpeg"
                                                                   : NSPasteboardTypePNG])
    return NO;
  if (path && [FM fileExistsAtPath:path])
    [item setString:[NSURL fileURLWithPath:path].absoluteString forType:NSPasteboardTypeFileURL];
  if (!item.types.count)
    return NO;
  [board clearContents];
  return [board writeObjects:@[ item ]];
}
static NSArray *shotFiles(BOOL clear) {
  NSString *dir = file(@"shot-history");
  NSMutableArray *list = [NSMutableArray array], *kept = [NSMutableArray array];
  for (NSString *name in [FM contentsOfDirectoryAtPath:dir error:nil]) {
    NSString *p = join(dir, name);
    if (![@[ @"jpg", @"png" ] containsObject:name.pathExtension] ||
        ![[NSUUID alloc] initWithUUIDString:name.stringByDeletingPathExtension] ||
        !inside(p, @"shot-history"))
      continue;
    NSDictionary *attrs = [FM attributesOfItemAtPath:p error:nil];
    if (EQ(attrs.fileType, NSFileTypeRegular) && attrs.fileModificationDate)
      [list addObject:@{
        @"path" : p,
        @"date" : attrs.fileModificationDate,
        @"bytes" : @(attrs.fileSize)
      }];
  }
  [list sortUsingDescriptors:@[ [NSSortDescriptor sortDescriptorWithKey:@"date" ascending:NO] ]];
  uint64_t total = 0;
  for (NSDictionary *entry in list) {
    total += [entry[@"bytes"] unsignedLongLongValue];
    if (clear || !aura_keep_shot(BYTES(VAL(shotDays)),
                                 MAX(0, -[entry[@"date"] timeIntervalSinceNow]), kept.count, total))
      [FM removeItemAtPath:entry[@"path"] error:nil];
    else
      [kept addObject:entry[@"path"]];
  }
  return kept;
}
static void editMovie(NSString *path) {
  NSURL *qt = [WS URLForApplicationWithBundleIdentifier:@"com.apple.QuickTimePlayerX"];
  if (qt)
    [WS openURLs:@[ [NSURL fileURLWithPath:path] ]
        withApplicationAtURL:qt
               configuration:[NSWorkspaceOpenConfiguration configuration]
           completionHandler:nil];
  else
    [WS openURL:[NSURL fileURLWithPath:path]];
}
@interface PinPanel : NSPanel
@property(nonatomic, weak) Host *owner;
@end
@implementation PinPanel
- (void)close {
  [super close];
  Host *h = self.owner;
  if (h)
    [h->pins removeObject:self];
}
@end
@interface ShotCard : NSPanel {
@public
  __weak Host *owner;
  NSData *bytes;
  NSString *path;
  NSArray *history;
  NSInteger index;
  NSImageView *preview;
  BOOL movie, edited;
  NSSharingServicePicker *sharing;
}
- (void)showIndex:(NSInteger)i;
- (void)act:(NSString *)key sender:(NSButton *)sender;
@end
@implementation ShotCard
- (BOOL)canBecomeKeyWindow {
  return YES;
}
- (void)close {
  [super close];
  Host *h = owner;
  if (h)
    [h->cards removeObject:self];
}
- (void)showIndex:(NSInteger)i {
  if (i < 0 || i >= history.count)
    return;
  path = history[i];
  index = i;
  bytes = [NSData dataWithContentsOfFile:path];
  preview.image = [[NSImage alloc] initWithData:bytes];
  self.title = [NSString stringWithFormat:@"Screenshot %ld of %lu    ·    ←  →    Return to edit",
                                          i + 1, history.count];
}
- (void)keyDown:(NSEvent *)e {
  if (e.keyCode == 53) {
    [self close];
    return;
  }
  if (history && (e.keyCode == 123 || e.keyCode == 126)) {
    [self showIndex:index - 1];
    return;
  }
  if (history && (e.keyCode == 124 || e.keyCode == 125)) {
    [self showIndex:index + 1];
    return;
  }
  if (e.keyCode == 36) {
    [self act:@"edit" sender:nil];
    return;
  }
  [super keyDown:e];
}
- (void)bloodClick:(NSButton *)b {
  [self act:b.identifier sender:b];
}
- (void)act:(NSString *)key sender:(NSButton *)sender {
  if (!movie && !bytes.length && !EQ(key, @"close")) {
    [self close];
    return;
  }
  if (EQ(key, @"close")) {
    [self close];
    return;
  }
  if (EQ(key, @"copy")) {
    if (!shotCopy(NSPasteboard.generalPasteboard, bytes, history ? nil : path))
      [owner bloodNotice:@"Copy failed."];
  } else if (EQ(key, @"pin") && !movie) {
    PinPanel *panel =
        [[PinPanel alloc] initWithContentRect:NSMakeRect(0, 0, 460, 300)
                                    styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                                              NSWindowStyleMaskResizable
                                      backing:NSBackingStoreBuffered
                                        defer:NO];
    panel.releasedWhenClosed = NO;
    panel.title = @"Pinned capture";
    panel.level = NSFloatingWindowLevel;
    panel.hidesOnDeactivate = NO;
    NSImageView *v = [NSImageView imageViewWithImage:preview.image];
    v.imageScaling = NSImageScaleProportionallyUpOrDown;
    panel.contentView = v;
    [panel center];
    [panel orderFrontRegardless];
    // Retain the panel until closing, even if the source card is dismissed.
    Host *h = owner;
    panel.owner = h;
    if (!h->pins)
      h->pins = [NSMutableArray array];
    [h->pins addObject:panel];
  } else if (EQ(key, @"edit")) {
    if (movie) {
      editMovie(path);
      return;
    }
    Ink *ink = [Ink new];
    ink->lines = [NSMutableArray array];
    ink->image = preview.image;
    NSSize size = preview.image.size;
    if (size.width < 1 || size.height < 1)
      return;
    double scale = MIN(1, MIN(680 / size.width, 380 / size.height));
    if (!aura_mark(H(ink), size.width * scale, size.height * scale))
      return;
    NSData *result = [ink flatten];
    if (!result) {
      [owner bloodNotice:@"Could not render markup."];
      return;
    }
    ShotCard *edit =
        [[ShotCard alloc] initWithContentRect:NSMakeRect(0, 0, 398, 274)
                                    styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                      backing:NSBackingStoreBuffered
                                        defer:NO];
    [edit configure:owner data:result path:nil history:nil video:NO];
    edit->edited = YES;
    edit.title = @"Edited copy · Save or copy before closing";
    [edit center];
    [edit makeKeyAndOrderFront:nil];
  } else if (EQ(key, @"save")) {
    NSSavePanel *save = NSSavePanel.savePanel;
    NSString *ext = movie                                                            ? @"mp4"
                    : bytes.length && ((const unsigned char *)bytes.bytes)[0] == 255 ? @"jpg"
                                                                                     : @"png";
    save.nameFieldStringValue = [@"Capture." stringByAppendingString:ext];
    if ([save runModal] != NSModalResponseOK)
      return;
    BOOL ok = movie ? [FM copyItemAtURL:[NSURL fileURLWithPath:path] toURL:save.URL error:nil]
                    : [bytes writeToURL:save.URL atomically:YES];
    if (!ok)
      [owner bloodNotice:@"Could not save. Choose a new filename."];
  } else if (EQ(key, @"share")) {
    id obj = movie ? [NSURL fileURLWithPath:path] : preview.image;
    if (!obj)
      return;
    sharing = [[NSSharingServicePicker alloc] initWithItems:@[ obj ]];
    [sharing showRelativeToRect:sender.bounds ofView:sender preferredEdge:NSMaxYEdge];
  } else if (EQ(key, @"delete") && path) {
    if (aura_dialog(
            H(history ? @"Remove private copy?" : @"Move exported file to Trash?"),
            H(history ? @"Saved exports stay in place." : @"Private history stays in place."), 0,
            BYTES(@"Cancel|Remove")) != 1001)
      return;
    BOOL ok = history
                  ? [FM removeItemAtPath:path error:nil]
                  : [FM trashItemAtURL:[NSURL fileURLWithPath:path] resultingItemURL:nil error:nil];
    if (ok)
      [self close];
    else
      [owner bloodNotice:@"File unavailable."];
  }
}
- (void)configure:(Host *)h
             data:(NSData *)data
             path:(NSString *)p
          history:(NSArray *)rows
            video:(BOOL)video {
  owner = h;
  bytes = data;
  path = p;
  history = rows;
  movie = video;
  self.releasedWhenClosed = NO;
  self.level = NSFloatingWindowLevel;
  self.hidesOnDeactivate = NO;
  self.title = movie ? @"Screen recording" : @"Screenshot";
  preview = [[NSImageView alloc]
      initWithFrame:NSMakeRect(9, 80, 380, NSHeight(self.contentView.bounds) - 88)];
  preview.image = movie ? [WS iconForFile:path] : [[NSImage alloc] initWithData:data];
  [self.contentView addSubview:preview];
  if (history)
    [self showIndex:0];
  aura_card(H(self.contentView), H(self), movie, history != nil, path != nil);
  if (!h->cards)
    h->cards = [NSMutableArray array];
  [h->cards addObject:self];
}
@end

#import "Selection.inc"
@interface Host (Capture)
- (void)presentShot:(NSData *)data
               path:(NSString *)path
            history:(NSArray *)rows
              video:(BOOL)video
               plan:(unsigned)plan;
- (void)stopMovie;
@end

@interface MovieSession : NSObject <SCStreamDelegate, SCRecordingOutputDelegate>
@property(nonatomic, weak) Host *host;
@property(nonatomic, strong) SCStream *stream;
@property(nonatomic, strong) SCRecordingOutput *output;
@property(nonatomic, copy) NSString *path;
@property(nonatomic) BOOL started, stopping, requested, draw;
@property(nonatomic, strong) NSScreen *screen;
@property(nonatomic, strong) NSPanel *overlay, *toolbar;
@property(nonatomic, strong) Ink *ink;
@end
@implementation MovieSession
- (void)bloodClick:(NSButton *)sender {
  NSString *k = sender.identifier;
  if (EQ(k, @"stop")) {
    [self.host stopMovie];
    return;
  }
  if (EQ(k, @"undo")) {
    [self.ink undoLine];
    return;
  }
  if (EQ(k, @"clear")) {
    [self.ink->lines removeAllObjects];
    self.ink.needsDisplay = YES;
    return;
  }
  self.overlay.ignoresMouseEvents = EQ(k, @"pointer");
  self.ink->tool = sender.tag;
  self.toolbar.title = self.overlay.ignoresMouseEvents ? @"Pointer" : sender.title;
}
- (void)drawOverlay {
  NSRect r = self.screen.visibleFrame;
  self.overlay = [[NSPanel alloc]
      initWithContentRect:r
                styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
                  backing:NSBackingStoreBuffered
                    defer:NO];
  self.overlay.opaque = NO;
  self.overlay.backgroundColor = NSColor.clearColor;
  self.overlay.hasShadow = NO;
  self.overlay.level = NSFloatingWindowLevel;
  self.overlay.hidesOnDeactivate = NO;
  self.ink = [Ink new];
  self.ink->overlay = YES;
  self.ink->lines = [NSMutableArray array];
  self.overlay.contentView = self.ink;
  self.overlay.releasedWhenClosed = NO;
  self.toolbar = [[NSPanel alloc]
      initWithContentRect:NSMakeRect(NSMidX(r) - 255, NSMinY(r) + 24, 510, 44)
                styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskNonactivatingPanel
                  backing:NSBackingStoreBuffered
                    defer:NO];
  self.toolbar.title = @"Pen";
  self.toolbar.level = NSFloatingWindowLevel + 1;
  self.toolbar.hidesOnDeactivate = NO;
  self.toolbar.releasedWhenClosed = NO;
  aura_ink_toolbar(H(self.toolbar.contentView), H(self));
  [self.overlay orderFrontRegardless];
  [self.toolbar orderFrontRegardless];
}
- (void)finish:(NSString *)error {
  dispatch_async(UI, ^{
    Host *h = self.host;
    if (!h || h->movie != self)
      return;
    [self.overlay close];
    [self.toolbar close];
    h->movie = nil;
    self.output = nil;
    self.stream = nil;
    [h bloodStatus:@"Ready"];
    if (h->page == 12)
      [h redraw];
    if (error || ![FM attributesOfItemAtPath:self.path error:nil].fileSize) {
      [h bloodNotice:error ?: @"No video frames were saved."];
      return;
    }
    [h presentShot:nil
              path:self.path
           history:nil
             video:YES
              plan:(FLAG(movieCard) ? 4 : 0) + (FLAG(movieCopy) ? 2 : 0)];
    if (FLAG(movieOpen))
      editMovie(self.path);
  });
}
- (void)recordingOutputDidStartRecording:(SCRecordingOutput *)output {
  dispatch_async(UI, ^{
    Host *h = self.host;
    if (!h || h->movie != self)
      return;
    self.started = YES;
    [h bloodStatus:@"Recording screen · use the menu to stop"];
    if (self.requested)
      [h stopMovie];
    else if (self.draw)
      [self drawOverlay];
  });
}
- (void)recordingOutputDidFinishRecording:(SCRecordingOutput *)output {
  [self finish:nil];
}
- (void)recordingOutput:(SCRecordingOutput *)output didFailWithError:(NSError *)error {
  [self.stream stopCaptureWithCompletionHandler:nil];
  [self finish:error.localizedDescription];
}
- (void)stream:(SCStream *)stream didStopWithError:(NSError *)error {
  [self finish:error.localizedDescription];
}
@end

@implementation Host (Capture)
- (void)stopMovie {
  MovieSession *m = movie;
  if (!m || m.stopping)
    return;
  m.requested = YES;
  if (!m.stream) {
    [m finish:@"Recording cancelled."];
    return;
  }
  if (!m.started) {
    m.stopping = YES;
    [m.stream stopCaptureWithCompletionHandler:^(NSError *e) {
      [m finish:@"Recording cancelled."];
    }];
    return;
  }
  m.stopping = YES;
  [m.overlay orderOut:nil];
  [m.toolbar orderOut:nil];
  [self bloodStatus:@"Finishing movie…"];
  [m.stream stopCaptureWithCompletionHandler:^(NSError *err) {
    if (err)
      [m finish:err.localizedDescription];
  }];
}
- (void)startMovie {
  NSScreen *screen = pointerScreen();
  CGDirectDisplayID display = [screen.deviceDescription[@"NSScreenNumber"] unsignedIntValue];
  NSString *summary = [NSString
      stringWithFormat:@"%@ · Microphone %@ · Computer audio %@", screen.localizedName,
                       FLAG(movieMic) ? @"on" : @"off", FLAG(movieAudio) ? @"on" : @"off"];
  if (aura_dialog(H(@"Record this display?"), H(summary), 0, BYTES(@"Cancel|Record")) != 1001 ||
      self.busy)
    return;
  MovieSession *m = [MovieSession new];
  movie = m;
  m.host = self;
  m.screen = screen;
  m.draw = FLAG(movieDraw);
  m.path = join(file(@"captures"), [NSUUID.UUID.UUIDString stringByAppendingString:@".mp4"]);
  [self bloodStatus:@"Starting screen recording…"];
  if (page == 12)
    [self redraw];
  SCStreamConfiguration *cfg = [SCStreamConfiguration new];
  cfg.minimumFrameInterval = CMTimeMake(1, VAL(movieRate).intValue == 60 ? 60 : 30);
  cfg.capturesAudio = FLAG(movieAudio);
  cfg.captureMicrophone = FLAG(movieMic);
  if (cfg.captureMicrophone && VAL(inputUID).length)
    cfg.microphoneCaptureDeviceID = VAL(inputUID);
  double factor = FLAG(movieScale) ? 1 : screen.backingScaleFactor;
  NSInteger cap = VAL(movieSize).integerValue;
  if (cap > 0)
    factor = MIN(factor, cap / NSHeight(screen.frame));
  cfg.width = (NSInteger)(NSWidth(screen.frame) * factor) & ~1;
  cfg.height = (NSInteger)(NSHeight(screen.frame) * factor) & ~1;
  SCRecordingOutputConfiguration *out = [SCRecordingOutputConfiguration new];
  out.outputURL = [NSURL fileURLWithPath:m.path];
  out.outputFileType = AVFileTypeMPEG4;
  out.videoCodecType = EQ(VAL(movieCodec), @"HEVC") ? AVVideoCodecTypeHEVC : AVVideoCodecTypeH264;
  [SCShareableContent
      getShareableContentExcludingDesktopWindows:NO
                             onScreenWindowsOnly:YES
                               completionHandler:^(SCShareableContent *content, NSError *err) {
                                 dispatch_async(UI, ^{
                                   if (movie != m || m.requested)
                                     return;
                                   for (SCDisplay *d in content.displays)
                                     if (display == d.displayID) {
                                       SCContentFilter *filter =
                                           [[SCContentFilter alloc] initWithDisplay:d
                                                                   excludingWindows:@[]];
                                       m.stream = [[SCStream alloc] initWithFilter:filter
                                                                     configuration:cfg
                                                                          delegate:m];
                                       m.output =
                                           [[SCRecordingOutput alloc] initWithConfiguration:out
                                                                                   delegate:m];
                                       NSError *error = nil;
                                       if (![m.stream addRecordingOutput:m.output error:&error]) {
                                         [m finish:error.localizedDescription
                                                       ?: @"Cannot prepare movie."];
                                         return;
                                       }
                                       [m.stream startCaptureWithCompletionHandler:^(NSError *e) {
                                         if (e)
                                           [m finish:e.localizedDescription];
                                       }];
                                       return;
                                     }
                                   [m finish:err.localizedDescription ?: @"Display disconnected."];
                                 });
                               }];
}
- (void)expireShots {
  shotFiles(NO);
}
- (void)clearShots {
  if (aura_dialog(H(@"Clear private screenshot history?"), H(@"Saved exports stay in place."), 0,
                  BYTES(@"Cancel|Clear")) == 1001) {
    for (ShotCard *c in cards.copy)
      if (c->history)
        [c close];
    shotFiles(YES);
  }
}
- (void)shotBrowse {
  NSArray *rows = shotFiles(NO);
  if (!rows.count) {
    [self bloodNotice:@"No private screenshots. Enable history in Capture & annotate."];
    return;
  }
  [self presentShot:nil path:rows[0] history:rows video:NO plan:4];
}
- (void)presentShot:(NSData *)data
               path:(NSString *)p
            history:(NSArray *)rows
              video:(BOOL)video
               plan:(unsigned)plan {
  if ((plan & 2) && !shotCopy(NSPasteboard.generalPasteboard, data, p))
    [self bloodNotice:@"Could not copy capture."];
  if (!(plan & 28))
    return;
  ShotCard *c =
      [[ShotCard alloc] initWithContentRect:NSMakeRect(0, 0, 398, rows ? 450 : 212)
                                  styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                    backing:NSBackingStoreBuffered
                                      defer:NO];
  [c configure:self data:data path:p history:rows video:video];
  if (rows) {
    [c center];
    [NSApp activateIgnoringOtherApps:YES];
    [c makeKeyAndOrderFront:nil];
    return;
  }
  if (plan & 4) {
    NSRect r = pointerScreen().visibleFrame;
    CGFloat x =
        [VAL(shotCorner) hasSuffix:@"right"] ? NSMaxX(r) - NSWidth(c.frame) - 12 : NSMinX(r) + 12;
    CGFloat step = NSHeight(c.frame) + 8;
    NSInteger slot = 0;
    for (ShotCard *old in [cards.copy reverseObjectEnumerator])
      if (old != c && !old->history && !old->edited && old.visible &&
          ++slot >= MAX(1, floor((NSHeight(r) - 16) / step)))
        [old close];
    CGFloat y =
        [VAL(shotCorner) hasPrefix:@"Top"] ? NSMaxY(r) - NSHeight(c.frame) - 10 : NSMinY(r) + 10;
    slot = 0;
    for (ShotCard *old in [cards.copy reverseObjectEnumerator])
      if (!old->history && !old->edited)
        [old setFrameOrigin:NSMakePoint(x, y + slot++ * step *
                                                   ([VAL(shotCorner) hasPrefix:@"Top"] ? -1 : 1))];
    [c orderFrontRegardless];
  }
  if (FLAG(shotDismiss) && (plan & 4) && p) {
    __weak ShotCard *weak = c;
    later(10, ^{
      if (weak && !weak.keyWindow && !NSMouseInRect(NSEvent.mouseLocation, weak.frame, NO))
        [weak close];
    });
  }
  if (plan & 8)
    [c act:@"edit" sender:nil];
  if (plan & 16)
    [c act:@"pin" sender:nil];
  if (!(plan & 4))
    [c close];
}
- (void)recoverText {
  if (pendingOCR.length && NOW < pendingUntil)
    [self bloodCopy:pendingOCR];
  pendingOCR = nil;
}
- (void)grab:(NSString *)mode {
  BOOL text = EQ(mode, @"text");
  NSString *p = temp(@"png");
  NSInteger change = NSPasteboard.generalPasteboard.changeCount;
  NSUInteger gen = epoch;
  void (^complete)(NSData *, NSString *, BOOL, BOOL) =
      ^(NSData *source, NSString *recognized, BOOL ok, BOOL encoded) {
        dispatch_async(UI, ^{
          if (epoch != gen)
            return;
          [self bloodFinish:nil];
          if (!ok)
            return;
          if (text) {
            switch (aura_ocr_action(recognized.length > 0,
                                    NSPasteboard.generalPasteboard.changeCount == change)) {
            case 1:
              [self bloodCopy:recognized];
              [self bloodNotice:@"Text copied."];
              break;
            case 2: {
              pendingOCR = recognized;
              pendingUntil = NOW + 30;
              later(30, ^{
                if (NOW >= pendingUntil)
                  pendingOCR = nil;
              });
              [self bloodNotice:@"Clipboard changed. Use Copy Text again within 30 seconds."];
              break;
            }
            default:
              [self bloodNotice:@"No text found. Clipboard unchanged."];
            }
            return;
          }
          unsigned plan = aura_shot_plan(EQ(mode, @"only"), FLAG(shotSave), FLAG(shotCopy),
                                         FLAG(shotCard), FLAG(shotHistory), BYTES(VAL(shotOpen)));
          NSString *format = VAL(shotFormat);
          NSData *data =
              encoded || (EQ(format, @"PNG") && !FLAG(shotScale))
                  ? source
                  : shotEncode([[NSImage alloc] initWithData:source], format, FLAG(shotScale));
          if (!data.length) {
            [self bloodNotice:@"Could not encode image."];
            return;
          }
          NSString *name = [NSUUID.UUID.UUIDString
              stringByAppendingPathExtension:EQ(format, @"PNG") ? @"png" : @"jpg"];
          NSString *dest = (plan & 1) ? join(file(@"captures"), name) : nil;
          if (dest && ![data writeToFile:dest atomically:YES]) {
            dest = nil;
            plan |= 4;
            [self bloodNotice:@"Save failed. Use Save as…"];
          }
          if (plan & 32) {
            if (![data writeToFile:join(file(@"shot-history"), name) atomically:YES])
              [self bloodNotice:@"Private history unavailable."];
            [self expireShots];
          }
          [self presentShot:data path:dest history:nil video:NO plan:plan];
        });
      };
  if (EQ(mode, @"window")) {
    NSTask *task = [NSTask new];
    task.executableURL = [NSURL fileURLWithPath:@"/usr/sbin/screencapture"];
    NSMutableArray *args = [@[ @"-x", @"-t", @"png", @"-i", @"-w" ] mutableCopy];
    if (!FLAG(shotShadow))
      [args addObject:@"-o"];
    if (VAL(shotDelay).intValue > 0)
      [args addObjectsFromArray:@[ @"-T", @(VAL(shotDelay).intValue).stringValue ]];
    [args addObject:p];
    task.arguments = args;
    task.terminationHandler = ^(NSTask *done) {
      NSData *data = !done.terminationStatus ? [NSData dataWithContentsOfFile:p] : nil;
      clean(p);
      complete(data, nil, data.length > 0, NO);
    };
    if (![task launchAndReturnError:nil])
      [self bloodFinish:@"Could not start capture."];
    return;
  }
  NSScreen *screen = pointerScreen();
  NSInteger delay = text ? 0 : VAL(shotDelay).integerValue;
  void (^useImage)(NSImage *) = ^(NSImage *image) {
    if (!image) {
      [self bloodFinish:@"Display unavailable. Check Screen Recording access."];
      return;
    }
    if (text) {
      CGImageRef ref = [image CGImageForProposedRect:NULL context:nil hints:nil];
      if (!ref) {
        [self bloodFinish:@"Image unavailable."];
        return;
      }
      CGImageRetain(ref);
      dispatch_async(BG, ^{
        VNImageRequestHandler *handler =
            [[VNImageRequestHandler alloc] initWithCGImage:ref options:@{}];
        complete(nil, trim(recognizeHandler(handler)), YES, NO);
        CGImageRelease(ref);
      });
    } else {
      NSData *encoded = shotEncode(image, VAL(shotFormat), FLAG(shotScale));
      complete(encoded, nil, YES, YES);
    }
  };
  BOOL full = EQ(mode, @"display");
  void (^selected)(NSRect, NSImage *) = ^(NSRect area, NSImage *still) {
    selectionPanel.done = nil;
    [selectionPanel close];
    selectionPanel = nil;
    if (NSIsEmptyRect(area)) {
      complete(nil, nil, NO, NO);
      return;
    }
    if (still && !delay) {
      useImage(cropShot(still, area));
      return;
    }
    if (delay)
      [self bloodStatus:[NSString stringWithFormat:@"Capture in %ld seconds · Esc cancels", delay]];
    __block BOOL cancelled = NO;
    __block id escape = nil;
    if (delay)
      [NSApp activateIgnoringOtherApps:YES];
    if (delay)
      escape = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown
                                                     handler:^NSEvent *(NSEvent *e) {
                                                       if (e.keyCode != 53)
                                                         return e;
                                                       cancelled = YES;
                                                       [NSEvent removeMonitor:escape];
                                                       escape = nil;
                                                       complete(nil, nil, NO, NO);
                                                       return nil;
                                                     }];
    later(delay + .12, ^{
      if (escape) {
        [NSEvent removeMonitor:escape];
        escape = nil;
      }
      if (cancelled || epoch != gen)
        return;
      readDisplay(screen, ^(NSImage *image) {
        useImage(full ? image : cropShot(image, area));
      });
    });
  };
  if (full) {
    selected((NSRect){.size = screen.frame.size}, nil);
    return;
  }
  void (^selectArea)(NSImage *) = ^(NSImage *image) {
    if (epoch != gen)
      return;
    selectionPanel = [[SelectionPanel alloc] initWithContentRect:screen.frame
                                                       styleMask:NSWindowStyleMaskBorderless
                                                         backing:NSBackingStoreBuffered
                                                           defer:NO];
    selectionPanel.releasedWhenClosed = NO;
    selectionPanel.backgroundColor = NSColor.clearColor;
    selectionPanel.opaque = NO;
    selectionPanel.hidesOnDeactivate = NO;
    selectionPanel.acceptsMouseMovedEvents = YES;
    selectionPanel.level = NSStatusWindowLevel + 1;
    selectionPanel.collectionBehavior =
        NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary;
    SelectionCanvas *canvas = [SelectionCanvas new];
    canvas.still = image;
    selectionPanel.contentView = canvas;
    selectionPanel.done = selected;
    [NSApp activateIgnoringOtherApps:YES];
    [selectionPanel makeKeyAndOrderFront:nil];
  };
  if (FLAG(shotFreeze) && !delay)
    readDisplay(screen, ^(NSImage *image) {
      if (!image) {
        [self bloodFinish:@"Could not freeze screen."];
        return;
      }
      selectArea(image);
    });
  else
    selectArea(nil);
}
- (void)shotArea {
  [self grab:@"area"];
}
- (void)shotOnly {
  [self grab:@"only"];
}
- (void)shotOCR {
  [self grab:@"text"];
}
- (void)shotDisplay {
  [self grab:@"display"];
}
- (void)shotWindow {
  [self grab:@"window"];
}
@end
