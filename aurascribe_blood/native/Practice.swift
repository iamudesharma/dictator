import Cocoa

extension App {
  // A local test target. Neither AX nor the system pasteboard is used for practice.
  @objc func sampleClip() {
    aura_sample(handle(self))
  }
  @objc func decodeSample() {
    let temp = Store.temp("wav")
    do {
      try files.copyItem(
        at: Store.shared.appendingPathComponent("benchmarks/memory/fixture.wav"), to: temp)
      resultLabel.stringValue = "Transcribing…"
      transcribe(temp, dictation: true)
    } catch { finish(error.localizedDescription) }
  }
  @objc(bloodLocal:elapsed:) func deliverLocal(_ text: String, _ ms: Int) {
    localEditor?.insertText(
      text, replacementRange: localEditor?.selectedRange() ?? NSRange(location: 0, length: 0))
    resultLabel.stringValue = "\(ms) ms"
    finish()
    if !testQueue.isEmpty {
      guard state == 0, editor?.string == text, !text.isEmpty, last == nil else { exit(2) }
      print("\(testQueue.removeFirst()) editor=ok chars=\(text.count) elapsedMs=\(ms)")
      if testQueue.isEmpty { exit(0) }
      editor?.string = ""
      sampleClip()
    }
  }
}
