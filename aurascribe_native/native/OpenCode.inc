// Optional V2 text generation. No CLI execution, discovery traffic or auto-start.
// The owner-only registration and its password stay out of preferences and logs.
static NSURL *serviceBase(NSDictionary *registration) {
  if (![registration isKindOfClass:NSDictionary.class] ||
      ![registration[@"url"] isKindOfClass:NSString.class] ||
      ![registration[@"pid"] isKindOfClass:NSNumber.class] ||
      [registration[@"pid"] intValue] <= 0 ||
      ![registration[@"password"] isKindOfClass:NSString.class] ||
      ![registration[@"password"] length])
    return nil;
  NSURLComponents *url = [NSURLComponents componentsWithString:registration[@"url"]];
  if (!EQ(url.scheme, @"http") || url.user || url.password || url.query || url.fragment ||
      (url.path.length && !EQ(url.path, @"/")) || url.port.integerValue < 1 ||
      url.port.integerValue > 65535 ||
      ![@[ @"127.0.0.1", @"localhost", @"0.0.0.0", @"::1", @"[::1]" ] containsObject:url.host])
    return nil;
  NSString *host = [url.host containsString:@":"] ? @"[::1]" : @"127.0.0.1";
  return [NSURL
      URLWithString:[NSString stringWithFormat:@"http://%@:%ld", host, url.port.integerValue]];
}
static NSDictionary *privateRegistration(NSString *path) {
  int fd = open(path.fileSystemRepresentation, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
  if (fd < 0)
    return nil;
  struct stat st;
  uint8_t buf[16384];
  ssize_t n = -1;
  if (fstat(fd, &st) == 0 && st.st_uid == geteuid() && !(st.st_mode & 077) && S_ISREG(st.st_mode) &&
      st.st_size > 0 && st.st_size < sizeof buf)
    n = read(fd, buf, sizeof buf);
  close(fd);
  if (n <= 0 || n != st.st_size)
    return nil;
  id reg = json([NSData dataWithBytes:buf length:n]);
  return serviceBase(reg) ? reg : nil;
}
@interface GenerationRequest : NSObject <NSURLSessionDataDelegate> {
  NSMutableData *data;
  dispatch_semaphore_t done;
  BOOL success;
}
@end
@implementation GenerationRequest
- (void)URLSession:(NSURLSession *)s
                          task:(NSURLSessionTask *)t
    willPerformHTTPRedirection:(NSHTTPURLResponse *)r
                    newRequest:(NSURLRequest *)req
             completionHandler:(void (^)(NSURLRequest *))block {
  block(nil);
}
- (void)URLSession:(NSURLSession *)s
          dataTask:(NSURLSessionDataTask *)task
    didReceiveData:(NSData *)chunk {
  if (data.length + chunk.length > 2097152)
    [task cancel];
  else
    [data appendData:chunk];
}
- (void)URLSession:(NSURLSession *)s
                    task:(NSURLSessionTask *)task
    didCompleteWithError:(NSError *)err {
  success = !err && [(NSHTTPURLResponse *)task.response statusCode] == 200;
  dispatch_semaphore_signal(done);
}
- (NSDictionary *)request:(NSDictionary *)reg
                   prompt:(NSString *)prompt
                cancelled:(BOOL (^)(void))cancelled {
  NSURL *base = serviceBase(reg);
  if (!base || cancelled())
    return nil;
  NSString *route = prompt ? @"api/experimental/generate/text" : @"api/info";
  NSMutableURLRequest *req =
      [NSMutableURLRequest requestWithURL:[base URLByAppendingPathComponent:route]];
  NSData *pair = [[@"opencode:" stringByAppendingString:reg[@"password"]]
      dataUsingEncoding:NSUTF8StringEncoding];
  [req setValue:[@"Basic " stringByAppendingString:[pair base64EncodedStringWithOptions:0]]
      forHTTPHeaderField:@"Authorization"];
  if (prompt) {
    req.HTTPMethod = @"POST";
    req.HTTPBody =
        [NSJSONSerialization dataWithJSONObject:@{@"prompt" : prompt} options:0 error:nil];
    [req setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
  }
  NSURLSessionConfiguration *cfg = NSURLSessionConfiguration.ephemeralSessionConfiguration;
  cfg.connectionProxyDictionary =
      @{@"HTTPEnable" : @NO, @"HTTPSEnable" : @NO, @"SOCKSEnable" : @NO};
  cfg.URLCache = nil;
  cfg.HTTPCookieStorage = nil;
  cfg.URLCredentialStorage = nil;
  cfg.timeoutIntervalForResource = prompt ? 30 : 2;
  done = dispatch_semaphore_create(0);
  data = [NSMutableData data];
  NSURLSession *session =
      [NSURLSession sessionWithConfiguration:cfg delegate:self delegateQueue:nil];
  NSURLSessionDataTask *task = [session dataTaskWithRequest:req];
  [task resume];
  while (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC))) {
    if (cancelled()) {
      [session invalidateAndCancel];
      return nil;
    }
  }
  [session finishTasksAndInvalidate];
  id result = success ? json(data) : nil;
  return [result isKindOfClass:NSDictionary.class] ? result : nil;
}
@end
static BOOL serviceMatch(NSDictionary *reg, NSDictionary *info) {
  return reg && info && EQ(reg[@"pid"], info[@"pid"]) &&
         (!reg[@"version"] || EQ(reg[@"version"], info[@"version"]));
}
static NSString *generateText(NSString *prompt, BOOL (^cancelled)(void)) {
  NSString *state = NSProcessInfo.processInfo.environment[@"XDG_STATE_HOME"];
  if (!state.isAbsolutePath)
    state = join(NSHomeDirectory(), @".local/state");
  NSDictionary *reg = privateRegistration(join(state, @"opencode/service.json"));
  if (!reg)
    return nil;
  NSDictionary *info = [[GenerationRequest new] request:reg prompt:nil cancelled:cancelled];
  if (!serviceMatch(reg, info))
    return nil;
  NSDictionary *result = [[GenerationRequest new] request:reg prompt:prompt cancelled:cancelled];
  if (![result[@"data"] isKindOfClass:NSDictionary.class])
    return nil;
  id text = result[@"data"][@"text"];
  return [text isKindOfClass:NSString.class] ? text : nil;
}
