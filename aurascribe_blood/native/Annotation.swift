import Cocoa

// Retain the original capture unchanged. All points are expressed in image space.
final class InkView: NSView {
  let image: NSImage
  var lines: [[NSPoint]] = []
  var color = NSColor.systemRed
  init(_ image: NSImage) {
    self.image = image
    let scale = min(1, 720 / image.size.width, 420 / image.size.height)
    super.init(
      frame: NSRect(x: 0, y: 0, width: image.size.width * scale, height: image.size.height * scale))
  }
  required init?(coder: NSCoder) { nil }
  override var acceptsFirstResponder: Bool { true }
  func point(_ event: NSEvent) -> NSPoint {
    let pos = convert(event.locationInWindow, from: nil)
    return NSPoint(
      x: pos.x * image.size.width / bounds.width, y: pos.y * image.size.height / bounds.height)
  }
  override func mouseDown(with event: NSEvent) { lines.append([point(event)]) }
  override func mouseDragged(with event: NSEvent) {
    guard !lines.isEmpty else { return }
    lines[lines.count - 1].append(point(event))
    needsDisplay = true
  }
  @objc func undoLine() {
    _ = lines.popLast()
    needsDisplay = true
  }
  func paint() {
    image.draw(in: NSRect(origin: .zero, size: image.size))
    color.setStroke()
    for points in lines where points.count > 1 {
      let stroke = NSBezierPath()
      stroke.lineWidth = 3 * image.size.width / bounds.width
      stroke.lineCapStyle = .round
      stroke.lineJoinStyle = .round
      stroke.move(to: points[0])
      for p in points.dropFirst() { stroke.line(to: p) }
      stroke.stroke()
    }
  }
  override func draw(_ dirtyRect: NSRect) {
    NSGraphicsContext.saveGraphicsState()
    let t = NSAffineTransform()
    t.scaleX(by: bounds.width / image.size.width, yBy: bounds.height / image.size.height)
    t.concat()
    paint()
    NSGraphicsContext.restoreGraphicsState()
  }
  func export(_ url: URL) throws {
    guard let source = image.representations.first,
      let rep = NSBitmapImageRep(
        bitmapDataPlanes: nil, pixelsWide: source.pixelsWide, pixelsHigh: source.pixelsHigh,
        bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
        colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0),
      let context = NSGraphicsContext(bitmapImageRep: rep)
    else { throw failure("Cannot allocate annotation image.") }
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = context
    context.cgContext.scaleBy(
      x: CGFloat(source.pixelsWide) / image.size.width,
      y: CGFloat(source.pixelsHigh) / image.size.height)
    paint()
    NSGraphicsContext.restoreGraphicsState()
    guard let bytes = rep.representation(using: .png, properties: [:]) else {
      throw failure("PNG export failed.")
    }
    try bytes.write(to: url, options: .atomic)
  }
}
extension App {
  @objc(bloodAnnotate:notes:) func annotate(_ file: URL, _ ocr: String) {
    guard let image = NSImage(contentsOf: file), image.size.width > 0, image.size.height > 0 else {
      report("Cannot read capture.")
      return
    }
    let view = InkView(image)
    let strokes = file.deletingPathExtension().appendingPathExtension("strokes.json")
    if let data = try? Data(contentsOf: strokes),
      let lines = try? JSONDecoder().decode([[NSPoint]].self, from: data)
    {
      view.lines = lines
    }
    NSApp.activate(ignoringOtherApps: true)
    let stem = file.deletingPathExtension()
    if aura_mark(handle(view), view.frame.width, view.frame.height) {
      do {
        try view.export(stem.appendingPathExtension("annotated.png"))
        try JSONEncoder().encode(view.lines).write(to: strokes, options: .atomic)
      } catch {
        report(error.localizedDescription)
      }
    }
    viewer("Capture notes", ocr, stem.appendingPathExtension("md"))
    NSWorkspace.shared.activateFileViewerSelecting([file])
  }
}
