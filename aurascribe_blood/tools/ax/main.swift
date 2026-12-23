// Guarded integration probe. The only eligible target is the child editor below.
import Cocoa

let app = NSApplication.shared
let args = CommandLine.arguments
let fm = FileManager.default
let root = URL(fileURLWithPath:args[1])
let token = "AuraScribe probe "+root.lastPathComponent
let ready = root.appendingPathComponent("ready")
let done = root.appendingPathComponent("inserted")
let change = root.appendingPathComponent("change")
let changed = root.appendingPathComponent("changed")
let finished = root.appendingPathComponent("finished")
enum Store { static let root = URL(fileURLWithPath:CommandLine.arguments[1]) }

func mark(_ url:URL) { try! Data().write(to:url,options:.atomic) }
func exists(_ url:URL) -> Bool { fm.fileExists(atPath:url.path) }
if args.count == 3 {
    app.setActivationPolicy(.regular)
    let w = NSWindow(contentRect:NSRect(x:0,y:0,width:420,height:170),styleMask:[.titled],backing:.buffered,defer:false)
    w.title = "AuraScribe insertion test"
    let a = NSTextView(frame:NSRect(x:8,y:89,width:404,height:70))
    let b = NSTextView(frame:NSRect(x:8,y:8,width:404,height:70))
    for field in [a,b] { field.isRichText = false; w.contentView?.addSubview(field) }
    let menu = NSMenu(), edit = NSMenu()
    menu.addItem(withTitle:"Edit",action:nil,keyEquivalent:"").submenu = edit
    edit.addItem(withTitle:"Paste",action:#selector(NSText.paste(_:)),keyEquivalent:"v")
    app.mainMenu = menu
    DispatchQueue.main.async {
        w.center(); app.activate(ignoringOtherApps:true)
        w.makeKeyAndOrderFront(nil); w.makeFirstResponder(a)
    }
    let timer = Timer.scheduledTimer(withTimeInterval:0.05,repeats:true) { _ in
        if w.isKeyWindow && w.firstResponder === a && !exists(ready) { mark(ready) }
        if a.string == token && !exists(done) { mark(done) }
        if exists(change) && !exists(changed) { w.makeFirstResponder(b); mark(changed) }
        if exists(finished) { exit(b.string.isEmpty && a.string == token ? 0 : 2) }
    }
    DispatchQueue.main.asyncAfter(deadline:.now()+12) { exit(3) }
    withExtendedLifetime((w,timer)) { app.run() }
} else {
    guard AXIsProcessTrusted() else { print("No Accessibility grant for this test host"); exit(4) }
    app.setActivationPolicy(.accessory)
    let child = Process()
    child.executableURL = URL(fileURLWithPath:args[0]).standardizedFileURL
    child.arguments = [root.path,"editor"]
    try child.run()
    let ax = AccessibilityPlugin()
    var started = false, switched = false
    func stop(_ status:Int32) -> Never {
        if child.isRunning { child.terminate() }
        exit(status)
    }
    func target() -> Bool {
        NSWorkspace.shared.frontmostApplication?.processIdentifier == child.processIdentifier && child.isRunning
    }
    let timer = Timer.scheduledTimer(withTimeInterval:0.1,repeats:true) { _ in
        if !started && exists(ready) && target() {
            started = true
            ax.call("beginDictationTarget")
            guard target() else { stop(5) }
            ax.call("insertText",["text":token,"restoreClipboard":true]) { response in
                guard !(response is Problem),exists(done),target() else { stop(6) }
                print("Pinned insertion delivered to the temporary editor")
                mark(change)
            }
        }
        if !switched && exists(changed) {
            switched = true
            guard target() else { stop(7) }
            ax.call("insertText",["text":token]) { result in
                guard (result as? Problem)?.code == "TARGET_CHANGED" else { stop(8) }
                mark(finished)
                child.waitUntilExit()
                print("Second field rejected after focus change")
                exit(child.terminationStatus)
            }
        }
    }
    DispatchQueue.main.asyncAfter(deadline:.now()+10) { stop(9) }
    withExtendedLifetime(timer) { app.run() }
}
