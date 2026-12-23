// In-memory delivery target. No clipboard, user defaults, files or microphone.
import Cocoa

func handle(_ value: AnyObject) -> UInt64 {
  UInt64(UInt(bitPattern: Unmanaged.passUnretained(value).toOpaque()))
}
final class Target: NSObject {
  var sent: [String] = [], saved: NSArray = [], recovery = "", error: String?
  @objc(bloodSummarize:) func summarize(_ input: String) -> NSString {
    precondition(input.utf8.count <= 2500)
    return "Summary"
  }
  @objc(bloodNotes:) func notes(_ input: String) { recovery = input }
  var clipped = false
  let state: NSMutableDictionary = ["numbers": true]
  @objc(bloodFlag:) func flag(_ name: String) -> Bool { name == "history" }
  @objc(bloodSendLive:final:) func send(_ text: String, final: Bool) { sent.append(text) }
  @objc(bloodRemember:) func remember(_ text: NSString) {
    withExtendedLifetime(text) { aura_remember(handle(self), handle(text)) }
  }
  @objc(bloodBuffer:seconds:) func buffer(_ text: String, seconds: Double) {
    precondition(seconds == 300)
    recovery = text
  }
  @objc(bloodHistory) func history() -> NSArray { saved }
  @objc(bloodDate) func date() -> String { "test-date" }
  @objc(bloodValue:) func value(_ key: String) -> String { "test-model" }
  @objc(bloodSaveHistory:) func commit(_ rows: NSArray) { saved = rows }
  @objc(bloodFinish:) func finish(_ value: String?) {
    error = value
    clipped = true
  }
  @objc(bloodSound:) func sound(_ name: String) {}
  func submit(_ text: String, final: Bool = false) {
    let bytes = Array(text.utf8)
    aura_submit(handle(self), handle(state), bytes, bytes.count, final ? 20 : -1)
  }
  func ack(_ final: Bool, _ failed: Bool) { aura_ack(handle(self), handle(state), final, failed) }
}

let target = Target()
target.submit("café on")
target.submit("café near")
target.submit("café twenty five dollars", final: true)
precondition(target.sent == ["café"])
target.ack(false, false)
precondition(target.sent == ["café", " $25"])
target.ack(true, true)
precondition(target.clipped && target.error != nil && target.recovery == " $25")
precondition((target.saved.firstObject as? [String: String])?["text"] == "café $25")
for i in 1...110 { target.remember("sample \(i)" as NSString) }
precondition(target.saved.count == 100)
precondition((target.saved.lastObject as? [String: String])?["text"] == "sample 11")
let revised = Target()
revised.submit("red fox")
revised.submit("red car")
revised.ack(false, false)
revised.submit("blue car", final: true)
precondition(revised.sent == ["red"] && revised.recovery == "blue car")
let success = Target()
success.submit("hello", final: true)
success.ack(true, false)
precondition(success.clipped && success.error == nil && success.sent == ["hello"])
print("Blood live queue, UTF-8 suffix recovery, changed prefix and bounded history OK")
let source = String(repeating: "café 🌎", count: 1000) as NSString
let job = Target()
precondition(withExtendedLifetime(source) { aura_regenerate(handle(job), handle(source)) })
precondition(job.recovery == "Summary\n\n" + (source as String))
print("Multi-pass UTF-8 summary and original transcript preserved")

final class Session: NSObject {
  var events: [String] = []
  @objc(bloodInvoke:) func invoke(_ key: String) { events.append(key) }
  @objc(bloodAdvance:) func advance(_ event: UInt32) { events.append("step-\(event)") }
  @objc(bloodFlag:) func flag(_ key: String) -> Bool {
    ["local", "last", "autoFetch", "autoInstall", "updates"].contains(key)
  }
  @objc(bloodResetLocal:) func reset(_ error: String?) { events.append(error ?? "ready") }
  @objc(bloodValue:) func read(_ key: String) -> String { "Recovered" }
  @objc(bloodTarget:local:) func target(_ raw: Bool, local: Bool) {
    precondition(!raw && !local)
    events.append("pin")
  }
  @objc(bloodInsert:explicit:) func insert(_ value: String, explicit: Bool) {
    precondition(explicit)
    events.append(value)
  }
  @objc(bloodApplyUpdate:) func apply(_ url: NSURL) { events.append("install") }
}
let session = Session()
aura_finished(handle(session), 0)
aura_paste(handle(session))
precondition(session.events == ["endTarget", "step-3", "ready", "releaseSession", "step-4", "pin", "Recovered"])
let file = "test.dmg" as NSString
withExtendedLifetime(file) {
  let action = aura_offer(handle(session), false, handle(file))
  precondition(action == 3)
  let url = NSURL(fileURLWithPath: "/test.dmg")
  withExtendedLifetime(url) { aura_downloaded(handle(session), action, handle(url)) }
  precondition(session.events.last == "install")
}
print("Session cleanup, explicit paste and idle update routing OK")
for key in ["reveal", "quit", "stop", "copyLast", "cancel", "cancelDownload"] {
  let bytes = Array(key.utf8)
  aura_click(handle(session), bytes, bytes.count, 0)
  precondition(session.events.last == key)
}
print("Menu actions dispatched independently from meeting controls")

final class MeetingTarget: NSObject {
  var steps: [UInt32] = []
  var jobs: [String] = []
  var busy = false
  @objc(bloodFlag:) func flag(_ key: String) -> Bool { key == "busy" ? busy : key == "diarize" }
  @objc(bloodAdvance:) func advance(_ value: UInt32) { steps.append(value) }
  @objc(bloodStatus:) func status(_ value: String) {}
  @objc(bloodValue:) func read(_ key: String) -> String { key == "model" ? "parakeet_v3" : "en" }
  @objc(bloodProcess:transcript:model:language:speakers:summary:)
  func dispatch(
    _ folder: URL, transcript: String?, model: String, language: String, speakers: Bool, summary: Bool
  ) {
    precondition(model == "parakeet_v3" && language == "en" && speakers && !summary)
    jobs.append(transcript ?? "audio")
  }
}
let meetings = MeetingTarget()
let path = NSURL(fileURLWithPath: "/test")
let saved = "prior transcript" as NSString
withExtendedLifetime((path, saved)) {
  aura_meeting_job(handle(meetings), handle(path), handle(saved), false)
  meetings.busy = true
  aura_meeting_job(handle(meetings), handle(path), handle(saved), false)
  aura_meeting_job(handle(meetings), handle(path), 0, true)
}
precondition(meetings.steps == [4] && meetings.jobs == ["prior transcript", "audio"])
print("Saved and recorded job routing, busy guard and meeting options OK")
