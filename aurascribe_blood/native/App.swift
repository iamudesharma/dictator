import AVFoundation
import Cocoa

final class App: NSObject, NSApplicationDelegate, NSMenuDelegate {
  let ax = AccessibilityPlugin(), keys = HotkeyPlugin(), capture = CapturePlugin()
  let filter = VoiceFilterPlugin(), updater = UpdatePlugin()
  lazy var status = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
  let chords = Chords()
  var selectionApp: NSRunningApplication?, selectionRange: CFRange?, selectionSource: String?
  var currentModel = ""
  var state: UInt32 = 0
  var editorWindow: NSWindow?, editor: NSTextView?
  weak var notesTarget: NSTextView?
  var localEditor: NSTextView? { notesTarget ?? editor }
  var localTarget = false, testQueue = [String]()
  var recordButton = NSButton()
  var resultLabel = NSTextField(labelWithString: "")
  var typing: TypingSession?
  var stream: LiveSession?
  var partialDecoder: Decoder?
  var partialAt = 0.0
  var useSnapshots = false
  var sessionEffects: OutputEffects?
  var sessionPrefs = [String: Any]()
  func setting(_ key: String) -> String {
    sessionPrefs[key] as? String ?? prefs.string(forKey: key) ?? ""
  }
  func enabled(_ key: String) -> Bool { sessionPrefs[key] as? Bool ?? prefs.bool(forKey: key) }
  var recorder: AVAudioRecorder?
  var input: DeviceRecorder?
  var timer: Timer?
  var started = 0.0, lastVoice: UInt64 = 0
  var target = "", raw = false
  var last: String?, expiry: Timer?, worker: Decoder?
  var page: UInt32 = 0
  var draft = ""
  var benchmarkBytes: UInt64 = 0
  var window: NSWindow?
  var sound: NSSound?
  var meetingTitle = ""
  @objc(bloodName:) func nameMeeting(_ title: String) { meetingTitle = title }
  var meeting: URL?, meetingTimeout: Timer?, filtering = false
  var download: Task<Void, Never>?
  var checking = false
  var filterTimer: Timer?
  weak var filterLabel: NSTextField?
  var message = "Ready"
  var model: String { prefs.string(forKey: "model") ?? "parakeet_v3" }
  var binding: String { prefs.string(forKey: "binding") ?? "Hold Option" }
  var hold: Bool { binding.hasPrefix("Hold") }
  var busy: Bool { aura_busy(state, meeting != nil, filtering) }
  func applicationDidFinishLaunching(_ notification: Notification) {
    aura_defaults()
    let menu = NSMenu()
    menu.delegate = self
    status.menu = menu
    setIcon()
    ax.call("restoreAudioOutput")
    keys.emit = { [weak self] event in
      guard let self else { return }
      aura_modifier_event(handle(self), self.state, event == "onModifierReleased")
    }
    registerKeys()
    chords.invoke = { [weak self] in self?.chord($0) }
    do { try chords.install() } catch { message = error.localizedDescription }
    if !CommandLine.arguments.dropFirst().contains(where: {
      $0.contains("test") || $0 == "--probe" || $0 == "--measure"
    }) {
      aura_startup(handle(self))
      Timer.scheduledTimer(withTimeInterval: 43200, repeats: true) { [weak self] _ in
        if prefs.bool(forKey: "updates") { self?.checkRelease(manual: false) }
      }
    }
    if CommandLine.arguments.contains("--practice") { practice() }
    if CommandLine.arguments.contains("--practice-test") {
      testQueue = ["moonshine", "parakeet_v3"]
      sampleClip()
      DispatchQueue.main.asyncAfter(deadline: .now() + 120) { exit(3) }
    }
    if CommandLine.arguments.contains("--settings") { settings() }
    if CommandLine.arguments.contains("--ui-test") {
      settings()
      menuNeedsUpdate(status.menu!)
      DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) {
        guard let content = self.window?.contentView,
          let bitmap = content.bitmapImageRepForCachingDisplay(in: content.bounds)
        else { exit(2) }
        content.cacheDisplay(in: content.bounds, to: bitmap)
        let snapshot = NSImage(size: content.bounds.size)
        snapshot.lockFocus()
        NSColor.windowBackgroundColor.setFill()
        content.bounds.fill()
        bitmap.draw(in: content.bounds)
        snapshot.unlockFocus()
        try! NSBitmapImageRep(data: snapshot.tiffRepresentation!)!.representation(
          using: .png, properties: [:])!.write(
            to: Store.root.appendingPathComponent("tmp/settings.png"))
        for page in 0..<12 {
          guard
            let button = content.subviews.compactMap({ $0 as? NSButton }).first(where: {
              $0.identifier?.rawValue == "page" && $0.tag == page
            }),
            let action = button.action, button.sendAction(action, to: button.target),
            self.page == page,
            content.subviews.count >= 18,
            content.subviews.allSatisfy({ content.bounds.contains($0.frame) })
          else {
            print("Invalid page or bounds: \(page)")
            exit(3)
          }
        }
        self.smokeDialogs()
        print(
          "12 pages navigated · menu items: \(self.status.menu!.items.count) window: \(content.bounds)"
        )
        exit(0)
      }
    }
    if CommandLine.arguments.contains("--probe") {
      let before = NSWorkspace.shared.frontmostApplication?.processIdentifier
      ax.call("showDictationIndicator", ["phase": "recording"]) { value in
        let result = value as? [String: Any]
        let valid =
          result?["isKey"] as? Bool == false
          && before == NSWorkspace.shared.frontmostApplication?.processIdentifier
        self.ax.call("hideDictationIndicator")
        print("nonactivating=\(valid)")
        exit(valid ? 0 : 1)
      }
    }
  }
  @objc func registerKeys() {
    keys.call("stopListening")
    if binding == "Disabled" { return }
    if binding.contains("Control taps") {
      keys.call("startListening", ["targetCount": binding.hasPrefix("2") ? 2 : 3])
    } else {
      let input = Array(binding.utf8)
      let code = Int(aura_modifier(input, input.count))
      keys.call("startModifierListening", ["keyCode": code, "anyOption": code == 58, "hold": hold])
    }
  }
  func setIcon() {
    let name =
      state == 1 || meeting != nil
      ? "waveform.circle.fill" : state == 0 ? "mic.circle" : "ellipsis.circle"
    status.button?.image = NSImage(
      systemSymbolName: name, accessibilityDescription: "AuraScribe Blood")
    status.button?.title = " B"
    status.button?.toolTip = "AuraScribe Blood · " + message
  }
  @objc(bloodAdvance:) func advance(_ event: UInt32) {
    state = aura_step(state, event)
    if page == 7 || page == 8 { drawPage(page) }
    setIcon()
  }
  func show(_ phase: String, _ error: String = "") {
    guard phase == "error" || prefs.bool(forKey: "indicator") else { return }
    ax.call(
      "showDictationIndicator", ["phase": phase, "top": prefs.bool(forKey: "top"), "error": error])
  }
  @objc(bloodSound:) func play(_ name: String) {
    guard prefs.bool(forKey: "sounds") else { return }
    sound = NSSound(contentsOf: resources.appendingPathComponent(name + ".wav"), byReference: true)
    sound?.volume = Float(prefs.string(forKey: "volume") ?? "") ?? 0.5
    sound?.play()
  }
  @objc(bloodNotice:) func notice(_ text: String) {
    message = text
    setIcon()
    show("error", text)
    DispatchQueue.main.asyncAfter(deadline: .now() + 4) { [weak self] in
      if let self, self.message == text && self.state == 0 {
        self.ax.call("hideDictationIndicator")
      }
    }
  }
  func report(_ text: String) {
    let alert = BloodDialog()
    alert.messageText = "AuraScribe Blood"
    alert.informativeText = text
    NSApp.activate(ignoringOtherApps: true)
    _ = alert.runModal()
  }
  func listen(_ unformatted: Bool = false, practice: Bool = false) {
    aura_begin(handle(self), unformatted, practice)
  }
  @objc(bloodSelectModel) func chooseForInput() -> Bool {
    var source: NSString = ""
    ax.call("currentKeyboardSource") { source = ($0 as? String ?? "") as NSString }
    let models = availableModels as NSArray
    return withExtendedLifetime((source, models)) {
      aura_resolve_model(handle(self), handle(source), handle(models))
    }
  }
  @objc(bloodSetModel:) func setModel(_ name: String) { currentModel = name }
  @objc(bloodTarget:local:) func target(_ unformatted: Bool, local: Bool) {
    raw = unformatted
    localTarget = local
    if localTarget {
      target = Bundle.main.bundleIdentifier ?? ""
    } else {
      ax.call("beginDictationTarget") { self.target = ($0 as? [String: String])?["bundleId"] ?? "" }
    }
  }
  @objc(bloodRecord) func record() -> Bool {
    let id = Array(currentModel.utf8)
    let rules = Array(valueForUI("profiles").utf8)
    let app = Array(target.utf8)
    let mode = aura_session_mode(
      id, id.count, rules, rules.count, app, app.count, prefs.bool(forKey: "live"),
      raw || notesTarget != nil)
    guard mode != 3 else {
      finish(validate("profiles"))
      return false
    }
    sessionPrefs = prefs.dictionaryRepresentation().filter {
      ["threshold", "pause", "limit", "silence", "language", "hints", "restore", "terminal"]
        .contains($0.key)
    }
    let url = Store.temp("wav")
    do {
      if !inputUID.isEmpty {
        input = try DeviceRecorder(url, inputUID)
      } else {
        let rec = try AVAudioRecorder(
          url: url,
          settings: [
            AVFormatIDKey: kAudioFormatLinearPCM,
            AVSampleRateKey: 16000, AVNumberOfChannelsKey: 1, AVLinearPCMBitDepthKey: 16,
            AVLinearPCMIsFloatKey: false, AVLinearPCMIsBigEndianKey: false,
          ])
        rec.isMeteringEnabled = true
        guard rec.record() else { throw failure("Could not start the microphone.") }
        recorder = rec
      }
      if mode == 1 || mode == 2 { stream = LiveSession(url, id: currentModel) }
      useSnapshots = mode == 4
      partialAt = 0
      if mode == 2 || useSnapshots { typing = TypingSession(model: currentModel) }
      sessionEffects = effects(
        stream?.decoder ?? Decoder(), bundle: target,
        raw: raw || typing != nil || notesTarget != nil)
      if localTarget {
        recordButton.title = "Stop"
        resultLabel.stringValue = "Listening…"
      }
      started = ProcessInfo.processInfo.systemUptime
      lastVoice = 0
      return true
    } catch {
      try? files.removeItem(at: url)
      finish(error.localizedDescription)
      return false
    }
  }
  @objc(bloodDuck) func duck() {
    ax.call(
      "beginAudioOutput",
      [
        "mode": prefs.string(forKey: "duck") ?? "unchanged",
        "level": Double(prefs.string(forKey: "duckLevel") ?? "") ?? 0.2,
      ])
  }
  @objc(bloodPhase:) func phase(_ name: String) {
    message = name == "recording" ? "Listening" : "Transcribing"
    show(name)
    setIcon()
  }
  @objc(bloodMeter) func meter() {
    let tick = Timer(timeInterval: 0.08, repeats: true) { [weak self] _ in self?.tick() }
    timer = tick
    RunLoop.main.add(tick, forMode: .common)
  }
  func tick() {
    guard recorder != nil || input != nil else { return }
    recorder?.updateMeters()
    if let stream, let partial = try? String(contentsOf: stream.preview, encoding: .utf8),
      !partial.isEmpty
    {
      typing?.submit(partial.trimmingCharacters(in: .whitespacesAndNewlines), app: self)
      if localTarget {
        resultLabel.stringValue = String(partial.suffix(20))
      } else {
        status.button?.toolTip = partial
      }
    }
    let elapsed = UInt64((ProcessInfo.processInfo.systemUptime - started) * 1000)
    let db = Double(recorder?.averagePower(forChannel: 0) ?? input?.power ?? -80)
    ax.call(
      "updateDictationIndicator", ["phase": "recording", "level": max(0, min(1, (db + 55) / 48))])
    lastVoice = aura_meter_tick(
      handle(self), elapsed, lastVoice, db, recorder?.isRecording ?? input?.running ?? false)
  }
  @objc(bloodPartial) func partial() {
    guard let url = recorder?.url ?? input?.url, partialDecoder == nil else { return }
    let now = ProcessInfo.processInfo.systemUptime
    guard now - partialAt >= 0.8 else { return }
    partialAt = now
    let decoder = Decoder()
    let id = currentModel
    let lang = setting("language")
    let hints = setting("hints")
    partialDecoder = decoder
    DispatchQueue.global(qos: .userInitiated).async {
      let result = try? decoder.preview(url, id: id, language: lang, hints: hints)
      DispatchQueue.main.async {
        guard self.partialDecoder === decoder else { return }
        self.partialDecoder = nil
        if let result { self.typing?.submit(result, app: self) }
      }
    }
  }
  func closeMic() -> URL? {
    partialDecoder?.cancel()
    partialDecoder = nil
    useSnapshots = false
    timer?.invalidate()
    timer = nil
    let url = recorder?.url ?? input?.url
    input?.stop()
    input = nil
    recorder?.stop()
    recorder = nil
    ax.call("restoreAudioOutput")
    return url
  }
  @objc func stop() {
    aura_end(handle(self), state)
  }
  @objc(bloodDecode) func decodeRecording() {
    guard let url = closeMic() else {
      finish("Recording unavailable.")
      return
    }
    if localTarget {
      recordButton.title = "Record"
      resultLabel.stringValue = "Transcribing…"
    }
    let session = stream
    stream = nil
    transcribe(url, dictation: true, live: session)
  }
  func transcribe(_ url: URL, dictation: Bool, live: LiveSession? = nil) {
    let decoder = sessionEffects?.decoder ?? live?.decoder ?? Decoder()
    let selected = dictation ? currentModel : model
    worker = decoder
    let lang = setting("language")
    let hints = setting("hints")
    let pipeline = sessionEffects ?? effects(decoder, bundle: target, raw: raw || !dictation)
    let start = ProcessInfo.processInfo.systemUptime
    DispatchQueue.global(qos: .userInitiated).async {

      let result = Result { () throws -> String in
        let original =
          try live?.finalText() ?? decoder.decode(url, id: selected, language: lang, hints: hints)
        return try pipeline.run(original)
      }
      let usedFallback = pipeline.issue != nil
      if dictation { try? files.removeItem(at: url) }
      DispatchQueue.main.async {
        let dest = aura_destination(dictation, self.localTarget, self.worker === decoder)
        guard dest != 0 else { return }
        self.worker = nil
        let ms = Int((ProcessInfo.processInfo.systemUptime - start) * 1000)
        do {
          let text = try result.get()
          self.message =
            usedFallback ? "Grammar unavailable · original text" : "\(selected) · \(ms) ms"
          let result = text as NSString
          withExtendedLifetime(result) {
            aura_complete(handle(self), dest, handle(result), Int64(ms))
          }
        } catch { self.finish(error.localizedDescription) }
      }
    }
  }
  @objc(bloodBenchmark:elapsed:) func benchmarkResult(_ text: String, elapsed: Int) {
    finish()
    do { try recordBenchmark(model, elapsed, text) } catch {
      report(error.localizedDescription)
    }
    viewer(message, text, nil)
  }
  @objc(bloodLive:elapsed:) func liveResult(_ text: String, elapsed: Int) {
    typing?.submit(text, app: self, elapsed: elapsed)
  }
  @objc(bloodRemember:) func remember(_ text: String) {
    let value = text as NSString
    withExtendedLifetime(value) { aura_remember(handle(self), handle(value)) }
  }
  @objc(bloodBuffer:seconds:) func buffer(_ text: String, seconds: Double) {
    last = text
    expiry?.invalidate()
    expiry = Timer.scheduledTimer(withTimeInterval: seconds, repeats: false) { [weak self] _ in
      self?.last = nil
    }
  }
  @objc(bloodStatus:) func setStatus(_ value: String) {
    message = value
    setIcon()
  }
  @objc(bloodInsert:explicit:) func insert(_ text: String, explicit: Bool) {
    ax.call(
      "insertText",
      [
        "text": text, "explicitPaste": explicit, "terminalPaste": enabled("terminal"),
        "restoreClipboard": enabled("restore"),
      ]
    ) { value in
      aura_insertion(handle(self), value is Problem, (value as? Bool) == false)
    }
  }
  @objc func paste() { aura_paste(handle(self)) }
  @objc(bloodFinish:) func finish(_ error: String? = nil) {
    let reason = error as NSString?
    withExtendedLifetime(reason) { aura_finished(handle(self), reason.map(handle) ?? 0) }
  }
  @objc func endTarget() {
    ax.call("endDictationTarget")
    ax.call("hideDictationIndicator")
  }
  @objc(bloodResetLocal:) func resetLocal(_ error: String?) {
    recordButton.title = "Record"
    if let error {
      resultLabel.stringValue = "Failed"
      if !testQueue.isEmpty {
        fputs(error + "\n", stderr)
        exit(1)
      }
    }
  }
  @objc func releaseSession() {
    selectionApp = nil
    selectionRange = nil
    selectionSource = nil
    sessionPrefs.removeAll()
    sessionEffects = nil
    typing = nil
    notesTarget = nil
    localTarget = false
  }
  @objc func cancel() { aura_cancel(handle(self), state) }
  @objc func cancelResources() {
    if let url = closeMic() { try? files.removeItem(at: url) }
    stream?.decoder.cancel()
    stream = nil
    worker?.cancel()
    worker = nil
  }
  @objc func microphone() {
    AVCaptureDevice.requestAccess(for: .audio) { ok in
      DispatchQueue.main.async {
        if !ok {
          NSWorkspace.shared.open(
            URL(
              string: "x-apple.systempreferences:com.apple.preference.security?Privacy_Microphone")!
          )
        } else {
          self.notice("Microphone ready. Use your shortcut to dictate.")
        }
      }
    }
  }
  func applicationShouldTerminate(_ sender: NSApplication) -> NSApplication.TerminateReply {
    if meeting != nil {
      notice("Stop the meeting before quitting.")
      return .terminateCancel
    }
    return .terminateNow
  }
  func applicationWillTerminate(_ notification: Notification) {
    keys.call("stopListening")
    cancel()
    WarmWorker.shared.shutdown()
    filter.call("stop")
    download?.cancel()
    ax.call("restoreAudioOutput")
  }
}
