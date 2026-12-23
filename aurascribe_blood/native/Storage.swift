import Cocoa

extension App {
  @objc func expireMeetings() {
    let input = Array((prefs.string(forKey: "retention") ?? "").utf8)
    guard aura_retire(input, input.count, UInt64.max) else { return }
    let parent = Store.root.appendingPathComponent("meetings")
    do {
      for item in try files.contentsOfDirectory(at: parent, includingPropertiesForKeys: nil) {
        guard UUID(uuidString: item.lastPathComponent) != nil, item.path != meeting?.path,
          item.resolvingSymlinksInPath().path == item.path,
          files.fileExists(atPath: item.appendingPathComponent("tracks.json").path),
          let date = try item.resourceValues(forKeys: [.contentModificationDateKey])
            .contentModificationDate,
          aura_retire(input, input.count, UInt64(max(0, -date.timeIntervalSinceNow)))
        else { continue }
        try files.trashItem(at: item, resultingItemURL: nil)
      }
    } catch { notice(error.localizedDescription) }
  }
  @objc func clearModels() {
    do {
      let dir = Store.root.appendingPathComponent("models")
      guard dir.resolvingSymlinksInPath().path == dir.path else {
        throw failure("Linked models directory.")
      }
      WarmWorker.shared.shutdown()
      try files.trashItem(at: dir, resultingItemURL: nil)
      try Store.prepare()
      drawPage(page)
    } catch { report(error.localizedDescription) }
  }
  func recordBenchmark(_ model: String, _ ms: Int, _ text: String) throws {
    let url = Store.root.appendingPathComponent("reports/benchmarks.jsonl")
    var usage = rusage()
    getrusage(RUSAGE_SELF, &usage)
    var info = mach_task_basic_info()
    var count = mach_msg_type_number_t(
      MemoryLayout.size(ofValue: info) / MemoryLayout<integer_t>.stride)
    let result = withUnsafeMutablePointer(to: &info) { ptr in
      ptr.withMemoryRebound(to: integer_t.self, capacity: Int(count)) {
        task_info(mach_task_self_, task_flavor_t(MACH_TASK_BASIC_INFO), $0, &count)
      }
    }
    var record: [String: Any] = [
      "model": model, "elapsedMs": ms, "characters": text.count, "time": timestamp(),
      "sampleBytes": benchmarkBytes, "processPeakRssBytes": usage.ru_maxrss,
      "memoryScope": "App only, excluding workers",
      "timingScope": "Includes worker startup and model loading",
    ]
    if result == KERN_SUCCESS { record["processRssBytes"] = info.resident_size }
    if prefs.bool(forKey: "benchmarkText") { record["transcript"] = text }
    var data = try JSONSerialization.data(withJSONObject: record)
    data.append(10)
    if !files.fileExists(atPath: url.path) {
      try data.write(to: url, options: .atomic)
      return
    }
    let out = try FileHandle(forWritingTo: url)
    defer { try? out.close() }
    try out.seekToEnd()
    try out.write(contentsOf: data)
  }
}

extension App {
  @objc func exportCommands() {
    let panel = NSSavePanel()
    panel.directoryURL = Store.root
    panel.nameFieldStringValue = "commands.txt"
    guard panel.runModal() == .OK, let url = panel.url else { return }
    do {
      try valueForUI("commands").write(to: url, atomically: true, encoding: .utf8)
      NSWorkspace.shared.activateFileViewerSelecting([url])
    } catch { report(error.localizedDescription) }
  }
  @objc func reloadCommands() {
    let panel = NSOpenPanel()
    panel.directoryURL = Store.root
    panel.prompt = "Replace commands"
    guard panel.runModal() == .OK, let url = panel.url else { return }
    do {
      guard let size = try url.resourceValues(forKeys: [.fileSizeKey]).fileSize, size < 1_048_576
      else { throw failure("Choose a text file under 1 MB.") }
      let text = try String(contentsOf: url, encoding: .utf8)
      let bytes = Array(text.utf8)
      var buffer = [UInt8](repeating: 0, count: 1024)
      let len = aura_validate(bytes, bytes.count, true, &buffer, 1024)
      let status = String(decoding: buffer.prefix(Int(len)), as: UTF8.self)
      guard status == "OK" else { throw failure(status) }
      preference("commands", text as NSString)
      drawPage(page)
    } catch { report(error.localizedDescription) }
  }
}

extension App {
  @objc(bloodDate) func timestamp() -> String { ISO8601DateFormatter().string(from: Date()) }
  @objc(bloodHistory) func historyRows() -> NSArray? {
    let path = Store.root.appendingPathComponent("history.json")
    guard files.fileExists(atPath: path.path) else { return [] }
    guard let data = try? Data(contentsOf: path) else { return nil }
    if let rows = try? JSONDecoder().decode([[String: String]].self, from: data) {
      return rows as NSArray
    }
    return (try? JSONDecoder().decode([String].self, from: data))?.map { ["text": $0] } as NSArray?
  }
  @objc(bloodSaveHistory:) func saveHistory(_ rows: NSArray) {
    do {
      try JSONSerialization.data(withJSONObject: rows).write(
        to: Store.root.appendingPathComponent("history.json"), options: .atomic)
    } catch { setStatus(error.localizedDescription) }
  }
  func historyText() -> String {
    guard let rows = historyRows() as? [[String: String]] else {
      return "History could not be read."
    }
    return rows.map { row in
      [row["date"], row["model"], row["text"]].compactMap { $0 }.joined(separator: "  ")
    }.joined(separator: "\n\n")
  }
}

extension App {
  @objc func trashMeeting() {
    let picker = NSOpenPanel()
    let parent = Store.root.appendingPathComponent("meetings")
    picker.canChooseDirectories = true
    picker.canChooseFiles = false
    picker.directoryURL = parent
    picker.prompt = "Move to Trash"
    guard picker.runModal() == .OK, let url = picker.url, !busy,
      UUID(uuidString: url.lastPathComponent) != nil,
      url.resolvingSymlinksInPath().deletingLastPathComponent().path == parent.path
    else { return }
    do { try files.trashItem(at: url, resultingItemURL: nil) } catch {
      report(error.localizedDescription)
    }
  }
  @objc func meetingNotes() {
    let picker = NSOpenPanel()
    let parent = Store.root.appendingPathComponent("meetings")
    picker.directoryURL = parent
    guard picker.runModal() == .OK, let url = picker.url, !busy else { return }
    let folder = url.deletingLastPathComponent()
    guard folder.deletingLastPathComponent().path == parent.path,
      UUID(uuidString: folder.lastPathComponent) != nil,
      url.resolvingSymlinksInPath().path == url.path, url.pathExtension == "md"
    else {
      report("Choose a Blood meeting Markdown file.")
      return
    }
    do {
      let data = try String(contentsOf: url, encoding: .utf8)
      switch aura_notes_action(handle(self), url.lastPathComponent.hasSuffix("transcript.md")) {
      case 1: break
      case 2:
        processMeeting(folder, transcript: data)
        return
      default: return
      }
      let dest = folder.appendingPathComponent(
        url.lastPathComponent.replacingOccurrences(of: "transcript.md", with: "notes.md"))
      let contents = (try? String(contentsOf: dest, encoding: .utf8)) ?? data
      viewer("Meeting notes", contents, dest)
    } catch { report(error.localizedDescription) }
  }
}
