// Only request one adjacent character. Never read the whole editor or a
// secure field just to decide whether a separating space is needed.
static NSString *spacedInsertion(id field, NSString *text) {
  NSCharacterSet *word = NSCharacterSet.alphanumericCharacterSet;
  if (!field || !text.length || ![word characterIsMember:[text characterAtIndex:0]] ||
      EQ(axRead(field, kAXSubroleAttribute), @"AXSecureTextField"))
    return text;
  id value = axRead(field, kAXSelectedTextRangeAttribute);
  CFRange selection;
  if (!value || CFGetTypeID((__bridge CFTypeRef)value) != AXValueGetTypeID() ||
      !AXValueGetValue((__bridge AXValueRef)value, kAXValueCFRangeType, &selection) ||
      selection.length || selection.location <= 0)
    return text;
  CFRange range = CFRangeMake(selection.location - 1, 1);
  AXValueRef param = AXValueCreate(kAXValueCFRangeType, &range);
  CFTypeRef result = NULL;
  AXError error = AXUIElementCopyParameterizedAttributeValue((__bridge AXUIElementRef)field,
                      kAXStringForRangeParameterizedAttribute, param, &result);
  CFRelease(param);
  NSString *left = CFBridgingRelease(result);
  if (!error && [left isKindOfClass:NSString.class] && left.length &&
      [word characterIsMember:[left characterAtIndex:0]])
    return [@" " stringByAppendingString:text];
  return text;
}

static BOOL internalSpeakers(AudioDeviceID device) {
  AudioObjectPropertyAddress a = {kAudioDevicePropertyTransportType, kAudioObjectPropertyScopeGlobal, 0};
  UInt32 size = 4, v = 0;
  if (AudioObjectGetPropertyData(device,&a,0,NULL,&size,&v) || v != kAudioDeviceTransportTypeBuiltIn)
    return NO;
  a.mSelector = kAudioDevicePropertyDataSource;
  a.mScope = kAudioDevicePropertyScopeOutput;
  return !AudioObjectGetPropertyData(device,&a,0,NULL,&size,&v) && v == 'ispk';
}

// Fixed browser IDs and a per-session UUID only. No transcript, URL or user
// input enters the script. Paired resume only affects elements we paused.
static BOOL browserMedia(NSString *browser, NSString *token, BOOL resume) {
  if (![@[@"com.apple.Safari", @"com.google.Chrome", @"com.microsoft.edgemac",
          @"com.brave.Browser"] containsObject:browser] ||
      ![NSRunningApplication runningApplicationsWithBundleIdentifier:browser].count)
    return NO;
  NSString *js = resume
    ? [NSString stringWithFormat:@"(()=>{const a=window['%@'];if(!a)return;delete window['%@'];for(const [m,s] of a)if(m.isConnected&&m.paused&&m.currentSrc===s)m.play().catch(()=>{});})()",token,token]
    : [NSString stringWithFormat:@"(()=>{const a=Array.from(document.querySelectorAll('audio,video')).filter(m=>!m.paused).map(m=>[m,m.currentSrc]);window['%@']=a;a.forEach(([m])=>m.pause());return a.length;})()",token];
  BOOL safari = EQ(browser,@"com.apple.Safari");
  NSString *tab = resume ? @"t" : safari ? @"current tab of front window" : @"active tab of front window";
  NSString *command = safari ? [NSString stringWithFormat:@"do JavaScript \"%@\" in %@",js,tab]
                             : [NSString stringWithFormat:@"execute %@ javascript \"%@\"",tab,js];
  if (resume)
    command = [NSString stringWithFormat:@"repeat with w in windows\nrepeat with t in tabs of w\ntry\n%@\nend try\nend repeat\nend repeat",command];
  NSString *script = [NSString stringWithFormat:@"tell application id \"%@\"\n%@\nend tell",browser,command];
  NSDictionary *err = nil;
  NSAppleEventDescriptor *response = [[[NSAppleScript alloc] initWithSource:script] executeAndReturnError:&err];
  return !err && (resume || response.int32Value > 0);
}
