import AVFoundation
import Foundation

final class MeetingFiles: NSObject {
  let folder: URL, decoder: Decoder, id: String, lang: String, prefix: String
  private var source: AVAudioFile?
  private lazy var metadata: [String: Any] = { [self] in
    let data = try? Data(contentsOf: folder.appendingPathComponent("tracks.json"))
    let metadata = data.flatMap { try? JSONSerialization.jsonObject(with: $0) as? [String: Any] }
    return metadata ?? [:]
  }()
  @objc(bloodTitle) func meetingTitle() -> String { metadata["title"] as? String ?? "" }
  @objc(bloodStarts) func starts() -> [String: Double] {
    return metadata["starts"] as? [String: Double] ?? [:]
  }
  private var text = "# Meeting\n"
  private var issue: Error?
  init(_ folder: URL, _ decoder: Decoder, _ id: String, _ lang: String) {
    self.folder = folder
    self.decoder = decoder
    self.id = id
    self.lang = lang
    prefix =
      ["transcript.md", "notes.md", "transcript.json"].contains {
        files.fileExists(atPath: folder.appendingPathComponent($0).path)
      } ? UUID().uuidString + "-" : ""
  }
  func path(_ name: String) -> URL { folder.appendingPathComponent(prefix + name) }
  func regenerate(_ source: NSString) throws -> String {
    guard withExtendedLifetime(source, { aura_regenerate(handle(self), handle(source)) }) else {
      throw issue ?? failure("Could not summarize transcript.")
    }
    return text
  }
  func run(speakers: Bool, summary: Bool) throws -> String {
    guard aura_transcribe_meeting(handle(self), speakers, summary) else {
      throw issue ?? failure("No recorded tracks in this folder.")
    }
    return text
  }
  @objc(bloodTrack:) func track(_ name: String) -> Int64 {
    let file = folder.appendingPathComponent(name + ".wav")
    guard files.fileExists(atPath: file.path) else { return 0 }
    do {
      guard file.path == file.resolvingSymlinksInPath().path else {
        throw failure("Refusing a linked track.")
      }
      let audio = try AVAudioFile(forReading: file)
      guard audio.processingFormat.sampleRate == 16000, audio.processingFormat.channelCount == 1
      else { throw failure("Expected 16 kHz mono audio.") }
      source = audio
      return audio.length
    } catch {
      issue = error
      return -1
    }
  }
  @objc(bloodDiarize:) func diarize(_ name: String) -> NSArray? {
    do {
      guard Model.ready("speakers") else { throw failure("Missing speaker models.") }
      let value = try decoder.run(
        "recognize",
        [
          "diarize", Model.folder("speakers").path,
          folder.appendingPathComponent(name + ".wav").path,
        ])
      try value.write(to: path(name + "-speakers.json"), atomically: true, encoding: .utf8)
      let spans = try JSONDecoder().decode([[String: Double]].self, from: Data(value.utf8))
      return spans as NSArray
    } catch {
      issue = error
      return nil
    }
  }
  @objc(bloodFragment:offset:frames:) func fragment(_ track: String, offset: UInt64, frames: UInt64)
    -> NSString?
  {
    autoreleasepool {
      do {
        guard let source,
          let buffer = AVAudioPCMBuffer(
            pcmFormat: source.processingFormat, frameCapacity: UInt32(frames))
        else { throw failure("Cannot read track.") }
        source.framePosition = Int64(offset)
        try source.read(into: buffer, frameCount: UInt32(frames))
        guard buffer.frameLength == frames else { throw failure("Incomplete meeting audio.") }
        let piece = Store.temp("wav")
        defer { try? files.removeItem(at: piece) }
        try autoreleasepool {
          let clip = try AVAudioFile(forWriting: piece, settings: source.fileFormat.settings)
          try clip.write(from: buffer)
        }
        let part: String
        do { part = try decoder.decode(piece, id: id, language: lang) } catch
          where error.localizedDescription == "No speech detected."
        { part = "[silence]" }
        return part as NSString
      } catch {
        issue = error
        return nil
      }
    }
  }
  @objc(bloodPublish:markdown:) func publish(_ rows: NSArray, markdown: String) -> Bool {
    do {
      try JSONSerialization.data(withJSONObject: rows).write(
        to: path("transcript.json"), options: .atomic)
      try markdown.write(to: path("transcript.md"), atomically: true, encoding: .utf8)
      text = markdown
      return true
    } catch {
      issue = error
      return false
    }
  }
  @objc(bloodSummarize:) func summarize(_ input: String) -> NSString? {
    do { return try decoder.gemma(3, input) as NSString } catch {
      issue = error
      return nil
    }
  }
  @objc(bloodNotes:) func notes(_ result: String) { text = result }
}
