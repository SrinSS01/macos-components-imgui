// swift reference/measurements/window.swift
// Briefly presents a new reference window. No screenshots of other content.
import AppKit

let app = NSApplication.shared
app.setActivationPolicy(.regular)
let win = NSWindow(contentRect: NSRect(x: 140, y: 170, width: 630, height: 360),
                   styleMask: [.closable, .titled, .resizable, .miniaturizable],
                   backing: .buffered, defer: false)
win.title = "Open"
func inspect(_ label: String) {
    win.display()
    print(label, "key", win.isKeyWindow, "scale", win.backingScaleFactor,
          "frame", win.frame, "layout", win.contentLayoutRect)
    for style: NSWindow.ButtonType in [.closeButton, .miniaturizeButton, .zoomButton] {
        guard let b = win.standardWindowButton(style),
              let rep = b.bitmapImageRepForCachingDisplay(in: b.bounds) else {
            fatalError("Missing standard window button")
        }
        print(style, "window coordinates", b.convert(b.bounds, to: nil))
        b.cacheDisplay(in: b.bounds, to: rep)
        for x in [0, 1, 7] {
            if let c = rep.colorAt(x: x, y: 7)?.usingColorSpace(.sRGB) {
                let rgb = [c.redComponent, c.greenComponent, c.blueComponent]
                print(x, 7, "sRGB", rgb.map { Int(($0*255).rounded()) }, "alpha", c.alphaComponent)
            }
        }
    }
}
print(ProcessInfo.processInfo.operatingSystemVersionString)
print("Menu bar thickness", NSStatusBar.system.thickness)
win.appearance = NSAppearance(named: .aqua)
inspect("Plain")
win.toolbar = NSToolbar(identifier: "Open")
win.toolbarStyle = .unified
inspect("Unified")
DispatchQueue.main.async {
    app.activate(ignoringOtherApps: true)
    win.makeKeyAndOrderFront(nil)
    DispatchQueue.main.asyncAfter(deadline: .now() + 0.45) {
        guard win.isKeyWindow else { fatalError("Probe did not receive focus") }
        inspect("Unified")
        win.appearance = NSAppearance(named: .darkAqua)
        inspect("Unified dark")
        app.terminate(nil)
    }
}
app.run()
