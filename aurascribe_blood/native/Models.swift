import CryptoKit
import Foundation

let files = FileManager.default
let resources = Bundle.main.resourceURL!
let prefs = UserDefaults.standard
enum Store {
  static let project = URL(
    fileURLWithPath: try! String(
      contentsOf: resources.appendingPathComponent("project.txt"), encoding: .utf8))
  static let shared = project.appendingPathComponent(".aurascribe")
  static let root = shared.appendingPathComponent("blood")
  static func prepare() throws {
    guard files.fileExists(atPath: project.appendingPathComponent("pubspec.yaml").path) else {
      throw failure("The project has moved. Rebuild AuraScribe Blood from its new location.")
    }
    for sub in ["tmp", "models", "audio", "meetings", "captures", "cache", "reports"] {
      let folder = root.appendingPathComponent(sub)
      try files.createDirectory(
        at: folder, withIntermediateDirectories: true, attributes: [.posixPermissions: 0o700])
      guard folder.resolvingSymlinksInPath().path == folder.standardizedFileURL.path else {
        throw failure("Refusing a linked data directory.")
      }
    }
  }
  static func temp(_ ext: String) -> URL {
    root.appendingPathComponent("tmp/\(UUID().uuidString).\(ext)")
  }
  static func hash(_ url: URL) throws -> String {
    let file = try FileHandle(forReadingFrom: url)
    defer { try? file.close() }
    var sha = SHA256()
    while let part = try file.read(upToCount: 1024 * 1024), !part.isEmpty { sha.update(data: part) }
    return sha.finalize().map { String(format: "%02x", $0) }.joined()
  }
}

struct Model: Codable {
  let id, name, architecture, repo, revision, filename, sha256: String
  let bytes: Int
  var localName: String? = nil
  static let catalog = try! JSONDecoder().decode(
    [Model].self, from: Data(contentsOf: resources.appendingPathComponent("models.json")))
  var local: URL {
    if let localName {
      return Store.root.appendingPathComponent("models/" + architecture + "/" + localName)
    }
    return Store.root.appendingPathComponent("models/" + filename)
  }
  var path: URL {
    if localName != nil { return Model.folder(id).appendingPathComponent(localName!) }
    let old = Store.shared.appendingPathComponent("models/gguf/\(id)/\(filename)")
    return files.fileExists(atPath: local.path) ? local : old
  }
  var installed: Bool { (try? path.resourceValues(forKeys: [.fileSizeKey]).fileSize) == bytes }
  var remote: URL { URL(string: "https://huggingface.co/\(repo)/resolve/\(revision)/\(filename)")! }

  func download(token: String = "") async throws {
    guard
      local.deletingLastPathComponent().resolvingSymlinksInPath().path
        == local.deletingLastPathComponent().path
    else { throw failure("Refusing a linked model directory.") }
    try files.createDirectory(
      at: local.deletingLastPathComponent(), withIntermediateDirectories: true)
    guard !installed else { return }
    let available =
      try Store.root.resourceValues(forKeys: [.volumeAvailableCapacityKey]).volumeAvailableCapacity
      ?? 0
    let partial = local.appendingPathExtension("part")
    guard (try? files.destinationOfSymbolicLink(atPath: partial.path)) == nil,
      (try? files.destinationOfSymbolicLink(atPath: local.path)) == nil
    else { throw failure("Linked model file.") }
    let offset = (try? partial.resourceValues(forKeys: [.fileSizeKey]).fileSize) ?? 0
    let valid = offset == bytes ? try Store.hash(partial) == sha256 : false
    switch aura_download(UInt64(offset), UInt64(bytes), UInt64(max(0, available)), valid) {
    case 1:
      try files.moveItem(at: partial, to: local)
      return
    case 2:
      try files.removeItem(at: partial)
      throw failure("Invalid partial file discarded. Retry the download.")
    case 3: throw failure("Insufficient project space for this model.")
    default: break
    }
    var request = URLRequest(url: remote)
    if !token.isEmpty && remote.host == "huggingface.co" && repo.hasPrefix("litert-community/") {
      request.setValue("Bearer " + token, forHTTPHeaderField: "Authorization")
    }
    if offset > 0 { request.setValue("bytes=\(offset)-", forHTTPHeaderField: "Range") }
    let (stream, response) = try await URLSession(configuration: .ephemeral).bytes(for: request)
    guard let http = response as? HTTPURLResponse, [200, 206].contains(http.statusCode),
      http.url?.scheme == "https"
    else {
      throw failure("The model server refused the download.")
    }
    if http.statusCode == 200 {
      try Data().write(to: partial, options: .atomic)
    } else if http.value(forHTTPHeaderField: "Content-Range")?.hasPrefix("bytes \(offset)-") != true
    {
      throw failure("Unexpected resume offset.")
    }
    let file = try FileHandle(forWritingTo: partial)
    defer { try? file.close() }
    var size = Int(try file.seekToEnd())
    var buffer = Data()
    for try await byte in stream {
      size += 1
      guard size <= bytes else {
        try? files.removeItem(at: partial)
        throw failure("Unexpected model length.")
      }
      buffer.append(byte)
      if buffer.count == 65536 {
        try file.write(contentsOf: buffer)
        buffer.removeAll(keepingCapacity: true)
      }
    }
    try file.write(contentsOf: buffer)
    try file.synchronize()
    guard size == bytes else { throw failure("Incomplete download. Select again to resume.") }
    guard try Store.hash(partial) == sha256 else {
      try? files.removeItem(at: partial)
      throw failure("Model digest mismatch.")
    }
    try files.moveItem(at: partial, to: local)
  }
}

func transform(_ input: String, _ bundle: String, rules: String, numbers: Bool) throws -> String {
  let src = Array(input.utf8)
  let app = Array(bundle.utf8)
  let replacements = Array(rules.utf8)
  let capacity = max(65536, src.count * 4)
  var dst = [UInt8](repeating: 0, count: capacity)
  let n = aura_output(
    src, src.count, app, app.count, replacements, replacements.count, numbers, &dst, capacity)
  guard n > 0 && n <= capacity else { throw failure("Output was empty or exceeded the buffer.") }
  return String(decoding: dst.prefix(Int(n)), as: UTF8.self)
}

final class Decoder {
  private let lock = NSLock()
  private var active: Process?
  private var cancelled = false
  func cancel() {
    lock.lock()
    defer { lock.unlock() }
    cancelled = true
    if let p = active, p.isRunning { p.terminate() }
  }
  func run(_ executable: String, _ args: [String]) throws -> String {
    let p = Process()
    let stdout = Pipe()
    p.executableURL = Bundle.main.executableURL!.deletingLastPathComponent().appendingPathComponent(
      executable)
    p.arguments = args
    p.currentDirectoryURL = Store.root
    p.environment = [
      "LLVM_PROFILE_FILE": "/dev/null", "HOME": Store.root.path,
      "TMPDIR": Store.root.appendingPathComponent("tmp").path,
      "XDG_CACHE_HOME": Store.root.appendingPathComponent("cache").path, "PATH": "/usr/bin:/bin",
    ]
    p.standardOutput = stdout
    p.standardError = FileHandle.nullDevice
    try lock.withLock {
      if cancelled { throw failure("Cancelled.") }
      try p.run()
      active = p
    }
    defer { lock.withLock { active = nil } }
    let timeout = DispatchWorkItem { [weak self] in self?.cancel() }
    DispatchQueue.global().asyncAfter(
      deadline: .now() + (args.first?.hasSuffix("live") == true ? 360 : 300), execute: timeout)
    defer { timeout.cancel() }
    let data = stdout.fileHandleForReading.readDataToEndOfFile()
    p.waitUntilExit()
    guard p.terminationStatus == 0, !lock.withLock({ cancelled }) else {
      throw failure("Decoder stopped (\(p.terminationStatus)). Check model files or cancel status.")
    }
    return String(decoding: data, as: UTF8.self)
  }
  func decode(_ wav: URL, id: String, language: String = "en", hints: String = "") throws -> String
  {
    let text: String
    let key = Array(id.utf8)
    let engine = aura_decode_route(
      key, key.count, WarmWorker.lifetime > 0, CommandLine.arguments.contains("--benchmark"))
    if engine == 1 { return try gemma(0, "", audio: wav) }
    if engine == 2 || engine == 5 {
      let dir = Model.folder(id)
      guard Model.ready(id) else { throw failure("Missing \(id) weights.") }
      if engine == 5 {
        text = try WarmWorker.shared.perform(wav, lifetime: WarmWorker.lifetime) {
          self.lock.withLock { self.cancelled }
        }
      } else {
        text = try run("recognize", [id, dir.path, wav.path])
      }
    } else {
      let path: URL
      let architecture: String
      if engine == 3 {
        path = Model.weights[id]![0].path
        architecture = "whisper"
      } else {
        guard let model = (Model.catalog + Model.imports).first(where: { $0.id == id }),
          model.installed
        else {
          throw failure("Choose an installed model first.")
        }
        path = model.path
        architecture = model.architecture
      }
      let a = Array(architecture.utf8)
      let l = Array(language.utf8)
      let h = Array(hints.utf8)
      var buffer = [UInt8](repeating: 0, count: 8192)
      let length = aura_args(a, a.count, l, l.count, h, h.count, &buffer, 8192)
      guard length > 0 else { throw failure("Vocabulary is too long.") }
      let options = String(decoding: buffer.prefix(Int(length)), as: UTF8.self).components(
        separatedBy: "\n")
      let result = Store.temp("txt")
      defer { try? files.removeItem(at: result) }
      _ = try run("transcribe", ["-m", path.path] + options + ["-o", result.path, wav.path])
      text = try String(contentsOf: result, encoding: .utf8)
    }
    let output = text.trimmingCharacters(in: .whitespacesAndNewlines)
    guard !output.isEmpty else { throw failure("No speech detected.") }
    return output
  }
}

extension Model {
  static var gemma: URL {
    Model.weights["gemma"]![0].path
  }
  static var grammar: URL {
    Model.weights["grammar"]![0].path
  }
  static var imports: [Model] {
    let folder = Store.root.appendingPathComponent("models")
    let entries =
      (try? files.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil)) ?? []
    return entries.compactMap { file in
      guard file.pathExtension == "json", file.lastPathComponent.hasPrefix("custom-"),
        let data = try? Data(contentsOf: file),
        let row = try? JSONDecoder().decode(Model.self, from: data),
        row.sha256.range(of: "^[0-9a-f]{64}$", options: .regularExpression) != nil,
        row.localName == nil, row.id == "custom-" + row.sha256, row.filename == row.sha256 + ".gguf"
      else { return nil }
      return row
    }
  }
  static func inspect(_ file: URL) throws -> String {
    let handle = try FileHandle(forReadingFrom: file)
    defer { try? handle.close() }
    let length = try handle.seekToEnd()
    try handle.seek(toOffset: 0)
    let header = try handle.read(upToCount: 16 * 1024 * 1024) ?? Data()
    var dst = [UInt8](repeating: 0, count: 64)
    let n = header.withUnsafeBytes {
      aura_arch($0.bindMemory(to: UInt8.self).baseAddress, $0.count, length, &dst, 64)
    }
    guard n > 0 else {
      throw failure("Expected a supported GGUF speech model with a header under 16 MiB.")
    }
    return String(decoding: dst.prefix(Int(n)), as: UTF8.self)
  }
  static func importFile(_ source: URL) throws -> Model {
    let info = try source.resourceValues(forKeys: [
      .isRegularFileKey, .isSymbolicLinkKey, .fileSizeKey,
    ])
    guard info.isRegularFile == true, info.isSymbolicLink != true, let size = info.fileSize else {
      throw failure("Choose a regular model file.")
    }
    let architecture = try inspect(source)
    let hash = try Store.hash(source)
    let row = Model(
      id: "custom-" + hash, name: source.deletingPathExtension().lastPathComponent,
      architecture: architecture,
      repo: "", revision: "", filename: hash + ".gguf", sha256: hash, bytes: size)
    if !row.installed {
      let temp = Store.temp("gguf")
      defer { try? files.removeItem(at: temp) }
      try files.copyItem(at: source, to: temp)
      guard try Store.hash(temp) == hash, try inspect(temp) == architecture else {
        throw failure("Source changed during import.")
      }
      try files.moveItem(at: temp, to: row.local)
    }
    try JSONEncoder().encode(row).write(
      to: row.local.deletingLastPathComponent().appendingPathComponent(row.id + ".json"),
      options: .atomic)
    return row
  }
}

extension Decoder {
  func gemma(_ kind: UInt32, _ text: String, target: String = "", audio: URL? = nil) throws
    -> String
  {
    let model =
      audio == nil && files.fileExists(atPath: Model.grammar.path) ? Model.grammar : Model.gemma
    guard files.fileExists(atPath: model.path) else {
      throw failure("Install local Gemma weights before using this command.")
    }
    let src = Array(text.utf8)
    let lang = Array(target.utf8)
    var prompt = [UInt8](repeating: 0, count: 32768)
    let length = aura_prompt(kind, src, src.count, lang, lang.count, &prompt, 32768)
    guard length > 0 else { throw failure("Selection exceeds the local prompt limit.") }
    var content = [[String: String]]()
    if let audio {
      content.append(["type": "audio", "blob": try Data(contentsOf: audio).base64EncodedString()])
    }
    content.append([
      "type": "text", "text": String(decoding: prompt.prefix(Int(length)), as: UTF8.self),
    ])
    let input = Store.temp("json")
    defer { try? files.removeItem(at: input) }
    try JSONSerialization.data(withJSONObject: ["role": "user", "content": content]).write(
      to: input, options: .atomic)
    let response = try run(
      "gemma",
      [
        audio == nil ? "text" : "audio", model.path, input.path,
        Store.root.appendingPathComponent("cache").path,
      ])
    let json = try JSONSerialization.jsonObject(with: Data(response.utf8)) as? [String: Any]
    let parts = json?["content"] as? [[String: Any]]
    let answer =
      (parts?.compactMap { $0["text"] as? String }.joined() ?? json?["content"] as? String ?? "")
      .trimmingCharacters(in: .whitespacesAndNewlines)
    guard !answer.isEmpty else { throw failure("Empty local response.") }
    let bytes = Array(answer.utf8)
    let capacity = max(bytes.count, src.count) + 16
    var out = [UInt8](repeating: 0, count: capacity)
    let n = aura_reply(kind, bytes, bytes.count, src, src.count, &out, capacity)
    guard n > 0 else { throw failure("Model returned no usable text.") }
    return String(decoding: out.prefix(Int(n)), as: UTF8.self)
  }
}

// A private per-session worker tails the growing PCM file. The explicit marker
// follows recorder.stop(), so a short final buffer can never be lost.
final class LiveSession {
  let decoder = Decoder()
  let preview: URL
  private let marker: URL
  private let queue = DispatchQueue(label: "com.aurascribe.blood.live")
  private var output: Result<String, Error>?
  init(_ wav: URL, id: String) {
    preview = wav.appendingPathExtension("live")
    marker = wav.appendingPathExtension("done")
    let folder = Model.folder(id)
    queue.async {
      self.output = Result {
        try self.decoder.run(
          "recognize", [id == "moonshine" ? "moonlive" : "live", folder.path, wav.path])
      }
    }
  }
  func finalText() throws -> String {
    do { try Data().write(to: marker, options: .atomic) } catch {
      decoder.cancel()
      throw error
    }
    let result = try queue.sync { try output?.get() ?? "" }.trimmingCharacters(
      in: .whitespacesAndNewlines)
    guard !result.isEmpty else { throw failure("No speech detected.") }
    return result
  }
  deinit {
    for path in [marker, preview, preview.appendingPathExtension("next")] {
      try? files.removeItem(at: path)
    }
  }
}

extension Decoder {
  func preview(_ source: URL, id: String, language: String, hints: String) throws -> String {
    var bytes = try Data(contentsOf: source)
    let size = bytes.withUnsafeMutableBytes {
      aura_snapshot($0.bindMemory(to: UInt8.self).baseAddress, $0.count)
    }
    guard size > 0 else { throw failure("Incomplete audio frame.") }
    let temp = Store.temp("wav")
    defer { try? files.removeItem(at: temp) }
    try bytes.prefix(Int(size)).write(to: temp)
    return try decode(temp, id: id, language: language, hints: hints)
  }
}
