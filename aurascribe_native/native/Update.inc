// Verify the running bundle and the staged release independently. No team on an ad hoc build.
static NSString *signingTeam(NSURL *url) {
  SecStaticCodeRef code = NULL;
  if (SecStaticCodeCreateWithPath((__bridge CFURLRef)url, 0, &code) != errSecSuccess)
    return nil;
  CFDictionaryRef info = NULL;
  if (SecStaticCodeCheckValidity(
          code, kSecCSStrictValidate | kSecCSCheckAllArchitectures | kSecCSCheckNestedCode, NULL) ==
      errSecSuccess)
    SecCodeCopySigningInformation(code, kSecCSSigningInformation, &info);
  CFRelease(code);
  NSDictionary *d = CFBridgingRelease(info);
  return d[(__bridge NSString *)kSecCodeInfoTeamIdentifier];
}
static BOOL systemTool(NSString *name, NSArray *args) {
  NSTask *t = [NSTask new];
  t.executableURL = [NSURL fileURLWithPath:name];
  t.arguments = args;
  t.standardOutput = NSFileHandle.fileHandleWithNullDevice;
  t.standardError = NSFileHandle.fileHandleWithNullDevice;
  if (![t launchAndReturnError:nil])
    return NO;
  [t waitUntilExit];
  return t.terminationStatus == 0;
}
static BOOL validatedApp(NSURL *url, NSString *team) {
  if (!team.length || !EQ(url.path, url.path.stringByResolvingSymlinksInPath) ||
      !EQ(signingTeam(url), team))
    return NO;
  NSBundle *b = [NSBundle bundleWithURL:url];
  if (!EQ(b.bundleIdentifier, NSBundle.mainBundle.bundleIdentifier))
    return NO;
  NSString *next = [b objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
  NSString *installed =
      [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
  return [next isKindOfClass:NSString.class] && aura_newer(BYTES(next), BYTES(installed)) &&
         systemTool(@"/usr/sbin/spctl", @[ @"--assess", @"--type", @"execute", url.path ]);
}
static BOOL stageRelease(NSString *path, NSURL *staged) {
  NSString *team = signingTeam(NSBundle.mainBundle.bundleURL);
  if (!team.length || !inside(path, @"updates") ||
      !EQ(sha(path), readText([path stringByAppendingString:@".sha256"])))
    return NO;
  NSString *mount = temp(@"mount");
  if (!mkdirs(mount))
    return NO;
  if (!systemTool(@"/usr/bin/hdiutil", @[
        @"attach", @"-readonly", @"-nobrowse", @"-noautoopen", @"-mountpoint", mount, path
      ])) {
    rmdir(mount.fileSystemRepresentation);
    return NO;
  }
  NSURL *source = [NSURL fileURLWithPath:join(mount, @"AuraScribe Native.app")];
  BOOL valid = validatedApp(source, team) && [FM copyItemAtURL:source toURL:staged error:nil] &&
               validatedApp(staged, team);
  if (systemTool(@"/usr/bin/hdiutil", @[ @"detach", mount ]))
    rmdir(mount.fileSystemRepresentation);
  return valid;
}
@implementation Host (Updates)
- (void)bloodApplyUpdate:(NSString *)path {
  if (self.busy || transfer || checking)
    return;
  NSURL *app = NSBundle.mainBundle.bundleURL;
  NSURL *parent = app.URLByDeletingLastPathComponent;
  if (!signingTeam(app).length || ![FM isWritableFileAtPath:parent.path]) {
    [self bloodNotice:@"Install requires a signed, writable Native build."];
    return;
  }
  NSString *idString = NSUUID.UUID.UUIDString;
  NSURL *stage = [parent URLByAppendingPathComponent:[idString stringByAppendingString:@".app"]];
  NSString *backup = [@"AuraScribe Native previous "
      stringByAppendingString:[idString stringByAppendingString:@".app"]];
  BOOL background = ![self bloodFlag:@"visible"];
  installing = YES;
  [self bloodAdvance:4];
  [self bloodStatus:@"Verifying signed update"];
  dispatch_async(BG, ^{
    BOOL ok = stageRelease(path, stage);
    dispatch_async(UI, ^{
      BOOL revoked = background && ([self bloodFlag:@"visible"] || !FLAG(updates) ||
                                    !FLAG(autoInstall) || !FLAG(autoFetch));
      if (!ok || revoked || transfer || filtering || meetingPath ||
          ![FM replaceItemAtURL:app
                  withItemAtURL:stage
                 backupItemName:backup
                        options:NSFileManagerItemReplacementWithoutDeletingBackupItem
               resultingItemURL:nil
                          error:nil]) {
        installing = NO;
        if ([FM fileExistsAtPath:stage.path])
          [FM removeItemAtURL:stage error:nil];
        [self bloodFinish:@"Update rejected. Check version, signature and permissions."];
        return;
      }
      NSWorkspaceOpenConfiguration *c = [NSWorkspaceOpenConfiguration configuration];
      c.createsNewApplicationInstance = YES;
      [WS openApplicationAtURL:app
                 configuration:c
             completionHandler:^(NSRunningApplication *running, NSError *error) {
               dispatch_async(UI, ^{
                 installing = NO;
                 if (running && !error) {
                   [NSApp terminate:nil];
                   return;
                 }
                 BOOL restored = [FM replaceItemAtURL:app
                                        withItemAtURL:[parent URLByAppendingPathComponent:backup]
                                       backupItemName:nil
                                              options:0
                                     resultingItemURL:nil
                                                error:nil];
                 [self
                     bloodFinish:restored
                                     ? @"Launch failed. Restored the previous version."
                                     : @"Launch failed. Check the adjacent backup before closing."];
               });
             }];
    });
  });
}
@end
