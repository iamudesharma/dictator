// One display per selection. The desktop snapshot is never put on the pasteboard.
typedef void (^SelectionDone)(NSRect, NSImage *);
@interface SelectionPanel : NSPanel
@property(nonatomic, copy) SelectionDone done;
@end
@implementation SelectionPanel
- (BOOL)canBecomeKeyWindow {
  return YES;
}
- (void)keyDown:(NSEvent *)event {
  if (event.keyCode == 53)
    self.done(NSZeroRect, nil);
  else
    [super keyDown:event];
}
- (void)cancelOperation:(id)sender {
  self.done(NSZeroRect, nil);
}
@end
@interface SelectionCanvas : NSView
@property(nonatomic, strong) NSImage *still;
@property(nonatomic) NSPoint start, current;
@property(nonatomic) BOOL dragging;
@end
@implementation SelectionCanvas
- (BOOL)isFlipped {
  return YES;
}
- (BOOL)acceptsFirstMouse:(NSEvent *)event {
  return YES;
}
- (void)resetCursorRects {
  [self addCursorRect:self.bounds cursor:NSCursor.crosshairCursor];
}
- (NSRect)area {
  NSPoint a = self.start, b = self.current;
  return NSIntersectionRect(
      self.bounds,
      NSIntegralRect(NSMakeRect(MIN(a.x, b.x), MIN(a.y, b.y), fabs(a.x - b.x), fabs(a.y - b.y))));
}
- (void)mouseDown:(NSEvent *)e {
  self.dragging = YES;
  self.start = [self convertPoint:e.locationInWindow fromView:nil];
  [self mouseDragged:e];
}
- (void)mouseMoved:(NSEvent *)e {
  self.current = [self convertPoint:e.locationInWindow fromView:nil];
  self.needsDisplay = YES;
}
- (void)mouseDragged:(NSEvent *)e {
  [self mouseMoved:e];
}
- (void)mouseUp:(NSEvent *)e {
  [self mouseMoved:e];
  ((SelectionPanel *)self.window).done(self.area, self.still);
}
- (void)drawRect:(NSRect)dirty {
  [[NSColor colorWithWhite:0 alpha:.005] setFill];
  NSRectFillUsingOperation(dirty, NSCompositingOperationCopy);
  [self.still drawInRect:self.bounds
                fromRect:NSZeroRect
               operation:NSCompositingOperationCopy
                fraction:1
          respectFlipped:YES
                   hints:nil];
  NSRect r = self.dragging ? self.area : NSZeroRect;
  NSBezierPath *mask = [NSBezierPath bezierPathWithRect:self.bounds];
  [mask appendBezierPathWithRect:r];
  mask.windingRule = NSWindingRuleEvenOdd;
  [[NSColor colorWithWhite:0 alpha:.35] setFill];
  [mask fill];
  [NSColor.whiteColor setFill];
  NSFrameRectWithWidth(r, 1);
  NSString *hint = FLAG(shotCoords) ? [NSString stringWithFormat:@"  %.0f, %.0f    %.0f × %.0f  ",
                                                                 self.current.x, self.current.y,
                                                                 NSWidth(r), NSHeight(r)]
                                    : @"  Drag to select · Esc to cancel  ";
  [hint drawAtPoint:NSMakePoint(MAX(0, MIN(self.current.x + 14, NSWidth(self.bounds) - 250)),
                                MIN(self.current.y + 14, NSHeight(self.bounds) - 24))
      withAttributes:@{
        NSForegroundColorAttributeName : NSColor.whiteColor,
        NSBackgroundColorAttributeName : NSColor.blackColor,
        NSFontAttributeName : [NSFont monospacedSystemFontOfSize:13 weight:NSFontWeightMedium]
      }];
}
@end
static NSImage *cropShot(NSImage *source, NSRect area) {
  if (!source || NSIsEmptyRect(area))
    return nil;
  CGImageRef full = [source CGImageForProposedRect:NULL context:nil hints:nil];
  if (!full || !source.size.width || !source.size.height)
    return nil;
  CGFloat sx = CGImageGetWidth(full) / source.size.width,
          sy = CGImageGetHeight(full) / source.size.height;
  CGImageRef part =
      CGImageCreateWithImageInRect(full, CGRectMake(area.origin.x * sx, area.origin.y * sy,
                                                    NSWidth(area) * sx, NSHeight(area) * sy));
  if (!part)
    return nil;
  NSImage *image = [[NSImage alloc] initWithCGImage:part size:area.size];
  CGImageRelease(part);
  return image;
}
static void readDisplay(NSScreen *screen, void (^done)(NSImage *)) {
  CGDirectDisplayID display = [screen.deviceDescription[@"NSScreenNumber"] unsignedIntValue];
  NSSize size = screen.frame.size;
  CGFloat scale = screen.backingScaleFactor;
  BOOL hide = FLAG(shotHideIcons);
  [SCShareableContent
      getShareableContentExcludingDesktopWindows:NO
                             onScreenWindowsOnly:YES
                               completionHandler:^(SCShareableContent *content, NSError *err) {
                                 for (SCDisplay *d in content.displays)
                                   if (display == d.displayID) {
                                     NSMutableArray *excluded = [NSMutableArray array];
                                     if (hide)
                                       for (SCWindow *w in content.windows)
                                         if (EQ(w.owningApplication.bundleIdentifier,
                                                @"com.apple.finder") &&
                                             w.windowLayer ==
                                                 CGWindowLevelForKey(kCGDesktopIconWindowLevelKey))
                                           [excluded addObject:w];
                                     SCContentFilter *filter =
                                         [[SCContentFilter alloc] initWithDisplay:d
                                                                 excludingWindows:excluded];
                                     SCStreamConfiguration *cfg = [SCStreamConfiguration new];
                                     cfg.width = size.width * scale;
                                     cfg.height = size.height * scale;
                                     cfg.showsCursor = NO;
                                     [SCScreenshotManager
                                         captureImageWithFilter:filter
                                                  configuration:cfg
                                              completionHandler:^(CGImageRef ref, NSError *error) {
                                                CGImageRef image = ref ? CGImageRetain(ref) : NULL;
                                                dispatch_async(UI, ^{
                                                  done(image
                                                           ? [[NSImage alloc] initWithCGImage:image
                                                                                         size:size]
                                                           : nil);
                                                  if (image)
                                                    CGImageRelease(image);
                                                });
                                              }];
                                     return;
                                   }
                                 dispatch_async(UI, ^{
                                   done(nil);
                                 });
                               }];
}
