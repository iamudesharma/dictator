// Opt-in foreground service. No listener in the menu app, no discovery file,
// no filesystem path or shell arguments accepted over the socket.
#import <sys/socket.h>
#import <netinet/in.h>
#import <fcntl.h>
static void respond(int fd, int status, NSDictionary *body) {
  NSData *data = [jsonText(body ?: @{
    @"status" : @(status)
  }) dataUsingEncoding:NSUTF8StringEncoding];
  NSString *head = [NSString
      stringWithFormat:@"HTTP/1.1 %d %@\r\nContent-Type: application/json\r\nContent-Length: "
                       @"%lu\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
                       status, status == 200 ? @"OK" : @"Error", data.length];
  NSMutableData *packet = [[head dataUsingEncoding:NSUTF8StringEncoding] mutableCopy];
  [packet appendData:data];
  NSUInteger sent = 0;
  while (sent < packet.length) {
    ssize_t n = send(fd, (const uint8_t *)packet.bytes + sent, packet.length - sent, 0);
    if (n <= 0)
      break;
    sent += n;
  }
}
static void apiClient(int fd, NSString *secret, NSString *model) {
  int yes = 1;
  struct timeval timeout = {5, 0};
  setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof yes);
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
  setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout);
  double until = NOW + 12;
  NSMutableData *request = [NSMutableData data];
  NSData *separator = [@"\r\n\r\n" dataUsingEncoding:NSASCIIStringEncoding];
  NSRange end;
  uint8_t buffer[8192];
  do {
    if (NOW > until || request.length > 8192) {
      respond(fd, 400, nil);
      return;
    }
    ssize_t n = recv(fd, buffer, sizeof buffer, 0);
    if (n <= 0)
      return;
    [request appendBytes:buffer length:n];
    end = [request rangeOfData:separator options:0 range:NSMakeRange(0, request.length)];
  } while (end.location == NSNotFound);
  int64_t length = aura_api_request(request.bytes, end.location, BYTES(secret));
  if (length < 0) {
    respond(fd, (int)-length, nil);
    return;
  }
  [request replaceBytesInRange:NSMakeRange(0, NSMaxRange(end)) withBytes:NULL length:0];
  while (request.length < length) {
    if (NOW > until)
      return;
    ssize_t n = recv(fd, buffer, MIN(sizeof buffer, length - request.length), 0);
    if (n <= 0)
      return;
    [request appendBytes:buffer length:n];
  }
  if (request.length != length || !aura_api_wave(request.bytes, request.length)) {
    respond(fd, 415, nil);
    return;
  }
  NSString *path = temp(@"wav");
  Engine *engine = [Engine new];
  engine->key = model;
  engine->prefs = @{@"language" : VAL(language), @"idle" : @"Per clip", @"hints" : VAL(hints)};
  NSString *text = [request writeToFile:path atomically:YES] ? [engine decode:path] : nil;
  clean(path);
  if (!text) {
    respond(fd, 422, nil);
    return;
  }
  respond(
      fd, 200,
      @{@"transcript" : text,
        @"durationMs" : @((length - 44) / 32),
        @"model" : model});
}
static int serve(NSString *model) {
  if (![installed() containsObject:model])
    return 66;
  NSString *secret = [NSUUID.UUID.UUIDString stringByAppendingString:NSUUID.UUID.UUIDString];
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0)
    return 71;
  fcntl(fd, F_SETFD, FD_CLOEXEC);
  struct sockaddr_in addr = {
      .sin_len = sizeof addr, .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
  socklen_t size = sizeof addr;
  if (bind(fd, (struct sockaddr *)&addr, size) ||
      getsockname(fd, (struct sockaddr *)&addr, &size) || listen(fd, 4)) {
    close(fd);
    return 71;
  }
  puts(jsonText(
           @{@"port" : @(ntohs(addr.sin_port)),
             @"token" : secret,
             @"model" : model})
           .UTF8String);
  fflush(stdout);
  while (YES)
    @autoreleasepool {
      int client = accept(fd, NULL, NULL);
      if (client < 0) {
        if (errno == EINTR)
          continue;
        break;
      }
      fcntl(client, F_SETFD, FD_CLOEXEC);
      apiClient(client, secret, model);
      close(client);
    }
  close(fd);
  return 71;
}
