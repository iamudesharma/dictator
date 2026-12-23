import Cocoa

// A short-lived bridge per clip. All model effects share the cancellation
// fence of the decoder that produced the source text.
final class OutputEffects: NSObject {
  let decoder: Decoder
  let bundle: String
  let rules: String
  let steps: [UInt8]
  var issue: Error?
  var results = [NSString]()
  init(
    _ decoder: Decoder, bundle: String, raw: Bool, grammar: Bool, numbers: Bool,
    profiles: String, rules: String
  ) {
    self.decoder = decoder
    self.bundle = bundle
    self.rules = rules
    let source = Array(profiles.utf8)
    let app = Array(bundle.utf8)
    var plan = [UInt8](repeating: 0, count: source.count + 256)
    let capacity = plan.count
    let n = aura_plan(source, source.count, app, app.count, raw, grammar, numbers, &plan, capacity)
    steps = Array(plan.prefix(Int(n)))
  }
  func run(_ input: String) throws -> String {
    let plan = String(decoding: steps, as: UTF8.self)
    if plan.hasPrefix("error ") { throw failure(String(plan.dropFirst(6))) }
    let value = input as NSString
    return try withExtendedLifetime((self, value)) {
      let address = aura_apply(handle(self), handle(value), steps, steps.count)
      guard let ptr = UnsafeRawPointer(bitPattern: UInt(address)) else {
        throw issue ?? failure("Empty pipeline output.")
      }
      let out = Unmanaged<NSString>.fromOpaque(ptr).takeUnretainedValue() as String
      guard !out.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty else {
        throw failure("Empty output.")
      }
      return out
    }
  }
  @objc(bloodStage:text:argument:) func stage(_ kind: UInt32, text: String, argument: String)
    -> NSString?
  {
    do {
      let next: String
      switch kind {
      case 1, 3: next = try decoder.gemma(1, text)
      case 2, 4: next = try decoder.gemma(kind, text, target: argument)
      case 7: next = try transform(text, bundle, rules: "", numbers: true)
      case 8: next = try transform(text, bundle, rules: rules, numbers: false)
      case 9:
        next = try transform(
          text, bundle, rules: argument.replacingOccurrences(of: "=", with: "=>"), numbers: false)
      default: throw failure("Unsupported pipeline step.")
      }
      results.append(next as NSString)
      return results.last
    } catch {
      issue = error
      return nil
    }
  }
}

extension App {
  func effects(_ decoder: Decoder, bundle: String, raw: Bool) -> OutputEffects {
    let id = Array((currentModel.isEmpty ? model : currentModel).utf8)
    let lang = Array(setting("language").utf8)
    return OutputEffects(
      decoder, bundle: bundle, raw: raw,
      grammar: prefs.bool(forKey: "grammar") && testQueue.isEmpty,
      numbers: aura_numbers(id, id.count, lang, lang.count, prefs.bool(forKey: "numbers")),
      profiles: prefs.string(forKey: "profiles") ?? "", rules: prefs.string(forKey: "rules") ?? "")
  }
  func validate(_ key: String) -> String {
    let input = Array(valueForUI(key).utf8)
    var out = [UInt8](repeating: 0, count: 1024)
    let n = aura_validate(input, input.count, key == "commands", &out, 1024)
    return String(decoding: out.prefix(Int(n)), as: UTF8.self)
  }
  @objc(bloodPreview:) func pipelineAction(_ key: String) {
    if key != "previewOutput" {
      report(validate(key == "validateCommands" ? "commands" : "profiles"))
      return
    }
    let decoder = Decoder()
    let text = draft
    let pipeline = effects(decoder, bundle: Bundle.main.bundleIdentifier ?? "", raw: false)
    worker = decoder
    advance(4)
    DispatchQueue.global(qos: .userInitiated).async {
      let result = Result { try pipeline.run(text) }
      DispatchQueue.main.async {
        guard self.worker === decoder else { return }
        self.worker = nil
        self.finish()
        do { self.viewer("Pipeline preview", try result.get(), nil) } catch {
          self.report(error.localizedDescription)
        }
      }
    }
  }
}
