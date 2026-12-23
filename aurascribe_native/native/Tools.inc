static BOOL inside(NSString *path, NSString *directory) {
  return path.length && EQ(path.stringByDeletingLastPathComponent, file(directory)) &&
         EQ(path, path.stringByResolvingSymlinksInPath);
}
#import "Update.inc"
@interface Ink : NSView {
@public
  NSImage *image;
  NSMutableArray *lines;
  NSUInteger tool;
  __weak NSPopUpButton *toolPicker;
  BOOL overlay;
}
@end
@implementation Ink
- (void)undoLine {
  if (lines.count)
    [lines removeLastObject];
  self.needsDisplay = YES;
}
- (void)selectTool:(NSPopUpButton *)sender {
  toolPicker = sender;
  tool = sender.indexOfSelectedItem;
  [self.window makeFirstResponder:self];
}
- (BOOL)acceptsFirstResponder {
  return YES;
}
- (void)keyDown:(NSEvent *)e {
  NSString *k = e.charactersIgnoringModifiers.lowercaseString;
  if (!toolPicker && !overlay)
    for (NSView *view in self.superview.subviews)
      if ([view isKindOfClass:NSPopUpButton.class])
        toolPicker = (NSPopUpButton *)view;
  NSUInteger n = k.length == 1 ? [@"pabtrc" rangeOfString:k].location : NSNotFound;
  if (overlay && n > 2)
    return;
  if (n == NSNotFound) {
    [super keyDown:e];
    return;
  }
  tool = n;
  [toolPicker selectItemAtIndex:n];
}
- (NSPoint)point:(NSArray *)v {
  return NSMakePoint([v[0] doubleValue] * NSWidth(self.bounds),
                     [v[1] doubleValue] * NSHeight(self.bounds));
}
- (NSRect)box:(NSArray *)points {
  NSPoint a = [self point:points.firstObject], b = [self point:points.lastObject];
  return NSMakeRect(MIN(a.x, b.x), MIN(a.y, b.y), fabs(a.x - b.x), fabs(a.y - b.y));
}
- (NSRect)crop {
  for (id line in lines.reverseObjectEnumerator)
    if ([line isKindOfClass:NSDictionary.class] && [line[@"tool"] integerValue] == 5) {
      NSRect r = NSIntegralRect([self box:line[@"points"]]);
      if (!NSIsEmptyRect(r))
        return NSIntersectionRect(self.bounds, r);
    }
  return self.bounds;
}
- (void)mouseDown:(NSEvent *)e {
  [self.window makeFirstResponder:self];
  if (!toolPicker && !overlay)
    for (NSView *view in self.superview.subviews)
      if ([view isKindOfClass:NSPopUpButton.class])
        toolPicker = (NSPopUpButton *)view;
  NSMutableDictionary *line =
      [@{@"tool" : @(tool), @"points" : [NSMutableArray array]} mutableCopy];
  if (tool == 3) {
    NSTextField *field = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 320, 26)];
    if (aura_dialog(H(@"Add text"), H(@""), H(field), BYTES(@"Add|Cancel")) != 1000 ||
        !field.stringValue.length)
      return;
    line[@"text"] = field.stringValue;
  }
  [lines addObject:line];
  [self mouseDragged:e];
}
- (void)mouseDragged:(NSEvent *)e {
  if (![lines.lastObject isKindOfClass:NSMutableDictionary.class])
    return;
  NSPoint p = [self convertPoint:e.locationInWindow fromView:nil];
  NSMutableArray *pts = lines.lastObject[@"points"];
  if (![pts isKindOfClass:NSMutableArray.class])
    return;
  [pts addObject:@[
    @(MIN(1, MAX(0, p.x / NSWidth(self.bounds)))), @(MIN(1, MAX(0, p.y / NSHeight(self.bounds))))
  ]];
  self.needsDisplay = YES;
}
- (void)drawRect:(NSRect)dirty {
  if (overlay) {
    [NSGraphicsContext saveGraphicsState];
    [[NSColor colorWithWhite:0 alpha:.005] setFill];
    NSRectFillUsingOperation(dirty, NSCompositingOperationCopy);
    [NSGraphicsContext restoreGraphicsState];
  } else
    [image drawInRect:self.bounds];
  CGFloat width = MAX(2, NSWidth(self.bounds) / 240);
  for (id line in lines) {
    BOOL old = [line isKindOfClass:NSArray.class];
    NSArray *pts = old ? line : line[@"points"];
    NSUInteger kind = old ? 0 : [line[@"tool"] unsignedIntegerValue];
    if (!pts.count || kind == 5)
      continue;
    NSPoint a = [self point:pts.firstObject], b = [self point:pts.lastObject];
    NSBezierPath *path = [NSBezierPath bezierPath];
    path.lineWidth = width;
    [NSColor.systemRedColor setStroke];
    if (kind == 4) {
      [NSColor.blackColor setFill];
      NSRectFill(NSIntegralRect([self box:pts]));
    } else if (kind == 3) {
      [line[@"text"] drawAtPoint:a
                  withAttributes:@{
                    NSFontAttributeName : [NSFont boldSystemFontOfSize:NSWidth(self.bounds) / 32],
                    NSForegroundColorAttributeName : NSColor.systemRedColor
                  }];
    } else if (kind == 2)
      [path appendBezierPathWithRect:[self box:pts]];
    else if (kind == 1) {
      [path moveToPoint:a];
      [path lineToPoint:b];
      double angle = atan2(a.y - b.y, a.x - b.x);
      for (int d = -1; d <= 1; d += 2) {
        [path moveToPoint:b];
        [path lineToPoint:NSMakePoint(b.x + 6 * width * cos(angle + d * .5),
                                      b.y + 6 * width * sin(angle + d * .5))];
      }
    } else {
      [path moveToPoint:a];
      for (NSArray *v in pts)
        [path lineToPoint:[self point:v]];
    }
    [path stroke];
  }
  if (NSGraphicsContext.currentContext.isDrawingToScreen && !NSEqualRects(self.crop, self.bounds)) {
    [NSColor.systemBlueColor setFill];
    NSFrameRectWithWidth(self.crop, 2);
  }
}
- (NSData *)flatten {
  NSInteger w = 0, h = 0;
  for (NSImageRep *r in image.representations)
    if (r.pixelsWide > w) {
      w = r.pixelsWide;
      h = r.pixelsHigh;
    }
  if (!w || !h || w * h > 100000000)
    return nil;
  self.frame = NSMakeRect(0, 0, w, h);
  NSRect crop = self.crop;
  NSBitmapImageRep *b = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
                                                                pixelsWide:NSWidth(crop)
                                                                pixelsHigh:NSHeight(crop)
                                                             bitsPerSample:8
                                                           samplesPerPixel:4
                                                                  hasAlpha:YES
                                                                  isPlanar:NO
                                                            colorSpaceName:NSDeviceRGBColorSpace
                                                               bytesPerRow:0
                                                              bitsPerPixel:0];
  if (!b)
    return nil;
  [NSGraphicsContext saveGraphicsState];
  NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithBitmapImageRep:b];
  NSAffineTransform *shift = [NSAffineTransform transform];
  [shift translateXBy:-NSMinX(crop) yBy:-NSMinY(crop)];
  [shift concat];
  [self drawRect:self.bounds];
  [NSGraphicsContext restoreGraphicsState];
  return [b representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
}
@end
static NSString *recognizeHandler(VNImageRequestHandler *h) {
  VNRecognizeTextRequest *r = [VNRecognizeTextRequest new];
  r.automaticallyDetectsLanguage = YES;
  if (![h performRequests:@[ r ] error:nil])
    return nil;
  NSMutableArray *lines = [NSMutableArray array];
  for (VNRecognizedTextObservation *o in r.results) {
    NSString *t = [o topCandidates:1].firstObject.string;
    if (t)
      [lines addObject:t];
  }
  return [lines componentsJoinedByString:@"\n"];
}
static NSString *recognizeImage(NSString *p) {
  return recognizeHandler(
      [[VNImageRequestHandler alloc] initWithURL:[NSURL fileURLWithPath:p] options:@{}]);
}
@implementation Host (Tools)
- (void)outputScript {
  NSDictionary *approved = [D dictionaryForKey:@"outputScript"];
  NSString *info = [NSString
      stringWithFormat:@"Add * | script or an app-specific script step in Output. The executable "
                       @"reads UTF-8 from stdin and returns text on stdout. It runs with your "
                       @"account permissions and can send your dictation elsewhere. Choose only a "
                       @"program you trust.\n\nCurrent program · %@",
                       approved[@"path"] ?: @"None"];
  long choice = ask(@"External output script", info, @"Cancel|Choose executable…|Disable");
  if (choice == 1002) {
    [D removeObjectForKey:@"outputScript"];
    return;
  }
  if (choice != 1001)
    return;
  NSString *path =
      pick(@"Choose a trusted executable", NSHomeDirectory(), NO).stringByResolvingSymlinksInPath;
  if (!path)
    return;
  if (![FM isExecutableFileAtPath:path] ||
      !EQ([FM attributesOfItemAtPath:path error:nil].fileType, NSFileTypeRegular)) {
    [self bloodNotice:@"Choose an executable file."];
    return;
  }
  NSString *digest = sha(path);
  if (digest.length &&
      ask(@"Allow this program to process dictation?", path, @"Cancel|Allow") == 1001)
    [D setObject:@{@"path" : path, @"sha" : digest} forKey:@"outputScript"];
}
- (void)bloodTransform:(uint32_t)kind text:(NSString *)text argument:(NSString *)arg {
  Engine *job = [Engine new];
  engine = job;
  dispatch_async(BG, ^{
    NSString *v = O(aura_apply(H(job), H(text), BYTES(arg)));
    dispatch_async(UI, ^{
      if (engine != job)
        return;
      engine = nil;
      if (v.length)
        aura_transformed(H(self), H(v));
      else
        [self bloodFinish:job->failure ?: @"The selected transformation failed."];
    });
  });
}
- (void)bloodPreview:(NSString *)key {
  if (!EQ(key, @"previewOutput")) {
    BOOL commands = EQ(key, @"validateCommands");
    NSString *s = commands ? VAL(commands) : VAL(profiles);
    uint8_t buf[8192];
    size_t n = aura_validate(BYTES(s), commands, buf, sizeof buf);
    ask(@"Validation", utf(buf, n) ?: @"Invalid configuration", @"OK");
    return;
  }
  NSString *value = draft ?: [self bloodValue:@"draft"];
  Engine *job = [Engine new];
  engine = job;
  [self bloodAdvance:4];
  dispatch_async(BG, ^{
    NSString *v = [job apply:value raw:NO];
    dispatch_async(UI, ^{
      if (engine != job)
        return;
      engine = nil;
      [self bloodFinish:v ? nil : (job->failure ?: @"Enter text to preview.")];
      if (v)
        [self view:@"Output preview" text:v path:nil];
    });
  });
}
- (void)captureText {
  NSString *p = join(file(@"captures"), [NSUUID.UUID.UUIDString stringByAppendingString:@".png"]);
  NSTask *t = [NSTask new];
  t.executableURL = [NSURL fileURLWithPath:@"/usr/sbin/screencapture"];
  t.arguments = @[ @"-i", @"-x", @"-t", @"png", p ];
  NSUInteger gen = epoch;
  t.terminationHandler = ^(NSTask *done) {
    dispatch_async(UI, ^{
      if (epoch != gen)
        return;
      if (done.terminationStatus || ![FM fileExistsAtPath:p])
        [self bloodFinish:nil];
      else
        aura_capture_ready(H(self), H(p), false);
    });
  };
  if (![t launchAndReturnError:nil])
    [self bloodFinish:@"Screen capture failed."];
}
- (void)openCapture {
  NSString *p = pick(@"Select original capture", file(@"captures"), NO);
  if (!p)
    return;
  if (!inside(p, @"captures") || ![@[ @"jpg", @"png" ] containsObject:p.pathExtension] ||
      ![[NSUUID alloc] initWithUUIDString:p.lastPathComponent.stringByDeletingPathExtension]) {
    [self bloodNotice:@"Choose an original Native screenshot."];
    return;
  }
  aura_capture_ready(H(self), H(p), true);
}
- (void)bloodOCR:(NSString *)p {
  NSUInteger gen = epoch;
  dispatch_async(BG, ^{
    NSString *t = recognizeImage(p);
    NSString *saved = readText([p stringByAppendingString:@".md"]) ?: @"";
    dispatch_async(UI, ^{
      if (epoch != gen)
        return;
      if (!t) {
        [self bloodFinish:@"Vision could not read this image."];
        return;
      }
      aura_capture_notes(H(self), H(p), H(saved), H(t));
    });
  });
}
- (void)bloodAnnotate:(NSString *)path notes:(NSString *)text {
  Ink *i = [Ink new];
  i->image = [[NSImage alloc] initWithContentsOfFile:path];
  NSSize size = i->image.size;
  if (size.width <= 0 || size.height <= 0)
    return;
  NSString *ink = [path stringByAppendingString:@".json"];
  i->lines = [load(ink) mutableCopy] ?: [NSMutableArray array];
  double scale = MIN(1, MIN(650 / size.width, 360 / size.height));
  if (aura_mark(H(i), size.width * scale, size.height * scale)) {
    if (![[i flatten] writeToFile:[path stringByAppendingString:@".marked.png"] atomically:YES] ||
        !save(i->lines, ink))
      [self bloodNotice:@"Could not save markup."];
  }
  [self view:@"Capture notes" text:text path:[path stringByAppendingString:@".md"]];
}
- (void)bloodRevealUpdate:(NSString *)path {
  [WS activateFileViewerSelectingURLs:@[ [NSURL fileURLWithPath:path] ]];
}
- (void)update {
  NSString *p = pick(@"Locate verified download", file(@"updates"), NO);
  if (inside(p, @"updates") && EQ(p.pathExtension, @"dmg") &&
      EQ(sha(p), readText([p stringByAppendingString:@".sha256"])))
    [self bloodApplyUpdate:p];
  else if (p)
    [self bloodNotice:@"Unverified update."];
}
- (void)manualCheck {
  [self checkRelease:YES];
}
- (void)checkAtLaunch {
  [self checkRelease:NO];
}
- (void)checkRelease:(BOOL)manual {
  if (checking)
    return;
  checking = YES;
  NSURL *url =
      [NSURL URLWithString:@"https://api.github.com/repos/iamudesharma/dictator/releases/latest"];
  [[[NSURLSession sharedSession]
        dataTaskWithURL:url
      completionHandler:^(NSData *d, NSURLResponse *r, NSError *err) {
        NSDictionary *release = json(d);
        NSDictionary *found = nil;
        if ([release isKindOfClass:NSDictionary.class] &&
            [release[@"tag_name"] isKindOfClass:NSString.class] &&
            [release[@"assets"] isKindOfClass:NSArray.class]) {
          for (NSDictionary *a in release[@"assets"]) {
            if (![a isKindOfClass:NSDictionary.class] ||
                ![a[@"name"] isKindOfClass:NSString.class] ||
                ![a[@"digest"] isKindOfClass:NSString.class] ||
                ![a[@"browser_download_url"] isKindOfClass:NSString.class] ||
                ![a[@"size"] isKindOfClass:NSNumber.class])
              continue;
            NSDictionary *row = @{
              @"current" :
                  [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"],
              @"tag" : release[@"tag_name"],
              @"draft" : @([release[@"draft"] isEqual:@NO] == NO),
              @"preview" : @([release[@"prerelease"] isEqual:@NO] == NO),
              @"name" : a[@"name"],
              @"digest" : a[@"digest"],
              @"url" : a[@"browser_download_url"],
              @"size" : a[@"size"]
            };
            if (aura_release(H(row))) {
              found = row;
              break;
            }
          }
        }
        dispatch_async(UI, ^{
          checking = NO;
          if (err || [(NSHTTPURLResponse *)r statusCode] != 200) {
            if (manual)
              [self bloodNotice:@"Could not check for updates."];
            return;
          }
          unsigned action = aura_offer(H(self), manual, H(found[@"name"]));
          if (!action || checking)
            return;
          checking = YES;
          NSString *dest = join(file(@"updates"), found[@"name"]);
          NSString *digest = [found[@"digest"] substringFromIndex:7];
          [[[NSURLSession sharedSession]
              downloadTaskWithURL:[NSURL URLWithString:found[@"url"]]
                completionHandler:^(NSURL *f, NSURLResponse *response, NSError *error) {
                  BOOL valid =
                      f && !error &&
                      [FM attributesOfItemAtPath:f.path error:nil].fileSize ==
                          [found[@"size"] unsignedLongLongValue] &&
                      EQ(sha(f.path), digest) &&
                      (EQ(sha(dest), digest) || [FM moveItemAtPath:f.path toPath:dest error:nil]) &&
                      [digest writeToFile:[dest stringByAppendingString:@".sha256"]
                               atomically:YES
                                 encoding:NSUTF8StringEncoding
                                    error:nil];
                  dispatch_async(UI, ^{
                    checking = NO;
                    if (valid)
                      aura_downloaded(H(self), action, H(dest));
                    else
                      [self bloodNotice:@"Update verification failed."];
                  });
                }] resume];
        });
      }] resume];
}
@end
