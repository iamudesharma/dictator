// Run only on a blank ChatGPT composer. No Return event and no transcript logging.
#define main disposable_editor_main
#include "editor.m"
#undef main

static id readAX(id object,CFStringRef key) {
    CFTypeRef value=NULL;
    if(!object || AXUIElementCopyAttributeValue((__bridge AXUIElementRef)object,key,&value))
        return nil;
    return CFBridgingRelease(value);
}
static void press(CGKeyCode code, CGEventFlags flags) {
    if (code != 0 && code != 51) abort();
    for(int i=0;i<2;i++) {
        CGEventRef e=CGEventCreateKeyboardEvent(NULL,code,!i);
        CGEventSetFlags(e,flags);
        CGEventPost(kCGHIDEventTap,e);
        CFRelease(e);
    }
}
static NSString *trimNL(NSString *s) {
    return [s stringByTrimmingCharactersInSet:NSCharacterSet.newlineCharacterSet];
}
static void pauseMS(int n) {
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:n/1000.]];
}
static double during;
static NSString *transient;
static void sample(void) {
    @autoreleasepool {
        running=NO;
        double used=tree(target,0),appRSS=rss(target);
        peak=MAX(peak,used);
        parentPeak=MAX(parentPeak,appRSS);
        if(!stop)during=used;
        if(workerAt&&!running&&!workerEnd)workerEnd=now();
        if(workerEnd&&!settledRSS&&now()-workerEnd>=1)settledRSS=used;
        if(!recordingAt&&!stop&&clips().count)recordingAt=now();
        if(board.changeCount!=observed){
            observed=board.changeCount;
            if([before isEqual:contents()])restored=now();
            else if(!transient)transient=[board stringForType:NSPasteboardTypeString];
        }
        samples++;
    }
    pauseMS(10);
}
int main(int argc,char**argv){@autoreleasepool{
    if(argc!=3||!CGPreflightPostEventAccess()||!AXIsProcessTrusted())return 3;
    target=atoi(argv[1]);mode=0;
    NSRunningApplication *native=[NSRunningApplication runningApplicationWithProcessIdentifier:target];
    if(![native.bundleIdentifier isEqual:@"org.aurascribe.native.blood"]||
       ![native.bundleURL.path isEqual:@"/Applications/AuraScribe Native.app"])return 4;
    NSRunningApplication *chat=[NSRunningApplication runningApplicationsWithBundleIdentifier:@"com.openai.codex"].firstObject;
    if(!chat)return 5;
    NSDictionary *prefs=[NSUserDefaults.standardUserDefaults persistentDomainForName:native.bundleIdentifier];
    if(![prefs[@"binding"]isEqual:@"Hold Option"] || [prefs[@"live"]boolValue] ||
       (prefs[@"restore"] && ![prefs[@"restore"]boolValue]))return 10;
    [chat activateWithOptions:3];pauseMS(650);
    id app=CFBridgingRelease(AXUIElementCreateApplication(chat.processIdentifier));
    id field=readAX(app,kAXFocusedUIElementAttribute);
    NSString*initialValue=readAX(field,kAXValueAttribute);
    BOOL (^focused)(void)=^BOOL{return chat.active&&[field isEqual:readAX(app,kAXFocusedUIElementAttribute)];};
    if(!focused()||![readAX(field,kAXRoleAttribute)isEqual:@"AXTextArea"]||
       ![initialValue isKindOfClass:NSString.class]||initialValue.length>1||trimNL(initialValue).length){
        fprintf(stderr,"No blank composer\n");return 6;
    }
    directory=@"../.aurascribe/native/tmp";
    board=NSPasteboard.generalPasteboard;initial=observed=board.changeCount;before=contents();
    sound=[[NSSound alloc]initWithContentsOfFile:@(argv[2]) byReference:NO];
    baseline=tree(target,0);
    if(![NSFileManager.defaultManager isReadableFileAtPath:directory]||
       !before.count||!sound||clips().count||!focused()||!baseline||workerAt||
       ![initialValue isEqual:readAX(field,kAXValueAttribute)]||initial!=board.changeCount)return 7;
    start=now();post(YES);
    while(now()-start<4.55){
        sample();
        if(!focused()||![initialValue isEqual:readAX(field,kAXValueAttribute)]){lost=YES;break;}
        if(!recordingAt&&now()-start>2)break;
        if(!played&&recordingAt&&now()-start>=1.15){
            played=[sound play];if(!played)break;
        }
    }
    stop=now();post(NO);[sound stop];
    NSString *after=nil;
    while(now()-stop<18){
        sample();
        if(!focused())lost=YES;
        if(!lost&&!first){
            after=readAX(field,kAXValueAttribute);
            if(trimNL(after).length)first=now();
        }
        if(first&&now()-first>1.5&&(!workerAt||settledRSS))break;
        if(!recordingAt&&!workerAt&&now()-stop>2)break;
    }
    BOOL exact=[words(after)isEqual:@"the blue bicycle is parked beside the garden gate"];
    BOOL matched=transient.length&&[trimNL(after)isEqual:trimNL(transient)];
    BOOL equal=[before isEqual:contents()];
    BOOL cleaned=NO;
    // Only select and delete a single confirmed test utterance, never an existing draft.
    BOOL synthetic=exact||[words(after) containsString:@"blue bicycle is parked"];
    if(!lost&&matched&&synthetic&&focused()&&[after isEqual:readAX(field,kAXValueAttribute)]){
        press(0,kCGEventFlagMaskCommand);pauseMS(150);
        if(focused()&&[after isEqual:readAX(field,kAXValueAttribute)]&&
           [trimNL(readAX(field,kAXSelectedTextAttribute))isEqual:trimNL(after)])press(51,0);
        pauseMS(300);cleaned=[initialValue isEqual:readAX(field,kAXValueAttribute)];
    }
    NSDictionary *row=@{@"played":@(played),@"captureMs":recordingAt?ms(recordingAt-start):@(-1),
      @"holdMs":ms(stop-start),@"stopToTextMs":first?ms(first-stop):@(-1),
      @"startToTextMs":first?ms(first-start):@(-1),@"stopToWorkerExitMs":workerEnd?ms(workerEnd-stop):@(-1),
      @"insertToRestoredMs":first&&restored?ms(restored-first):@(-1),
      @"clipboardItems":@(before.count),@"clipboardChanged":@(initial!=observed),@"clipboardEqual":@(equal),
      @"matchesPaste":@(matched),@"exactWords":@(exact),@"cleaned":@(cleaned),@"focusLost":@(lost),
      @"idleMiB":mib(baseline),@"recordingMiB":mib(during),@"peakMiB":mib(peak),
      @"appPeakMiB":mib(parentPeak),@"workerPeakMiB":mib(workerPeak),@"afterMiB":mib(settledRSS),@"samples":@(samples)};
    NSData *data=[NSJSONSerialization dataWithJSONObject:row options:NSJSONWritingSortedKeys error:nil];
    fwrite(data.bytes,1,data.length,stdout);puts("");
    return !(played&&first&&restored&&equal&&matched&&cleaned&&!lost);
}}
