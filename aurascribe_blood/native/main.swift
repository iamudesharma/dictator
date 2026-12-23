import Cocoa

func run() throws {
  try Store.prepare()
  let args = CommandLine.arguments
  if args.count == 4 && args[1] == "--benchmark" {
    let start = ProcessInfo.processInfo.systemUptime
    let text = try Decoder().decode(URL(fileURLWithPath: args[3]), id: args[2])
    let result = try transform(text, "", rules: "", numbers: true)
    let report: [String: Any] = [
      "characters": result.count, "seconds": ProcessInfo.processInfo.systemUptime - start,
    ]
    print(String(decoding: try JSONSerialization.data(withJSONObject: report), as: UTF8.self))
    return
  }
  if args.count == 3 && args[1] == "--fetch-model" {
    guard let group = Model.weights[args[2]] else { throw failure("Unknown catalog ID.") }
    Task.detached {
      do {
        for row in group { try await row.download() }
        guard Model.ready(args[2]) else { throw failure("Missing model files.") }
        print("Verified local model: " + args[2])
        exit(0)
      } catch {
        fputs(error.localizedDescription + "\n", stderr)
        exit(1)
      }
    }
    dispatchMain()
  }
  if args.contains("--meeting-test") {
    let folder = Store.temp("meeting")
    try files.createDirectory(at: folder, withIntermediateDirectories: false)
    defer { try? files.removeItem(at: folder) }
    for track in ["microphone", "system"] {
      try files.copyItem(
        at: Store.shared.appendingPathComponent("benchmarks/memory/fixture.wav"),
        to: folder.appendingPathComponent(track + ".wav"))
    }
    let original = folder.appendingPathComponent("notes.md")
    try Data("keep".utf8).write(to: original)
    try JSONSerialization.data(withJSONObject: [
      "title": "Planning", "starts": ["microphone": 100.5, "system": 100.0],
    ]).write(to: folder.appendingPathComponent("tracks.json"))
    let job = MeetingFiles(folder, Decoder(), "moonshine", "en")
    let text = try job.run(speakers: false, summary: false)
    let rows =
      try JSONSerialization.jsonObject(with: Data(contentsOf: job.path("transcript.json")))
      as? [[String: Any]]
    guard text.hasPrefix("# Planning"), rows?.count == 2, text.contains("Remote audio"),
      text.contains("You"), rows?.first?["track"] as? String == "system",
      rows?.last?["start"] as? Double == 0.5,
      job.path("notes.md") != original, try Data(contentsOf: original) == Data("keep".utf8)
    else { throw failure("Meeting test failed.") }
    print("Two-track meeting, JSON, Markdown and notes preservation OK")
    return
  }
  if args.contains("--warm-test") {
    let service = WarmWorker.shared
    defer { service.shutdown() }
    let url = Store.shared.appendingPathComponent("benchmarks/memory/fixture.wav")
    let baseline = try Decoder().run(
      "recognize", ["moonshine", Model.folder("moonshine").path, url.path])
    for i in 1...3 {
      let t = ProcessInfo.processInfo.systemUptime
      let text = try service.perform(url, lifetime: 1) { false }
      guard text == baseline.trimmingCharacters(in: .newlines) else {
        throw failure("Retained output mismatch.")
      }
      print(
        "Moonshine retained run \(i) · \(Int((ProcessInfo.processInfo.systemUptime-t)*1000)) ms")
    }
    Thread.sleep(forTimeInterval: 1.5)
    guard service.isReleased else { throw failure("Idle worker still running.") }
    print("Idle release OK")
    return
  }
  if args.contains("--check") {
    let model = Model.catalog.first { $0.id == "parakeet_v3" }!
    guard try Model.inspect(model.path) == "parakeet", try Store.hash(model.path) == model.sha256,
      try transform("twenty five percent", "app", rules: "app|25% => quarter", numbers: true)
        == "quarter",
      aura_step(1, 1) == 2
    else { throw failure("Self-check failed.") }
    let chain = OutputEffects(
      Decoder(), bundle: "test", raw: false, grammar: false, numbers: true,
      profiles: "* | replacements cat=dog\ntest | uppercase", rules: "mouse => cat")
    guard try chain.run("five mouse café") == "5 DOG CAFÉ" else {
      throw failure("Pipeline order failed")
    }
    let old: NSDictionary = [
      "flutter.stt_engine": 3, "flutter.dictation_mode": 0, "flutter.vocabulary": "cafe=café",
      "flutter.hf_token": "ignored",
      "keyboard": ["abc": "gguf:parakeet_v3"],
      "commands": [["name": "Memo", "instruction": "Summarize"]],
      "pipelines": [
        ["application": "test", "includeDefault": false, "steps": [["kind": "uppercase"]]]
      ],
    ]
    let output = NSMutableDictionary()
    let available: NSArray = ["moonshine", "parakeet_v3"]
    guard
      withExtendedLifetime(
        (old, available), { aura_import_data(handle(old), handle(output), handle(available)) }),
      output["model"] as? String == "moonshine", output["modelFor.abc"] as? String == "parakeet_v3",
      output["rules"] as? String == "cafe => café\n", output["live"] as? Bool == true,
      (output["profiles"] as? String)?.contains("!test | uppercase") == true, output.count == 6
    else { throw failure("Settings migration failed.") }
    print("Blood preference, profile and keyboard migration OK")
    let invalid = Store.temp("bad")
    try Data("broken".utf8).write(to: invalid)
    defer { try? files.removeItem(at: invalid) }
    guard (try? Model.inspect(invalid)) == nil,
      (try? Decoder().decode(invalid, id: "invalid-id")) == nil
    else { throw failure("Invalid input accepted.") }
    let stopped = Decoder()
    stopped.cancel()
    guard (try? stopped.decode(invalid, id: "moonshine")) == nil else {
      throw failure("Cancellation ignored.")
    }
    let sample = Store.shared.appendingPathComponent("benchmarks/memory/fixture.wav")
    let decoder = Decoder()
    let snapshot = try decoder.preview(sample, id: "parakeet_v3", language: "en", hints: "")
    guard !snapshot.isEmpty, try decoder.decode(sample, id: "parakeet_v3") == snapshot else {
      throw failure("Preview differs from full decode.")
    }
    print("WAV preview and full decode match")
    let asset = Release.Asset(
      name: "AuraScribe-Blood-v2.0.0.dmg",
      browser_download_url:
        "https://github.com/iamudesharma/dictator/releases/download/v2.0.0/AuraScribe-Blood-v2.0.0.dmg",
      digest: "sha256:" + String(repeating: "a", count: 64), size: 100)
    guard
      Release(tag_name: "v2.0.0", draft: false, prerelease: false, assets: [asset]).candidate(
        after: "1.0.0") != nil
    else { throw failure("Blood asset rejected.") }
    let invalidAsset = Release.Asset(
      name: "AuraScribe.dmg",
      browser_download_url:
        "https://github.com/iamudesharma/dictator/releases/download/v2.0.0/AuraScribe.dmg",
      digest: "sha256:" + String(repeating: "a", count: 64), size: 100)
    guard
      Release(tag_name: "v2.0.0", draft: false, prerelease: false, assets: [invalidAsset])
        .candidate(after: "1.0.0") == nil
    else { throw failure("Flutter update accepted.") }
    print("Invalid GGUF, unknown model, cancellation and cross-app update rejection OK")
    print("GGUF digest and architecture, output rules and session bridge OK")
    print("Accessibility trusted: \(AXIsProcessTrusted())")
    return
  }
  _ = NSApplication.shared
  let delegate = App()
  withExtendedLifetime(delegate) { aura_launch(handle(delegate)) }
}
do { try run() } catch {
  fputs(error.localizedDescription + "\n", stderr)
  exit(1)
}
