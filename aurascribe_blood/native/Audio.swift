import AVFoundation
import Cocoa

extension App {
  var inputUID: String { prefs.string(forKey: "inputUID") ?? "" }
  @objc func filterDevice() { selectInput(true) }
  @objc func microphoneDevice() { selectInput(false) }
  func selectInput(_ filter: Bool) {
    let types: [AVCaptureDevice.DeviceType]
    if #available(macOS 14, *) {
      types = [.microphone, .external]
    } else {
      types = [.builtInMicrophone, .externalUnknown]
    }
    let devices = AVCaptureDevice.DiscoverySession(
      deviceTypes: types, mediaType: .audio, position: .unspecified
    ).devices
    let ids = [""] + devices.map(\.uniqueID)
    let names = ["System default"] + devices.map(\.localizedName)
    if let i = pick(
      "Audio input", filter ? "Voice processing input." : "Dictation and meeting input.", names,
      ids.firstIndex(of: filter ? prefs.string(forKey: "filterUID") ?? "" : inputUID) ?? 0)
    {
      preference(filter ? "filterUID" : "inputUID", ids[i] as NSString)
    }
  }
}

// AVAudioRecorder uses the system default. Route a named device through a
// private engine without changing the system-wide microphone selection.
final class DeviceRecorder {
  let url: URL
  private let engine = AVAudioEngine()
  private let lock = NSLock()
  private var file: AVAudioFile?
  private var db: Float = -80
  var power: Float { lock.withLock { db } }
  var running: Bool { engine.isRunning && lock.withLock { file != nil } }
  init(_ url: URL, _ uid: String) throws {
    self.url = url
    try AuraAudioDevice.setInput(engine, uid: uid)
    let node = engine.inputNode
    let source = node.outputFormat(forBus: 0)
    guard source.sampleRate > 0, source.channelCount > 0,
      let format = AVAudioFormat(standardFormatWithSampleRate: 16000, channels: 1),
      let converter = AVAudioConverter(from: source, to: format)
    else { throw failure("Audio device unavailable.") }
    file = try AVAudioFile(
      forWriting: url,
      settings: [
        AVFormatIDKey: kAudioFormatLinearPCM, AVSampleRateKey: 16000,
        AVNumberOfChannelsKey: 1, AVLinearPCMBitDepthKey: 16, AVLinearPCMIsFloatKey: false,
        AVLinearPCMIsBigEndianKey: false,
      ])
    node.installTap(onBus: 0, bufferSize: 2048, format: source) { [weak self] buffer, _ in
      guard let self else { return }
      let frames = AVAudioFrameCount(Double(buffer.frameLength) * 16000 / source.sampleRate) + 64
      guard let out = AVAudioPCMBuffer(pcmFormat: format, frameCapacity: frames) else { return }
      var supplied = false
      var error: NSError?
      converter.convert(to: out, error: &error) { _, status in
        if supplied {
          status.pointee = .noDataNow
          return nil
        }
        status.pointee = .haveData
        supplied = true
        return buffer
      }
      self.lock.withLock {
        if error != nil {
          self.file = nil
          return
        }
        guard let samples = out.floatChannelData?[0], out.frameLength > 0 else { return }
        var sum: Float = 0
        for i in 0..<Int(out.frameLength) { sum += samples[i] * samples[i] }
        self.db = 10 * log10(max(1e-8, sum / Float(out.frameLength)))
        do { try self.file?.write(from: out) } catch { self.file = nil }
      }
    }
    try engine.start()
  }
  func stop() {
    engine.inputNode.removeTap(onBus: 0)
    engine.stop()
    lock.withLock { file = nil }
  }
}
