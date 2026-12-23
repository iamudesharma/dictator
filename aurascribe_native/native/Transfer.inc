// One serial NSURLSession delegate owns each partial file, including cancellation.
@interface Transfer : NSObject <NSURLSessionDataDelegate> {
@public
  NSString *path, *digest;
  uint64_t size, have;
  NSFileHandle *output;
  void (^done)(NSURLSessionTask *, BOOL);
  void (^progress)(NSURLSessionTask *, int);
  int percent;
}
@end
@implementation Transfer
- (BOOL)begin:(NSHTTPURLResponse *)response {
  NSString *range = [response valueForHTTPHeaderField:@"Content-Range"] ?: @"";
  unsigned mode = aura_range((unsigned)response.statusCode, have, size, BYTES(range));
  if (!mode || !EQ(path, path.stringByResolvingSymlinksInPath))
    return NO;
  if (mode == 1)
    have = 0;
  if (response.expectedContentLength >= 0 &&
      (uint64_t)response.expectedContentLength != size - have)
    return NO;
  if (!have && ![[NSData data] writeToFile:path atomically:YES])
    return NO;
  output = [NSFileHandle fileHandleForWritingAtPath:path];
  uint64_t actual = 0;
  return output && [output seekToEndReturningOffset:&actual error:nil] && actual == have;
}
- (void)URLSession:(NSURLSession *)session
              dataTask:(NSURLSessionDataTask *)task
    didReceiveResponse:(NSURLResponse *)response
     completionHandler:(void (^)(NSURLSessionResponseDisposition))reply {
  reply([self begin:(NSHTTPURLResponse *)response] ? NSURLSessionResponseAllow
                                                   : NSURLSessionResponseCancel);
}
- (void)URLSession:(NSURLSession *)session
          dataTask:(NSURLSessionDataTask *)task
    didReceiveData:(NSData *)bytes {
  if (![self append:bytes]) {
    [task cancel];
    return;
  }
  int p = (int)(have * 100 / size);
  if (progress && p > percent) {
    percent = p;
    progress(task, p);
  }
}
- (BOOL)append:(NSData *)bytes {
  if (!output || bytes.length > size - have || ![output writeData:bytes error:nil])
    return NO;
  have += bytes.length;
  return YES;
}
- (BOOL)verify {
  [output closeFile];
  output = nil;
  if (have != size)
    return NO;
  if (EQ(sha(path), digest))
    return YES;
  [FM removeItemAtPath:path error:nil];
  return NO;
}
- (void)URLSession:(NSURLSession *)session
                    task:(NSURLSessionTask *)task
    didCompleteWithError:(NSError *)err {
  BOOL ok = [self verify] && !err;
  if (done)
    done(task, ok);
  done = nil;
  progress = nil;
}
- (void)URLSession:(NSURLSession *)session
                          task:(NSURLSessionTask *)t
    willPerformHTTPRedirection:(NSHTTPURLResponse *)response
                    newRequest:(NSURLRequest *)r
             completionHandler:(void (^)(NSURLRequest *))reply {
  NSMutableURLRequest *q = r.mutableCopy;
  if (!EQ(q.URL.host, @"huggingface.co"))
    [q setValue:nil forHTTPHeaderField:@"Authorization"];
  if (have)
    [q setValue:[NSString stringWithFormat:@"bytes=%llu-", have] forHTTPHeaderField:@"Range"];
  reply(EQ(q.URL.scheme, @"https") ? q : nil);
}
@end
