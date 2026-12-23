import AVFoundation
import Cocoa

// Non-owning addresses are valid only for synchronous main-thread calls.
func handle(_ value: AnyObject) -> UInt64 {
  UInt64(UInt(bitPattern: Unmanaged.passUnretained(value).toOpaque()))
}
extension App: NSTextViewDelegate, NSWindowDelegate {
  func makeWindow(_ practice: Bool) -> NSWindow {
    let address = aura_window(practice)
    let w = Unmanaged<NSWindow>.fromOpaque(UnsafeRawPointer(bitPattern: UInt(address))!)
      .takeUnretainedValue()
    w.delegate = self
    return w
  }
  func windowWillClose(_ n: Notification) {
    if let w = n.object as? NSWindow, w === window { window = nil }
  }
  @objc func redraw() { if window?.isVisible == true { drawPage(page) } }
  func drawPage(_ page: UInt32) {
    guard let root = window?.contentView, page < 12 else { return }
    self.page = page
    root.subviews.forEach { $0.removeFromSuperview() }
    aura_render(handle(root), handle(self), page)
  }
  @objc func settings() {
    if window == nil { window = makeWindow(false) }
    drawPage(page)
    NSApp.activate(ignoringOtherApps: true)
    window?.makeKeyAndOrderFront(nil)
  }
  @objc func practice() {
    if editorWindow == nil {
      let w = makeWindow(true)
      editorWindow = w
      aura_render(handle(w.contentView!), handle(self), 12)
      w.makeFirstResponder(editor)
    }
    NSApp.activate(ignoringOtherApps: true)
    editorWindow?.makeKeyAndOrderFront(nil)
  }
  @objc(bloodBind:as:) func bind(_ object: NSView, as key: String) {
    switch key {
    case "filterLevel": filterLabel = object as? NSTextField
    case "record": recordButton = object as! NSButton
    case "result": resultLabel = object as! NSTextField
    case "practice": editor = object as? NSTextView
    default: break
    }
  }
  @objc(bloodFlag:) func flag(_ key: String) -> Bool {
    switch key {
    case "textModel": return Model.ready("grammar") || Model.ready("gemma")
    case "trusted": return AXIsProcessTrusted()
    case "front": return NSApp.isActive
    case "snapshot": return useSnapshots
    case "silence": return enabled(key)
    case "visible":
      return window?.isVisible == true || editorWindow?.isVisible == true
        || NSApp.modalWindow != nil
    case "busy": return busy
    case "screenAllowed": return CGPreflightScreenCaptureAccess()
    case "permission": return AVCaptureDevice.authorizationStatus(for: .audio) == .authorized
    case "editorKey": return editorWindow?.isKeyWindow == true
    case "local": return localTarget
    case "localRecording": return localTarget && state == 1
    case "meeting": return meeting != nil
    case "filtering": return filtering
    case "last": return last != nil
    case "download": return download != nil
    case "checking": return checking
    case "typing": return typing != nil
    case "worker": return worker != nil
    case "login":
      var enabled = false
      ax.call("launchAtLogin") { enabled = $0 as? Bool == true }
      return enabled
    default: return prefs.bool(forKey: key)
    }
  }
  @objc(bloodValue:) func valueForUI(_ key: String) -> String {
    switch key {
    case "sampleModel": return testQueue.first ?? model
    case "recovery": return last ?? ""
    case "currentModel": return currentModel.isEmpty ? model : currentModel
    case "threshold", "limit", "pause": return setting(key)
    case "heading": return "AuraScribe Blood  ·  " + binding
    case "status": return message
    case "modelTitle": return "Speech model · " + model
    case "binding": return binding
    case "practice": return ""
    case "draft": return draft
    case "entries":
      return historyText()
    case "inventory": return (["Selected: " + model, ""] + availableModels).joined(separator: "\n")
    case "storage":
      return "Blood data\n" + Store.root.path + "\n\nShared weights\n"
        + Store.shared.appendingPathComponent("models").path
    case "runtime":
      return
        "\(message)\nModel: \(model)\nAccessibility: \(AXIsProcessTrusted())\nWorker active: \(worker != nil)"
    default: return prefs.string(forKey: key) ?? ""
    }
  }
  func textDidChange(_ n: Notification) {
    guard let field = n.object as? NSTextView, let key = field.identifier?.rawValue else { return }
    if key == "draft" { draft = field.string }
    if ["rules", "hints", "commands", "profiles"].contains(key) {
      preference(key, field.string as NSString)
    }
  }
  @objc func bloodClick(_ sender: AnyObject) {
    let key =
      (sender as? NSControl)?.identifier?.rawValue ?? (sender as? NSMenuItem)?.identifier?.rawValue
      ?? ""
    let input = Array(key.utf8)
    aura_click(handle(self), input, input.count, UInt32(clamping: (sender as? NSButton)?.tag ?? 0))
  }
  @objc(bloodPage:) func openPage(_ value: UInt32) {
    page = value
    settings()
  }
  @objc(bloodInvoke:) func invoke(_ key: String) {
    // Blood supplies a closed set of controller actions, never external text.
    switch key {
    case "models":
      guard download == nil else { return }
      modelMenu().popUp(positioning: nil, at: NSEvent.mouseLocation, in: nil)
    case "benchmarks": NSWorkspace.shared.open(Store.root.appendingPathComponent("reports"))
    case "modelFiles": NSWorkspace.shared.open(Store.root.appendingPathComponent("models"))
    case "meetingFiles": NSWorkspace.shared.open(Store.root.appendingPathComponent("meetings"))
    case "captureFiles": NSWorkspace.shared.open(Store.root.appendingPathComponent("captures"))
    case "screenPermission": capture.call("requestScreenAccess")
    case "previewIndicator":
      show("recording")
      DispatchQueue.main.asyncAfter(deadline: .now() + 2) {
        if self.state == 0 { self.ax.call("hideDictationIndicator") }
      }
    case "reprocess":
      let picker = NSOpenPanel()
      picker.canChooseDirectories = true
      picker.canChooseFiles = false
      let parent = Store.root.appendingPathComponent("meetings")
      picker.directoryURL = parent
      if picker.runModal() == .OK, let url = picker.url,
        url.resolvingSymlinksInPath().deletingLastPathComponent().path == parent.path, !busy
      {
        processMeeting(url)
      }
    default:
      let action = NSSelectorFromString(key)
      if responds(to: action) { perform(action) }
    }
  }
}

extension App {
  @objc(bloodDelay:seconds:) func delayTest(_ text: NSString, seconds: Double) {
    NSApp.hide(nil)
    DispatchQueue.main.asyncAfter(deadline: .now() + seconds) {
      withExtendedLifetime(text) { aura_test_target(handle(self), handle(text)) }
    }
  }
  @objc(bloodTestPaste:) func testPaste(_ text: NSString) {
    ax.call(
      "insertText",
      ["text": text, "terminalPaste": enabled("terminal"), "restoreClipboard": enabled("restore")]
    ) { result in
      NSApp.unhide(nil)
      withExtendedLifetime(text) { aura_test_sent(handle(self), handle(text), result is Problem) }
    }
  }
}
