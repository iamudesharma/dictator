import Carbon
import Cocoa

extension App {
  @objc func migrate() {
    let choice = aura_import_dialog()
    guard choice > 0 else { return }
    guard let old = UserDefaults.standard.persistentDomain(forName: "com.aurascribe.voiceToText")
    else {
      report("No Flutter preferences available.")
      return
    }
    do {
      var source = old
      if let keyboard = old["flutter.keyboard_models"] as? String {
        source["keyboard"] = try JSONDecoder().decode(
          [String: String].self, from: Data(keyboard.utf8))
      }
      let folder = Store.shared.appendingPathComponent("output")
      let commands = folder.appendingPathComponent("commands.json")
      if files.fileExists(atPath: commands.path) {
        source["commands"] = try JSONDecoder().decode(
          [[String: String]].self, from: Data(contentsOf: commands))
      }
      let profiles = folder.appendingPathComponent("pipelines.json")
      if files.fileExists(atPath: profiles.path) {
        struct Profile: Codable {
          let application: String
          let steps: [[String: String]]
          let includeDefault: Bool?
        }
        let rows = try JSONDecoder().decode([Profile].self, from: Data(contentsOf: profiles))
        source["pipelines"] = try JSONSerialization.jsonObject(with: JSONEncoder().encode(rows))
      }
      let input = source as NSDictionary
      let output = NSMutableDictionary()
      let available = availableModels as NSArray
      guard
        withExtendedLifetime(
          (input, available), { aura_import_data(handle(input), handle(output), handle(available)) }
        )
      else {
        throw failure("Check command and output files. No preferences copied.")
      }
      var history: NSArray?
      if choice == 2 {
        let url = Store.shared.appendingPathComponent("history/dictations.json")
        if files.fileExists(atPath: url.path) {
          history =
            try JSONDecoder().decode([[String: String]].self, from: Data(contentsOf: url))
            as NSArray
        }
      }
      for (key, value) in output { if let name = key as? String { prefs.set(value, forKey: name) } }
      if let history {
        withExtendedLifetime(history) { aura_merge_history(handle(self), handle(history)) }
      }
    } catch {
      report(error.localizedDescription)
      return
    }
    window?.close()
    window = nil
    settings()
  }
  var availableModels: [String] {
    (Model.catalog + Model.imports).filter(\.installed).map(\.id)
      + Model.speechIDs.filter { Model.ready($0) }
  }
  @objc func keyboardModel() {
    ax.call("currentKeyboardSource") { result in
      guard let input = result as? String, !input.isEmpty else { return }
      let key = "modelFor." + input
      let values = ["Use default"] + self.availableModels
      if let i = self.pick(
        "Speech model for this input source", input, values,
        values.firstIndex(of: prefs.string(forKey: key) ?? "") ?? 0)
      {
        prefs.set(i == 0 ? nil : values[i], forKey: key)
      }
    }
  }
  func pick(_ name: String, _ info: String, _ values: [String], _ index: Int) -> Int? {
    let title = name as NSString
    let detail = info as NSString
    let list = values as NSArray
    let i = withExtendedLifetime((title, detail, list)) {
      Int(aura_picker(handle(title), handle(detail), handle(list), Int64(index)))
    }
    return values.indices.contains(i) ? i : nil
  }
  @objc func assignShortcut() {
    let selected = NSMutableArray()
    let current = chords.names as NSArray
    guard withExtendedLifetime(current, { aura_shortcuts(handle(current), handle(selected)) }),
      let values = selected as? [String]
    else { return }
    do { try chords.register(values) } catch { report(error.localizedDescription) }
  }
  func chord(_ i: Int) { aura_chord(handle(self), UInt32(clamping: i), state) }
}

final class Chords {
  private var bindings = [UInt32: EventHotKeyRef]()
  private var registered = [UInt32: Int]()
  private var handler: EventHandlerRef?
  var invoke: ((Int) -> Void)?
  var names = Array(repeating: ["⌃⌥", "Off"], count: 5).flatMap { $0 }
  func install() throws {
    var type = EventTypeSpec(
      eventClass: OSType(kEventClassKeyboard), eventKind: UInt32(kEventHotKeyPressed))
    let status = InstallEventHandler(
      GetApplicationEventTarget(),
      { _, event, context in
        guard let context, let event else { return OSStatus(eventNotHandledErr) }
        var key = EventHotKeyID()
        guard
          GetEventParameter(
            event, EventParamName(kEventParamDirectObject), EventParamType(typeEventHotKeyID), nil,
            MemoryLayout<EventHotKeyID>.size, nil, &key) == noErr, key.signature == 0x4155_424C,
          key.id != 0
        else { return OSStatus(eventNotHandledErr) }
        let chords = Unmanaged<Chords>.fromOpaque(context).takeUnretainedValue()
        if let i = chords.registered[key.id] {
          chords.invoke?(i)
        }
        return noErr
      }, 1, &type, Unmanaged.passUnretained(self).toOpaque(), &handler)
    guard status == noErr else { throw failure("Global shortcut handler failed.") }
    if let list = prefs.stringArray(forKey: "chords") {
      try register(list.count == 5 ? list.flatMap { ["⌃⌥", $0] } : list)
    }
  }
  func register(_ proposed: [String]) throws {
    guard proposed.count == 10 else { throw failure("Invalid shortcut list.") }
    var next = [UInt32: Int]()
    for i in 0..<5 where proposed[2 * i + 1] != "Off" {
      let bytes = Array((proposed[2 * i] + ":" + proposed[2 * i + 1]).utf8)
      let id = aura_shortcut(bytes, bytes.count)
      guard id != 0, next[id] == nil else {
        throw failure("Choose a unique shortcut for each action.")
      }
      next[id] = i
    }
    var fresh = [UInt32: EventHotKeyRef]()
    for id in next.keys where bindings[id] == nil {
      var ref: EventHotKeyRef?
      guard
        RegisterEventHotKey(
          id & 255, id >> 8,
          EventHotKeyID(signature: 0x4155_424C, id: id), GetApplicationEventTarget(), 0,
          &ref) == noErr, let ref
      else {
        for key in fresh.values { UnregisterEventHotKey(key) }
        throw failure("Shortcut unavailable. Previous bindings kept.")
      }
      fresh[id] = ref
    }
    for (id, ref) in bindings where next[id] == nil {
      UnregisterEventHotKey(ref)
      bindings[id] = nil
    }
    registered = next
    bindings.merge(fresh) { _, new in new }
    names = proposed
    prefs.set(names, forKey: "chords")
  }
  deinit {
    for key in bindings.values { UnregisterEventHotKey(key) }
    if let handler { RemoveEventHandler(handler) }
  }
}
