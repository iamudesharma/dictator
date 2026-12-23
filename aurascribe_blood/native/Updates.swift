import Cocoa

struct Release: Decodable {
  struct Asset: Decodable {
    let name, browser_download_url: String
    let digest: String?
    let size: Int
  }
  let tag_name: String
  let draft, prerelease: Bool
  let assets: [Asset]

  func candidate(after current: String) -> Asset? {
    assets.first { item in
      let data: NSDictionary = [
        "tag": tag_name, "current": current, "name": item.name, "url": item.browser_download_url,
        "size": item.size, "digest": item.digest ?? "", "draft": draft, "preview": prerelease,
      ]
      return withExtendedLifetime(data) { aura_release(handle(data)) }
    }
  }
}
extension App {
  @objc(bloodRevealUpdate:) func revealUpdate(_ file: URL) {
    NSWorkspace.shared.activateFileViewerSelecting([file])
  }
  @objc(bloodApplyUpdate:) func applyUpdate(_ file: URL) { installRelease(file) }
  @objc func checkAtLaunch() { checkRelease(manual: false) }
  @objc func manualCheck() { checkRelease(manual: true) }
  func checkRelease(manual: Bool) {
    guard !checking else { return }
    checking = true
    Task { @MainActor in
      defer { self.checking = false }
      do {
        let client = URLSession(configuration: .ephemeral)
        let (data, response) = try await client.data(
          from: URL(string: "https://api.github.com/repos/iamudesharma/dictator/releases/latest")!)
        guard (response as? HTTPURLResponse)?.statusCode == 200 else {
          throw failure("Could not check the release feed.")
        }
        let latest = try JSONDecoder().decode(Release.self, from: data)
        let version = Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? "0"
        let candidate = latest.candidate(after: version)
        let name = candidate?.name as NSString?
        let action = withExtendedLifetime(name) {
          aura_offer(handle(self), manual, name.map(handle) ?? 0)
        }
        guard action != 0, let asset = candidate else { return }
        let (temp, result) = try await client.download(
          from: URL(string: asset.browser_download_url)!)
        guard (result as? HTTPURLResponse)?.statusCode == 200,
          try temp.resourceValues(forKeys: [.fileSizeKey]).fileSize == asset.size,
          "sha256:" + (try Store.hash(temp)) == asset.digest
        else { throw failure("Update verification failed.") }
        let dest = Store.root.appendingPathComponent("updates")
        try files.createDirectory(at: dest, withIntermediateDirectories: true)
        let file = dest.appendingPathComponent(asset.name)
        if files.fileExists(atPath: file.path) {
          guard "sha256:" + (try Store.hash(file)) == asset.digest else {
            throw failure("An existing file differs from the verified release.")
          }
        } else {
          try files.moveItem(at: temp, to: file)
        }
        let url = file as NSURL
        withExtendedLifetime(url) { aura_downloaded(handle(self), action, handle(url)) }
      } catch { if manual { self.report(error.localizedDescription) } }
    }
  }
}
