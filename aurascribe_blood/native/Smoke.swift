import Cocoa

extension App {
  // Drive real AppKit modal sessions with ephemeral state. No preference,
  // Keychain, pasteboard, microphone or global shortcut mutation.
  func smokeDialogs() {
    func answer(_ response: Int = 1000) {
      let timer = Timer(timeInterval: 0.08, repeats: false) { _ in
        guard NSApp.modalWindow != nil else { exit(4) }
        NSApp.stopModal(withCode: NSApplication.ModalResponse(rawValue: response))
      }
      RunLoop.main.add(timer, forMode: .modalPanel)
    }
    answer()
    guard pick("Test", "", ["One", "Two"], 1) == 1 else { exit(5) }
    let selection = NSMutableArray()
    let sample = ["⌃⌥", "A", "⌥", "Off", "⌃⇧", "Q", "⌘", "F12", "⌥⇧⌘", "Forward Delete"] as NSArray
    answer()
    guard withExtendedLifetime(sample, { aura_shortcuts(handle(sample), handle(selection)) }),
      selection.isEqual(sample)
    else { exit(6) }
    let source = Array("Test => Shorten".utf8)
    selection.removeAllObjects()
    let last = "Keep original" as NSString
    answer()
    guard
      withExtendedLifetime(
        last, { aura_command(source, source.count, handle(last), handle(selection)) }) == 4,
      selection.firstObject as? String == "Keep original"
    else { exit(7) }
    answer(1001)
    guard aura_import_dialog() == 0 else { exit(8) }
    answer(1001)
    aura_credentials(handle(self))
    answer(1004)
    let setup = Array("guide".utf8)
    aura_click(handle(self), setup, setup.count, 0)
    answer(1001)
    let insertTest = Array("testInsert".utf8)
    aura_click(handle(self), insertTest, insertTest.count, 0)
    guard state == 0 else { exit(12) }
    answer(1002)
    guard aura_notes_action(handle(self), true) == 0 else { exit(13) }
    let asset = "AuraScribe-Blood-test.dmg" as NSString
    answer(1001)
    guard withExtendedLifetime(asset, { aura_offer(handle(self), true, handle(asset)) }) == 0
    else { exit(14) }
    if flag("meetingMic") || flag("system") {
      answer(1001)
      guard !aura_meeting(handle(self)) else { exit(15) }
    }
    answer()
    viewer("Test notes", "Sample text", nil)
    practice()
    let session = TypingSession()
    localTarget = true
    typing = session
    session.submit("café noir", app: self)
    session.submit("café blanc", app: self)
    guard editor?.string == "café" else { exit(9) }
    session.submit("café blanc", app: self, elapsed: 1)
    guard editor?.string == "café blanc", typing == nil else { exit(10) }
    print("Blood dialogs and append-only live editor OK")
  }
}
