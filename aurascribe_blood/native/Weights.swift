import Cocoa

extension Model {
  static let weights = try! JSONDecoder().decode(
    [String: [Model]].self, from: Data(contentsOf: resources.appendingPathComponent("weights.json"))
  )
  static var speechIDs: [String] {
    var b = [UInt8](repeating: 0, count: 256)
    let n = aura_catalog(&b, 256)
    return String(decoding: b.prefix(Int(n)), as: UTF8.self).components(separatedBy: "|")
  }
  static func engine(_ id: String) -> UInt32 {
    let bytes = Array(id.utf8)
    return aura_engine(bytes, bytes.count)
  }
  static func folder(_ id: String) -> URL {
    let group = weights[id]!
    let base = group[0].architecture
    let shared = Store.shared.appendingPathComponent("models/" + base)
    return group.allSatisfy({ $0.sharedInstalled })
      ? shared : Store.root.appendingPathComponent("models/" + base)
  }
  var sharedFile: URL {
    Store.shared.appendingPathComponent("models/" + architecture + "/" + (localName ?? filename))
  }
  var sharedInstalled: Bool {
    (try? sharedFile.resourceValues(forKeys: [.fileSizeKey]).fileSize) == bytes
  }
  static func ready(_ id: String) -> Bool {
    guard let group = weights[id] else { return false }
    return group.allSatisfy(\.sharedInstalled)
      || group.allSatisfy {
        (try? $0.local.resourceValues(forKeys: [.fileSizeKey]).fileSize) == $0.bytes
      }
  }
}

extension App {
  @objc func credentials() { aura_credentials(handle(self)) }
  @objc(bloodToken:) func saveToken(_ token: String) {
    if CommandLine.arguments.contains("--ui-test") { exit(11) }
    ax.call("writeHfToken", token.trimmingCharacters(in: .whitespacesAndNewlines)) {
      if let error = $0 as? Problem { self.report(error.localizedDescription) }
    }
  }
  @objc(bloodInstall:) func select(_ id: String) {
    guard !busy, download == nil else { return }
    let group = Model.weights[id] ?? Model.catalog.filter { $0.id == id }
    let input = Array(id.utf8)
    let pending = group.filter { !$0.installed }
    guard let first = pending.first else {
      if !group.isEmpty || availableModels.contains(id) {
        aura_model_ready(handle(self), input, input.count)
      }
      return
    }
    let size = pending.reduce(0) { $0 + $1.bytes }
    let title = first.name as NSString
    guard
      withExtendedLifetime(title, { aura_model_consent(handle(self), handle(title), UInt64(size)) })
    else { return }
    var token = ""
    if first.repo.hasPrefix("litert-community/") {
      ax.call("readHfToken") { token = $0 as? String ?? "" }
    }
    download = Task { @MainActor in
      defer {
        self.download = nil
        self.setIcon()
      }
      do {
        for m in pending {
          try Task.checkCancellation()
          try await m.download(token: token)
        }
        guard group.allSatisfy(\.installed) else { throw failure("Incomplete model.") }
        aura_model_ready(handle(self), input, input.count)
      } catch {
        self.message = "Download stopped"
        self.report(error.localizedDescription)
      }
    }
  }
}
