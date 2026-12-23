import Cocoa

struct Request {
  let method: String
  let arguments: Any?
}
typealias Reply = (Any?) -> Void
struct Problem: LocalizedError {
  let code: String
  let message: String?
  let details: Any?
  var errorDescription: String? { message ?? code }
}
protocol NativeService {
  func handle(_ call: Request, result: @escaping Reply)
}
extension NativeService {
  func call(_ method: String, _ args: Any? = nil, done: @escaping Reply = { _ in }) {
    handle(Request(method: method, arguments: args), result: done)
  }
}
func failure(_ message: String) -> NSError {
  NSError(domain: "AuraBlood", code: 1, userInfo: [NSLocalizedDescriptionKey: message])
}
