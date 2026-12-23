// Separate paste destination for real macOS dictation tests. Never persist user clipboard or text.
#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#import <libproc.h>
#import <unistd.h>

static double now(void){return NSProcessInfo.processInfo.systemUptime;}
static pid_t target;
static int mode,roundNo;
static double baseline,peak,parentPeak,workerPeak,start,stop,first,restored,recordingAt,workerAt,workerEnd;
static BOOL running,played;
static double settledRSS;
static int samples,changes,pastes;
static BOOL lost,triggered;
static NSString *kind,*directory,*fixture,*worker=@"";
static NSWindow *window;
static NSTextView*editor;
static NSTextField*label;
static NSPasteboard*board;
static NSInteger initial,observed;
static NSArray*before;
static NSSound*sound;
static NSSet*existing;
static double rss(pid_t pid){
 struct proc_taskinfo t;
 return proc_pidinfo(pid,PROC_PIDTASKINFO,0,&t,sizeof(t))==sizeof(t)?t.pti_resident_size/1048576.:0;
}
static double tree(pid_t p,int depth){
 double total=rss(p);if(!total||depth>=4)return total;
 pid_t children[64];
 int count=proc_listchildpids(p,children,sizeof(children));
 for(int i=0;i<count&&i<64;i++){
  pid_t c=children[i]; if(c<=0||c==p)continue;
  char path[PROC_PIDPATHINFO_MAXSIZE]={0};proc_pidpath(c,path,sizeof path);
  const char *name=strrchr(path,47);name=name?name+1:path;
  double used=tree(c,depth+1);total+=used;
  if(strstr(name,"transcribe")||strstr(name,"inference")||strstr(name,"sherpa")||strstr(name,"recognize")){
    running=YES;if(!workerAt)workerAt=now();worker=@(name);workerPeak=MAX(workerPeak,used);
  }
 }
 return total;
}
static NSArray*contents(void){
 NSMutableArray*all=[NSMutableArray array];
 for(NSPasteboardItem*item in board.pasteboardItems){
   NSMutableDictionary*d=[NSMutableDictionary dictionary];
   for(NSString*type in item.types){NSData*b=[item dataForType:type];if(!b)return nil;d[type]=b;}
   [all addObject:d];
 }
 return all;
}
static BOOL focus(void){
 return window.keyWindow&&[window firstResponder]==editor&&NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier==getpid();
}
static NSSet*clips(void){
 NSMutableSet*set=[NSMutableSet set];
 for(NSString*n in [NSFileManager.defaultManager contentsOfDirectoryAtPath:directory error:nil])
  if([n.pathExtension isEqual:@"wav"]||[n hasPrefix:@"dictation_"])[set addObject:n];
 return set;
}
static void post(BOOL down){
 CGKeyCode key=mode==0?58:mode==3?2:38;
 CGEventRef e=CGEventCreateKeyboardEvent(NULL,key,down);
 if(!e)exit(6);
 if(!mode){CGEventSetType(e,kCGEventFlagsChanged);CGEventSetFlags(e,down?kCGEventFlagMaskAlternate:0);}else CGEventSetFlags(e,kCGEventFlagMaskShift|(mode==3?kCGEventFlagMaskAlternate:kCGEventFlagMaskControl)|kCGEventFlagMaskCommand);

 CGEventPost(kCGHIDEventTap,e);CFRelease(e);
}
static void signalKey(BOOL begin){
 if(!mode)post(begin);else{post(YES);post(NO);}
}
static NSString*words(NSString*s){
 NSArray*parts=[s.lowercaseString componentsSeparatedByCharactersInSet:NSCharacterSet.alphanumericCharacterSet.invertedSet];
 NSMutableArray*a=[NSMutableArray array];for(NSString*t in parts)if(t.length)[a addObject:t];return [a componentsJoinedByString:@" "];
}
static NSNumber*ms(double t){return @(llround(t*1000));}
static NSNumber*mib(double n){return @(round(n*10)/10);}
static void finish(void){
 BOOL equal=[before isEqual:contents()];
 BOOL exact=[words(editor.string)isEqual:@"the blue bicycle is parked beside the garden gate"];
 NSDictionary*row=@{@"app":kind,@"played":@(played),@"treeOneSecondAfterWorkerMiB":settledRSS?mib(settledRSS):@(-1),@"iteration":@(roundNo),@"captureObserved":@(recordingAt>0),
 @"captureFileMs":recordingAt?ms(recordingAt-start):@(-1),@"hotkeyIntervalMs":ms(stop-start),
 @"stopToTextMs":first?ms(first-stop):@(-1),@"startToTextMs":first?ms(first-start):@(-1),
 @"stopToWorkerExitMs":workerEnd?ms(workerEnd-stop):@(-1),@"stopToWorkerMs":workerAt?ms(workerAt-stop):@(-1),@"worker":worker,
 @"treeIdleMiB":mib(baseline),@"treePeakMiB":mib(peak),@"appPeakMiB":mib(parentPeak),
 @"workerPeakMiB":mib(workerPeak),@"treeEndMiB":mib(tree(target,0)),@"samples":@(samples),
 @"focusLost":@(lost),@"pasteEvents":@(pastes),@"textEdits":@(changes),@"chars":@(editor.string.length),
 @"exactWords":@(exact),@"clipboardChanged":@(board.changeCount!=initial),@"clipboardItems":@(before.count),
 @"clipboardEqual":@(equal),@"insertToRestoredMs":restored&&first?ms(restored-first):@(-1)};
 NSData*d=[NSJSONSerialization dataWithJSONObject:row options:NSJSONWritingSortedKeys error:nil];
 fwrite(d.bytes,1,d.length,stdout);puts("");fflush(stdout);
 exit(played && first && pastes==1 && changes==1 && exact && restored && equal && !lost ? 0 : 2);
}
@interface Destination:NSTextView
@end
@implementation Destination
-(void)paste:(id)sender{pastes++;[super paste:sender];}
-(void)didChangeText{[super didChangeText];if(start&&self.string.length){if(!first)first=now();changes++;}}
@end
static void tick(void){
 double t=now();
 if(!start)return;
 running=NO;double sample=tree(target,0);peak=MAX(peak,sample);
 if(workerAt&&!running&&!workerEnd)workerEnd=now();
 if(workerEnd&&!settledRSS&&t-workerEnd>=1.0)settledRSS=sample;
 parentPeak=MAX(parentPeak,rss(target));samples++;
 if(!focus()&&!lost){
    lost=YES;
    BOOL targetActive=NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier==target;
    fprintf(stderr,"Focus change after %.0f ms, target active %d\n",(t-start)*1000,targetActive);
    if(targetActive && !stop && !triggered){
      [window makeKeyAndOrderFront:nil];[window makeFirstResponder:editor];[NSApp activateIgnoringOtherApps:YES];
    }
 }
 if(!recordingAt&&!stop&&![existing isEqual:clips()]){
    recordingAt=t;
    fprintf(stderr,"Capture file at %.0f ms\n",1000*(t-start));
 }
 double delay=recordingAt?MAX(0.,recordingAt-start-.95):0;
 if(!recordingAt&&mode&&t-start>9){
   fprintf(stderr,"No capture file, quitting dedicated target.\n");
   [[NSRunningApplication runningApplicationWithProcessIdentifier:target] terminate];
   exit(13);
 }
 if(stop && t-stop>1.5 && !workerAt && ![existing isEqual:clips()]){
    fprintf(stderr,"Unfinished recording, quitting dedicated target.\n");
    [[NSRunningApplication runningApplicationWithProcessIdentifier:target] terminate];
    exit(11);
 }
 if(!triggered&&recordingAt&&t-start>=1.15+delay){
   triggered=YES;
   if(focus() && recordingAt){played=[sound play];label.stringValue=@"Playing the test phrase through the speakers…";}
 }
 if(!stop&&(((!mode||recordingAt)&&t-start>=4.55+delay)||(!focus()&&lost&&(!mode||(recordingAt&&t-recordingAt>.8))))){
   stop=now(); [sound stop];
   fprintf(stderr,"Stop at %.0f ms\n",1000*(stop-start));
   if(!mode||recordingAt)signalKey(NO);
   label.stringValue=@"Waiting for external insertion…";
 }
 if(!stop)return;
 NSInteger current=board.changeCount;
 if(observed!=current){observed=current;if(first&&current!=initial&&[before isEqual:contents()])restored=now();}
 if((first&&t-first>1.5)||t-stop>14)finish();
}
int main(int argc,const char**argv){@autoreleasepool{
 if(argc!=6||!CGPreflightPostEventAccess())return 4;
 kind=@(argv[1]);target=atoi(argv[2]);roundNo=atoi(argv[3]);fixture=@(argv[4]);directory=@(argv[5]);
 NSDictionary*apps=@{@"native":@"org.aurascribe.native.blood",@"hybrid":@"com.aurascribe.blood.experimental",@"flutter":@"com.aurascribe.voiceToText"};
 if(![[NSRunningApplication runningApplicationWithProcessIdentifier:target].bundleIdentifier isEqual:apps[kind]])return 5;
 mode=[kind isEqual:@"native"]?1:[kind isEqual:@"hybrid"]?2:getenv("AURA_RAW")?3:0;
 [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
 sound=[[NSSound alloc]initWithContentsOfFile:fixture byReference:NO];
 if(!sound||sound.duration<2||sound.duration>3.15)return 7;
 window=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,570,198) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
 window.title=[@"AuraScribe · Disposable test editor · " stringByAppendingString:kind];
 label=[NSTextField labelWithString:@"Testing global dictation. Please leave this field focused."];
 label.frame=NSMakeRect(15,151,534,25);[window.contentView addSubview:label];
 editor=[[Destination alloc]initWithFrame:NSMakeRect(15,15,540,125)];editor.richText=NO;
 editor.font=[NSFont systemFontOfSize:19];[window.contentView addSubview:editor];
 NSMenu*main=[NSMenu new];NSMenu*edit=[NSMenu new];
 [main addItemWithTitle:@"Edit" action:nil keyEquivalent:@""].submenu=edit;
 [edit addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
 NSApp.mainMenu=main;
 dispatch_async(dispatch_get_main_queue(),^{
 [window center];[window makeKeyAndOrderFront:nil];[window makeFirstResponder:editor];[NSApp activateIgnoringOtherApps:YES];
 dispatch_after(dispatch_time(DISPATCH_TIME_NOW,1500*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
  if(!focus()){fprintf(stderr,"test editor not focused\n");exit(8);}
  board=NSPasteboard.generalPasteboard;initial=observed=board.changeCount;before=contents();
  if(!before.count||initial!=board.changeCount){fprintf(stderr,"clipboard unavailable\n");exit(9);}
  if(![NSFileManager.defaultManager isReadableFileAtPath:directory] || clips().count){
    fprintf(stderr,"Recording directory unavailable or occupied.\n");exit(12);
  }
  existing=clips();baseline=tree(target,0);if(!baseline||workerAt||!focus())exit(10);
  start=now();signalKey(YES);
  [NSTimer scheduledTimerWithTimeInterval:.01 repeats:YES block:^(NSTimer*timer){tick();}];
 });
 });
 [NSApp run];
 return 0;
}}
