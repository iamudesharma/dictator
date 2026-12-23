import Cocoa

// The session identity prevents late AX completions from entering a new clip.
final class TypingSession {
  let storage = NSMutableDictionary()
  init(model: String = "moonshine") {
    let id = Array(model.utf8)
    let lang = Array((prefs.string(forKey: "language") ?? "en").utf8)
    storage["numbers"] = aura_numbers(id, id.count, lang, lang.count, prefs.bool(forKey: "numbers"))
  }
  func submit(_ original: String, app: App, elapsed: Int? = nil) {
    guard app.typing === self else { return }
    let input = Array(original.utf8)
    withExtendedLifetime(storage) {
      aura_submit(handle(app), handle(storage), input, input.count, Int64(elapsed ?? -1))
    }
  }
}

extension App {
  @objc(bloodRevision:) func revision(_ text: String) { viewer("Revised transcript", text, nil) }
  @objc(bloodAppendLocal:) func appendLocal(_ text: String) {
    if let view = localEditor { view.insertText(text, replacementRange: view.selectedRange()) }
  }
  @objc(bloodSendLive:final:) func sendLive(_ suffix: String, final: Bool) {
    guard let session = typing else { return }
    ax.call(
      "insertText",
      [
        "text": suffix, "explicitPaste": false,
        "terminalPaste": enabled("terminal"), "restoreClipboard": enabled("restore"),
      ]
    ) { result in
      guard self.typing === session else { return }
      withExtendedLifetime(session.storage) {
        aura_ack(handle(self), handle(session.storage), final, result is Problem)
      }
    }
  }
}
