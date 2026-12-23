import Foundation

// One private Moonshine process, serialized per-request leases. The helper
// exits on parent death. Cancellation never targets another decoder's lease.
final class WarmWorker {
  static let shared = WarmWorker()
  private let queue = DispatchQueue(label: "com.aurascribe.blood.warm")
  private let pressure = DispatchSource.makeMemoryPressureSource(
    eventMask: [.warning, .critical], queue: .global())
  private var worker: Process?, directory: URL?, expiry: DispatchWorkItem?
  private var generation = 0
  static var lifetime: Int {
    let choice = Array((prefs.string(forKey: "idle") ?? "").utf8)
    return Int(aura_idle(choice, choice.count))
  }
  init() {
    pressure.setEventHandler { [weak self] in self?.release() }
    pressure.resume()
  }
  private func close() {
    expiry?.cancel()
    if let worker, worker.isRunning {
      worker.terminate()
      worker.waitUntilExit()
    }
    if let directory { try? files.removeItem(at: directory) }
    worker = nil
    directory = nil
  }
  func release() { queue.async { self.close() } }
  var isReleased: Bool { queue.sync { worker == nil && directory == nil } }
  func shutdown() { queue.sync { close() } }
  func preload() {
    guard Self.lifetime > 0, Model.ready("moonshine") else { return }
    DispatchQueue.global(qos: .utility).async {
      _ = try? self.perform(nil, lifetime: Self.lifetime) { false }
    }
  }
  func perform(_ input: URL?, lifetime: Int, cancelled: () -> Bool) throws -> String {
    try queue.sync {
      generation += 1
      let lease = generation
      expiry?.cancel()
      do {
        if worker?.isRunning != true {
          close()
          let dir = Store.temp("session")
          try files.createDirectory(
            at: dir, withIntermediateDirectories: false, attributes: [.posixPermissions: 0o700])
          directory = dir
          let process = Process()
          process.executableURL = Bundle.main.executableURL!.deletingLastPathComponent()
            .appendingPathComponent("recognize")
          process.arguments = ["warm", Model.folder("moonshine").path, dir.path]
          process.currentDirectoryURL = dir
          process.environment = [
            "HOME": Store.root.path, "TMPDIR": dir.path,
            "XDG_CACHE_HOME": Store.root.appendingPathComponent("cache").path,
          ]
          process.standardError = FileHandle.nullDevice
          try process.run()
          worker = process
        }
        guard let directory else { throw failure("Worker unavailable.") }
        let deadline = ProcessInfo.processInfo.systemUptime + 180
        func wait(_ file: URL) throws {
          while !files.fileExists(atPath: file.path) {
            guard !cancelled(), worker?.isRunning == true,
              ProcessInfo.processInfo.systemUptime < deadline
            else {
              throw failure("Moonshine worker stopped or timed out.")
            }
            Thread.sleep(forTimeInterval: 0.01)
          }
        }
        try wait(directory.appendingPathComponent("ready"))
        var text = ""
        if let input {
          let copy = directory.appendingPathComponent("input.tmp")
          try files.copyItem(at: input, to: copy)
          try files.moveItem(at: copy, to: directory.appendingPathComponent("input.wav"))
          let result = directory.appendingPathComponent("result")
          try wait(result)
          text = try String(contentsOf: result, encoding: .utf8)
          try files.removeItem(at: result)
        }
        let item = DispatchWorkItem { [weak self] in
          if self?.generation == lease { self?.close() }
        }
        expiry = item
        queue.asyncAfter(deadline: .now() + Double(lifetime), execute: item)
        return text
      } catch {
        close()
        throw error
      }
    }
  }
}
