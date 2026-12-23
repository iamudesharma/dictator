#import <Cocoa/Cocoa.h>
#import <Speech/Speech.h>
#import <Carbon/Carbon.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreAudio/CoreAudio.h>
#import <ServiceManagement/ServiceManagement.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <Vision/Vision.h>
#import <CommonCrypto/CommonDigest.h>
#import <Security/Security.h>
#import <sys/resource.h>
#import <libproc.h>
#import <sys/stat.h>
#import <fcntl.h>
#import "Core.h"

#define H(o) ((uint64_t)(__bridge void *)(o))
#define O(n) ((__bridge id)(void *)(n))
#define BYTES(s)                                                                                   \
  (const uint8_t *)[(s) UTF8String], [(s) lengthOfBytesUsingEncoding:NSUTF8StringEncoding]
#define D NSUserDefaults.standardUserDefaults
#define FM NSFileManager.defaultManager
#define WS NSWorkspace.sharedWorkspace
#define RES NSBundle.mainBundle.resourcePath
#define BG dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0)
#define UI dispatch_get_main_queue()
#define FLAG(k) [D boolForKey:@ #k]
#define VAL(k) ([D stringForKey:@ #k] ?: @"")
#define EQ(a, b) [(a) isEqual:(b)]
#define NOW NSProcessInfo.processInfo.systemUptime
#define KEY(k) if (EQ(key, @ #k))
static NSString *root, *shared;
static NSMutableDictionary *catalog;
static BOOL testing;
static NSString *join(NSString *a, NSString *b) { return [a stringByAppendingPathComponent:b]; }
static NSString *file(NSString *p) { return join(root, p); }
static NSString *temp(NSString *ext) {
  return [join(file(@"tmp"), NSUUID.UUID.UUIDString) stringByAppendingPathExtension:ext];
}
static NSString *trim(NSString *t) {
  return [t stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
}
static NSString *utf(const void *buf, size_t n) {
  return [[NSString alloc] initWithBytes:buf length:n encoding:NSUTF8StringEncoding];
}
static NSString *readText(NSString *p) {
  return [NSString stringWithContentsOfFile:p encoding:NSUTF8StringEncoding error:nil];
}
static id json(NSData *d) {
  return d ? [NSJSONSerialization JSONObjectWithData:d options:0 error:nil] : nil;
}
static id load(NSString *p) { return json([NSData dataWithContentsOfFile:p]); }
static BOOL save(id obj, NSString *p) {
  return [[NSJSONSerialization dataWithJSONObject:obj options:0
                                            error:nil] writeToFile:p atomically:YES];
}
static BOOL mkdirs(NSString *p) {
  if (!p.length || !EQ(p.stringByStandardizingPath, p.stringByResolvingSymlinksInPath))
    return NO;
  BOOL directory = NO;
  if ([FM fileExistsAtPath:p isDirectory:&directory])
    return directory && [FM isWritableFileAtPath:p];
  if (![FM createDirectoryAtPath:p
          withIntermediateDirectories:YES
                           attributes:@{
                             NSFilePosixPermissions : @0700
                           }
                                error:nil] ||
      !EQ(p.stringByStandardizingPath, p.stringByResolvingSymlinksInPath)) {
    return NO;
  }
  return YES;
}
static NSInteger ask(NSString *title, NSString *message, NSString *buttons) {
  return aura_dialog(H(title), H(message ?: @""), 0, BYTES(buttons));
}
static void later(double s, dispatch_block_t block) {
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, s * NSEC_PER_SEC), UI, block);
}
static NSString *keyboard(void) {
  TISInputSourceRef src = TISCopyCurrentKeyboardInputSource();
  if (!src)
    return @"";
  NSString *name =
      [(__bridge NSString *)TISGetInputSourceProperty(src, kTISPropertyInputSourceID) copy];
  CFRelease(src);
  return name ?: @"";
}
static NSString *pick(NSString *title, NSString *dir, BOOL folder) {
  NSOpenPanel *p = NSOpenPanel.openPanel;
  p.title = title;
  p.canChooseDirectories = folder;
  p.canChooseFiles = !folder;
  p.directoryURL = [NSURL fileURLWithPath:dir];
  return [p runModal] == NSModalResponseOK ? p.URL.path : nil;
}
static NSString *sha(NSString *p) {
  NSInputStream *s = [NSInputStream inputStreamWithFileAtPath:p];
  [s open];
  CC_SHA256_CTX c;
  CC_SHA256_Init(&c);
  uint8_t buf[65536];
  NSInteger n;
  while ((n = [s read:buf maxLength:sizeof buf]) > 0)
    CC_SHA256_Update(&c, buf, (CC_LONG)n);
  [s close];
  if (n < 0)
    return nil;
  CC_SHA256_Final(buf, &c);
  NSMutableString *out = [NSMutableString string];
  for (int i = 0; i < 32; i++)
    [out appendFormat:@"%02x", buf[i]];
  return out;
}
static NSString *relative(NSDictionary *r) {
  return r[@"localName"] ? join(r[@"architecture"], r[@"localName"])
                         : join(join(@"gguf", r[@"id"]), r[@"filename"]);
}
static NSString *location(NSDictionary *r) {
  NSString *sub = join(@"models", relative(r));
  for (NSString *base in @[ root, shared, join(shared, @"blood") ]) {
    NSString *p = join(base, sub);
    if ([FM attributesOfItemAtPath:p error:nil].fileSize == [r[@"bytes"] unsignedLongLongValue])
      return p;
  }
  return nil;
}
#import "AppleSpeech.inc"
static uint64_t missingBytes(NSString *key) {
  if (EQ(key, appleID)) return 0;
  uint64_t size = 0;
  for (NSDictionary *row in catalog[key])
    if (!location(row))
      size += [row[@"bytes"] unsignedLongLongValue];
  return size;
}
static NSString *weight(NSString *key) {
  if (EQ(key, appleID)) return nil;
  NSArray *rows = catalog[key];
  if (!rows.count)
    return nil;
  NSString *p = location(rows.firstObject);
  if (!p)
    return nil;
  for (NSDictionary *r in rows)
    if (!EQ(location(r).stringByDeletingLastPathComponent, p.stringByDeletingLastPathComponent))
      return nil;
  return p;
}
static NSArray *installed(void) {
  NSMutableArray *a = [NSMutableArray array];
  for (NSString *k in catalog)
    if (weight(k) && aura_engine(BYTES(k)) != 4)
      [a addObject:k];
  if (appleEnabled()) [a addObject:appleID];
  return a;
}
// Never wait for external-volume access before entering AppKit.
static BOOL prepare(NSString *chosen) {
  NSString *p = NSBundle.mainBundle.bundlePath.stringByDeletingLastPathComponent;
  if (!chosen) {
    while (p.length > 1 && ![FM fileExistsAtPath:join(p, @".aurascribe/models")])
      p = p.stringByDeletingLastPathComponent;
    chosen = p.length > 1 ? join(p, @".aurascribe") : [D stringForKey:@"storage"];
  }
  BOOL dir = NO;
  if (!chosen.length || ![FM fileExistsAtPath:join(chosen, @"models") isDirectory:&dir] || !dir)
    return NO;
  shared = chosen;
  root = join(shared, testing ? join(@"native-tests", NSUUID.UUID.UUIDString) : @"native");
  for (NSString *k in @[
         @"tmp", @"cache", @"models", @"meetings", @"captures", @"shot-history", @"reports",
         @"updates"
       ])
    if (!mkdirs(file(k)))
      return NO;
  catalog = [load(join(RES, @"weights.json")) mutableCopy];
  catalog[appleID] = @[ @{@"id": appleID, @"name": @"Apple Speech (on device)"} ];
  for (NSDictionary *r in load(join(RES, @"models.json")))
    catalog[r[@"id"]] = @[ r ];
  for (NSString *p in [FM contentsOfDirectoryAtPath:file(@"models") error:nil])
    if ([p hasPrefix:@"custom-"] && [p hasSuffix:@".json"]) {
      NSDictionary *r = load(join(file(@"models"), p));
      if ([r isKindOfClass:NSDictionary.class] && EQ(r[@"id"], p.stringByDeletingPathExtension) &&
          EQ(r[@"filename"], [r[@"id"] stringByAppendingString:@".gguf"]) && !r[@"localName"])
        catalog[r[@"id"]] = @[ r ];
    }
  return catalog.count > 0;
}
#import "OpenCode.inc"
#import "Engine.inc"

@class SessionAudio, Track, SelectionPanel;
@interface Host : NSObject <NSApplicationDelegate, NSWindowDelegate, NSTextViewDelegate,
                            NSMenuDelegate, NSURLSessionTaskDelegate> {
@public
  NSStatusItem *item;
  NSWindow *settings, *practice;
  NSPanel *hud;
  NSView *waveBars[7];
  NSProgressIndicator *hudSpinner;
  NSTextField *hudText, *result, *filterLevel;
  NSButton *recordButton, *practiceModel;
  NSTextView *editor, *notes, *historyView;
  NSString *originalText, *noteSource, *message, *current, *last, *draft, *target, *selection,
      *meetingName, *recordPath, *meetingPath, *historyQuery;
  NSInteger page;
  uint32_t phase;
  NSUInteger epoch, expiry;
  BOOL local, raw, filtering, checking, installing, opening;
  uint64_t lastVoice;
  double started, partialAt, tapped;
  int tapCount;
  NSTimer *timer, *meetingTimer;
  NSSound *sound;
  Engine *engine, *preview, *stream;
  NSMutableDictionary *typing, *hotkeys;
  NSDictionary *snapshot;
  NSURLSessionTask *transfer;
  Track *mic;
  dispatch_group_t streamDone;
  NSString *streamText, *pausedBrowser, *mediaToken;
  NSRunningApplication *owner;
  id pinWindow, pinMonitor;
  NSUInteger pinGeneration;
  BOOL meetingPaused, meetingMuted, meetingHasMic, pinInterrupted, monitorTrusted, modifierStart;
  double releasedAt;
  NSString *timings;
  id pinned, selectionRange, globalMonitor, localMonitor;
  EventHandlerRef keyboardHandler;
  AudioDeviceID volumeDevice;
  float originalVolume, changedVolume;
  BOOL ducked;
  id movie;
  SelectionPanel *selectionPanel;
  NSString *pendingOCR;
  double pendingUntil;
  NSMutableArray *cards, *pins;
  SessionAudio *audio;
  dispatch_source_t pressure;
}
- (void)bloodFinish:(NSString *)error;
- (void)bloodNotice:(NSString *)text;
- (void)bloodStatus:(NSString *)text;
- (void)bloodInvoke:(NSString *)key;
- (void)bloodPage:(uint32_t)n;
- (void)bloodClick:(id)sender;
- (void)bloodAdvance:(uint32_t)ev;
- (void)view:(NSString *)title text:(NSString *)text path:(NSString *)p;
- (BOOL)busy;
- (void)redraw;
@end
@interface Host (Session)
- (void)runClip:(NSString *)p dictation:(BOOL)isDictation;
- (void)stop;
@end
@interface Host (Platform)
- (void)prepareEditor:(NSNotification *)note;
- (void)registerKeys;
- (void)restore;
- (void)endTarget;
- (void)show:(NSString *)s;
- (void)displayIndicator:(NSString *)text listening:(BOOL)listening busy:(BOOL)busy;
- (void)updateWave:(double)level;
- (void)hideIndicator;
- (void)pin;
@end
@interface Host (Storage)
- (void)bloodInstall:(NSString *)key;
@end
@interface Host (Media)
- (void)processMeeting:(NSString *)dir transcript:(NSString *)src recorded:(BOOL)ready;
@end
#import "UI.inc"
static id axRead(id field, CFStringRef key);
#import "Session.inc"
#import "Platform.inc"
#import "Storage.inc"
#import "Tools.inc"
#import "Capture.inc"
#import "Media.inc"
#import "Automation.inc"
#import "Tests.inc"
int main(int argc, const char **argv) {
  @autoreleasepool {
    testing = argc > 1 && (!strcmp(argv[1], "--test") || !strcmp(argv[1], "--benchmark") ||
                           !strcmp(argv[1], "--measure"));
    umask(0077);
    aura_defaults();
    if (argc > 1 && (argv[1][0] != '-' || !strcmp(argv[1], "--help")))
      return headless(argc, argv);
    if (testing && !prepare(nil))
      return 70;
    if (argc > 1 && !strcmp(argv[1], "--benchmark"))
      return benchmark(argc, argv);
    [NSApplication sharedApplication];
    Host *__attribute__((objc_precise_lifetime)) host = [Host new];
    aura_launch(H(host));
    return 0;
  }
}
