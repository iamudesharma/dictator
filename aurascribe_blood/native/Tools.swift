import AVFoundation
import Cocoa
import UniformTypeIdentifiers

extension App {
  @objc func stopMeeting() {
    if let folder = meeting {
      meetingTimeout?.invalidate()
      meeting = nil
      capture.call("meetingStop") { value in
        if let reason = (value as? [String: Any])?["error"] as? String, !reason.isEmpty {
          self.finish(reason)
          return
        }
        if var data = value as? [String: Any] {
          data["title"] = self.meetingTitle
          self.meetingTitle = ""
          do {
            try JSONSerialization.data(withJSONObject: data).write(
              to: folder.appendingPathComponent("tracks.json"), options: .atomic)
          } catch { self.notice(error.localizedDescription) }
        }
        self.processMeeting(folder, recorded: true)
      }
      return
    }
  }
  @objc(bloodMeeting:system:echo:timeout:) func startMeeting(
    _ mic: Bool, system: Bool, echo: Bool, timeout: Double
  ) {
    let folder = Store.root.appendingPathComponent("meetings/" + UUID().uuidString)
    capture.call(
      "meetingStart",
      [
        "directory": folder.path, "microphone": mic, "microphoneId": inputUID, "system": system,
        "echoCancellation": echo,
      ]
    ) { result in
      if let e = result as? Problem {
        self.finish(e.localizedDescription)
        return
      }
      self.meeting = folder
      aura_device_ready(handle(self), true)
      self.meetingTimeout = Timer.scheduledTimer(withTimeInterval: timeout, repeats: false) {
        [weak owner = self] _ in
        if let owner, owner.meeting == folder { aura_toggle_meeting(handle(owner)) }
      }
    }
  }
  func processMeeting(_ folder: URL, transcript: String? = nil, recorded: Bool = false) {
    let url = folder as NSURL
    let source = transcript as NSString?
    withExtendedLifetime((url, source)) {
      aura_meeting_job(handle(self), handle(url), source.map(handle) ?? 0, recorded)
    }
  }
  @objc(bloodProcess:transcript:model:language:speakers:summary:)
  func dispatchMeeting(
    _ folder: URL, transcript: String?, model: String, language: String, speakers: Bool, summary: Bool
  ) {
    let decoder = Decoder()
    let job = MeetingFiles(folder, decoder, model, language)
    worker = decoder
    DispatchQueue.global(qos: .utility).async {
      let result = Result {
        if let transcript { return try job.regenerate(transcript as NSString) }
        return try job.run(speakers: speakers, summary: summary)
      }
      DispatchQueue.main.async {
        guard self.worker === decoder else { return }
        self.worker = nil
        self.message = "Ready"
        self.finish()
        do {
          self.viewer("Meeting notes", try result.get(), job.path("notes.md"))
        } catch { self.report(error.localizedDescription) }
      }
    }
  }
  @objc func captureText() {
    let file = Store.root.appendingPathComponent("captures/" + UUID().uuidString + ".png")
    capture.call("captureRegion", file.path) { value in
      guard value as? Bool == true else {
        self.finish((value as? Problem)?.localizedDescription)
        return
      }
      self.captureReady(file, saved: false)
    }
  }
  func captureReady(_ file: URL, saved: Bool) {
    let url = file as NSURL
    withExtendedLifetime(url) { aura_capture_ready(handle(self), handle(url), saved) }
  }
  @objc func openCapture() {
    let picker = NSOpenPanel()
    let parent = Store.root.appendingPathComponent("captures")
    picker.directoryURL = parent
    picker.allowedContentTypes = [.png]
    guard picker.runModal() == .OK, let url = picker.url else { return }
    guard url.resolvingSymlinksInPath().deletingLastPathComponent().path == parent.path,
      UUID(uuidString: url.deletingPathExtension().lastPathComponent) != nil
    else {
      report("Choose an original Blood capture.")
      return
    }
    captureReady(url, saved: true)
  }
  @objc(bloodOCR:) func readCapture(_ file: URL) {
    capture.call("recognizeText", file.path) { result in
      if let e = result as? Problem { self.report(e.localizedDescription) }
      let saved = file.deletingPathExtension().appendingPathExtension("md")
      let old = ((try? String(contentsOf: saved, encoding: .utf8)) ?? "") as NSString
      let text = (result as? String ?? "") as NSString
      let url = file as NSURL
      withExtendedLifetime((old, text, url)) {
        aura_capture_notes(handle(self), handle(url), handle(old), handle(text))
      }
    }
  }
  @objc func stopFilter() {
    filter.call("stop")
    filterTimer?.invalidate()
    filtering = false
    if page == 8 { drawPage(page) }
  }
  @objc func startFilter() {
    filter.call(
      "start",
      [
        "microphoneId": prefs.string(forKey: "filterUID") ?? "",
        "previewOnly": prefs.bool(forKey: "preview"),
        "voiceProcessing": prefs.bool(forKey: "voiceProcessing"),
        "automaticGain": prefs.bool(forKey: "automaticGain"),
        "gain": Double(prefs.string(forKey: "gain") ?? "") ?? 1,
        "gateDb": Double(prefs.string(forKey: "gate") ?? "") ?? -55,
      ]
    ) { result in
      if let e = result as? Problem {
        self.finish(e.localizedDescription)
        return
      }
      self.filtering = true
      self.filterTimer = Timer.scheduledTimer(withTimeInterval: 0.25, repeats: true) {
        [weak owner = self] _ in
        guard let self = owner else { return }
        self.filter.call("status") { value in
          guard let info = value as? [String: Any] else { return }
          if let issue = info["error"] as? String, !issue.isEmpty {
            self.stopFilter()
            self.notice(issue)
          } else if let db = info["levelDb"] as? Double {
            self.filterLabel?.stringValue = String(format: "Input   %.1f dB", db)
          }
        }
      }
      aura_device_ready(handle(self), false)
    }
  }
  @objc func installer() {
    filter.call("installer") { if let e = $0 as? Problem { self.report(e.localizedDescription) } }
  }
  @objc func diagnostics() {
    let url = Store.root.appendingPathComponent("reports/" + UUID().uuidString + ".json")
    let reportData: [String: Any] = [
      "os": ProcessInfo.processInfo.operatingSystemVersionString,
      "model": model, "phase": state, "ax": AXIsProcessTrusted(),
      "microphone": AVCaptureDevice.authorizationStatus(for: .audio).rawValue,
      "installed": Model.catalog.filter(\.installed).map(\.id),
    ]
    do {
      try JSONSerialization.data(withJSONObject: reportData, options: [.prettyPrinted]).write(
        to: url, options: .atomic)
      NSWorkspace.shared.activateFileViewerSelecting([url])
    } catch { report(error.localizedDescription) }
  }
  @objc func update() {
    let panel = NSOpenPanel()
    panel.allowedContentTypes = [.diskImage]
    guard panel.runModal() == .OK, let file = panel.url, !busy else { return }
    installRelease(file)
  }
  func installRelease(_ file: URL) {
    guard !busy, download == nil else { return }
    advance(4)
    updater.call(
      "install",
      ["dmg": file.path, "workingDirectory": Store.root.appendingPathComponent("tmp").path]
    ) { result in
      self.finish()
      if let e = result as? Problem { self.report(e.localizedDescription) }
    }
  }
}

extension App {
  @objc func importGGUF() {
    ax.call("chooseSpeechModel") { response in
      guard let path = response as? String, !self.busy else { return }
      self.advance(4)
      self.message = "Checking model"
      DispatchQueue.global(qos: .utility).async {
        let result = Result { try Model.importFile(URL(fileURLWithPath: path)) }
        DispatchQueue.main.async {
          do {
            let row = try result.get()
            prefs.set(row.id, forKey: "model")
            self.message = row.name
            self.finish()
          } catch { self.finish(error.localizedDescription) }
        }
      }
    }
  }
  @objc func smartCommand() {
    selectionApp = NSWorkspace.shared.frontmostApplication
    ax.call("beginDictationTarget")
    ax.call("copySelectedText") { value in
      let selected = (value as? String ?? "") as NSString
      self.selectionSource = selected as String
      self.selectionRange = self.selectedRange()
      withExtendedLifetime(selected) { aura_selected(handle(self), handle(selected)) }
    }
  }
  @objc(bloodTransform:text:argument:) func transformSelection(
    _ kind: UInt32, text: String, argument: String
  ) {
    let decoder = Decoder()
    worker = decoder
    DispatchQueue.global(qos: .userInitiated).async {
      let answer = Result { try decoder.gemma(kind, text, target: argument) }
      DispatchQueue.main.async {
        guard self.worker === decoder else { return }
        self.worker = nil
        do {
          let value = try answer.get() as NSString
          withExtendedLifetime(value) { aura_transformed(handle(self), handle(value)) }
        } catch { self.finish(error.localizedDescription) }
      }
    }
  }
  // Require the same frontmost app, AX element (checked by insertText),
  // selected range and text before replacing anything.
  func selectedRange() -> CFRange? {
    guard let app = selectionApp, app.isActive else { return nil }
    var field: CFTypeRef?
    var range: CFTypeRef?
    var text: CFTypeRef?
    let owner = AXUIElementCreateApplication(app.processIdentifier)
    guard
      AXUIElementCopyAttributeValue(owner, kAXFocusedUIElementAttribute as CFString, &field)
        == .success,
      let field, CFGetTypeID(field) == AXUIElementGetTypeID()
    else { return nil }
    let element = field as! AXUIElement
    guard
      AXUIElementCopyAttributeValue(element, kAXSelectedTextAttribute as CFString, &text)
        == .success,
      text as? String == selectionSource,
      AXUIElementCopyAttributeValue(element, kAXSelectedTextRangeAttribute as CFString, &range)
        == .success,
      let range, CFGetTypeID(range) == AXValueGetTypeID()
    else { return nil }
    var result = CFRange()
    guard AXValueGetValue(range as! AXValue, .cfRange, &result), result.length > 0 else {
      return nil
    }
    return result
  }
  @objc func replacePinnedSelection() {
    if NSApp.isActive { selectionApp?.activate(options: []) }
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.25) {
      guard let previous = self.selectionRange, let current = self.selectedRange(),
        previous.location == current.location, previous.length == current.length,
        let result = self.last
      else {
        self.finish("Selection changed or cannot be verified. Use Paste last dictation.")
        return
      }
      self.insert(result, explicit: false)
    }
  }
}
