import AVFoundation
import Cocoa
import UniformTypeIdentifiers

extension App {
  func menuNeedsUpdate(_ menu: NSMenu) {
    guard menu === status.menu else { return }
    menu.removeAllItems()
    menu.autoenablesItems = false
    let models = modelMenu()
    aura_menu(handle(menu), handle(self), handle(models), state)
  }
  func modelMenu() -> NSMenu {
    let models = NSMenu()
    models.autoenablesItems = false
    func option(_ id: String, _ title: String, _ available: Bool) {
      let a = Array(id.utf8)
      let b = Array(title.utf8)
      aura_model_item(handle(models), handle(self), a, a.count, b, b.count, available, id == model)
    }
    for id in Model.speechIDs {
      if let m = Model.weights[id]?.first { option(id, m.name, Model.ready(id)) }
    }
    for m in Model.imports where m.installed { option(m.id, m.name, true) }
    option("", "", true)
    for m in Model.catalog { option(m.id, m.name, m.installed) }
    return models
  }
  @objc func quit() { NSApp.terminate(nil) }
  @objc func copyLast() {
    guard let last else { return }
    NSPasteboard.general.clearContents()
    NSPasteboard.general.setString(last, forType: .string)
  }
  @objc func reveal() { NSWorkspace.shared.open(Store.root) }
  @objc func selectModel(_ sender: NSMenuItem) {
    guard let id = sender.representedObject as? String, !busy, download == nil else { return }
    select(id)
  }
  @objc func cancelDownload() { download?.cancel() }
  @objc func benchmark() {
    ax.call("chooseBenchmarkAudio") { result in
      guard let path = result as? String, !self.busy else { return }
      do {
        let file = try FileHandle(forReadingFrom: URL(fileURLWithPath: path))
        defer { try? file.close() }
        let header = Array(try file.read(upToCount: 12) ?? Data())
        let size = try file.seekToEnd()
        guard aura_benchmark_input(header, header.count, size) else {
          throw failure("Choose a short PCM WAV up to 8 MB.")
        }
        self.benchmarkBytes = size
        self.advance(4)
        self.transcribe(URL(fileURLWithPath: path), dictation: false)
      } catch { self.report(error.localizedDescription) }
    }
  }
  @objc func permission() { ax.call("requestPermission") }
  @objc func toggle(_ sender: NSButton) {
    guard let key = sender.identifier?.rawValue else { return }
    preference(key, NSNumber(value: sender.state == .on))
  }
  @objc(bloodLogin:) func setLogin(_ enabled: NSNumber) {
    ax.call("setLaunchAtLogin", enabled.boolValue) { r in
      if let problem = r as? Problem {
        self.report(problem.localizedDescription)
        self.drawPage(self.page)
      }
    }
  }
  func preference(_ key: String, _ value: AnyObject) {
    let bytes = Array(key.utf8)
    withExtendedLifetime(value) { aura_preference(handle(self), bytes, bytes.count, handle(value)) }
  }
  @objc func releaseWorker() { WarmWorker.shared.release() }
  @objc func preloadWorker() { if model == "moonshine" { WarmWorker.shared.preload() } }
  @objc func choose(_ sender: NSPopUpButton) {
    guard let key = sender.identifier?.rawValue, let title = sender.titleOfSelectedItem else {
      return
    }
    preference(key, title as NSString)
  }
  func viewer(_ title: String, _ text: String, _ save: URL?) {
    NSApp.activate(ignoringOtherApps: true)
    let bridge = NotesBridge(text, self)
    let heading = title as NSString
    let accepted = withExtendedLifetime((bridge, heading)) {
      aura_viewer(handle(bridge), handle(heading), save != nil)
    }
    if let target = notesTarget, target === bridge.field { cancel() }
    if accepted, let save, let value = bridge.field?.string {
      do { try value.write(to: save, atomically: true, encoding: .utf8) } catch {
        report(error.localizedDescription)
      }
    }
  }
}

private final class NotesBridge: NSObject {
  let text: String
  var field: NSTextView?
  unowned let app: App
  init(_ text: String, _ app: App) {
    self.text = text
    self.app = app
  }
  @objc func bloodClick(_ sender: NSButton) {
    guard !app.busy || app.notesTarget === field else { return }
    app.notesTarget = field
    app.bloodClick(sender)
    if !app.busy { app.notesTarget = nil }
  }
  @objc(bloodValue:) func read(_ key: String) -> String { text }
  @objc(bloodBind:as:) func bind(_ view: NSView, as key: String) { field = view as? NSTextView }
}

final class BloodDialog {
  var messageText = "", informativeText = ""
  var accessoryView: NSView?
  private var labels = [String]()
  func addButton(withTitle title: String) { labels.append(title) }
  func runModal() -> NSApplication.ModalResponse {
    let heading = messageText as NSString
    let detail = informativeText as NSString
    let buttons = Array((labels.isEmpty ? "OK" : labels.joined(separator: "|")).utf8)
    return withExtendedLifetime((self, heading, detail)) {
      NSApplication.ModalResponse(
        rawValue: Int(
          aura_dialog(
            handle(heading), handle(detail), accessoryView.map(handle) ?? 0, buttons, buttons.count)
        ))
    }
  }
}
