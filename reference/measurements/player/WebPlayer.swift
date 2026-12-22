import AppKit
import WebKit
import ScreenCaptureKit
import UniformTypeIdentifiers
import ImageIO

struct ProbeError: Error { let message: String }
typealias Values = [String: Any]

@MainActor final class ProbeWindow: NSWindow {
    override var canBecomeKey: Bool { true }
}

@MainActor func probe(movie: URL, out: URL, args: [String]) async throws {
    let width = args.dropFirst(3).compactMap { Int($0) }.first ?? 856
    guard (160...4096).contains(width) else { throw ProbeError(message: "Invalid width") }
    let frame = NSRect(x: 0, y: 0, width: width, height: Int((Double(width) * 480 / 856).rounded()))
    let window = ProbeWindow(contentRect: frame, styleMask: .borderless, backing: .buffered, defer: false)
    let webConfig = WKWebViewConfiguration()
    webConfig.preferences.isElementFullscreenEnabled = true
    webConfig.websiteDataStore = .nonPersistent()
    webConfig.mediaTypesRequiringUserActionForPlayback = []
    let view = WKWebView(frame: frame, configuration: webConfig)
    window.contentView = view
    window.colorSpace = .sRGB
    window.appearance = NSAppearance(named: args.contains("--dark") ? .darkAqua : .aqua)
    window.acceptsMouseMovedEvents = true
    window.center()
    NSApp.activate(ignoringOtherApps: true)
    window.makeKeyAndOrderFront(nil)
    window.makeFirstResponder(view)
    window.display()
    let html = """
        <!DOCTYPE html><style>*{margin:0} video{width:100vw;height:100vh;display:block;background:black}</style>
        <video controls preload="auto" src="sample.mp4"></video>
        <script>let v=document.querySelector('video'); v.volume=.65;
        v.onloadedmetadata=()=>{v.currentTime=36};</script>
        """
    let doc = out.appendingPathComponent("player.html")
    let clip = out.appendingPathComponent("sample.mp4")
    try FileManager.default.copyItem(at: movie, to: clip)
    defer {
        try? FileManager.default.removeItem(at: clip)
        try? FileManager.default.removeItem(at: doc)
    }
    try html.write(to: doc, atomically: true, encoding: .utf8)
    view.loadFileURL(doc, allowingReadAccessTo: out)
    for _ in 0..<80 {
        try await Task.sleep(for: .milliseconds(100))
        if let ready = try? await view.evaluateJavaScript("v.readyState>=2 && !v.seeking && v.currentTime>=35") as? Bool, ready { break }
    }
    guard try await view.evaluateJavaScript("v.readyState>=2 && !v.seeking && v.currentTime>=35") as? Bool == true
    else { throw ProbeError(message: "Video not ready") }
    try await Task.sleep(for: .milliseconds(350))
    let scale = window.backingScaleFactor
    let list = try await SCShareableContent.currentProcess
    guard let host = list.windows.first(where: { $0.windowID == window.windowNumber })
    else { throw ProbeError(message: "Window unavailable") }
    let filter = SCContentFilter(desktopIndependentWindow: host)
    let config = SCStreamConfiguration()
    config.showsCursor = false
    config.width = Int(window.frame.width * scale)
    config.height = Int(window.frame.height * scale)
    config.ignoreShadowsSingleWindow = true
    config.colorSpaceName = CGColorSpace.sRGB
    config.pixelFormat = kCVPixelFormatType_32BGRA
    func screenshot(_ name: String) async throws {
        let img = try await SCScreenshotManager.captureImage(contentFilter: filter, configuration: config)
        guard let dest = CGImageDestinationCreateWithURL(out.appendingPathComponent(name+".png") as CFURL, UTType.png.identifier as CFString, 1, nil)
        else { throw ProbeError(message: "PNG destination unavailable") }
        CGImageDestinationAddImage(dest, img, nil)
        guard CGImageDestinationFinalize(dest) else { throw ProbeError(message: "PNG write failed") }
        let record: Values = [
            "os": ProcessInfo.processInfo.operatingSystemVersionString,
            "scale": scale, "appearance": args.contains("--dark") ? "dark" : "light",
            "key": window.isKeyWindow, "controlStyle": "video controls",
            "capture": "ScreenCaptureKit sRGB", "width": img.width, "height": img.height,
            "video": try await view.evaluateJavaScript("({position:v.currentTime,duration:v.duration,paused:v.paused,rate:v.playbackRate,volume:v.volume,muted:v.muted,controls:v.controls,fullscreen: document.fullscreenEnabled,agent:navigator.userAgent})") as Any,
            "reduceMotion": NSWorkspace.shared.accessibilityDisplayShouldReduceMotion,
            "reduceTransparency": NSWorkspace.shared.accessibilityDisplayShouldReduceTransparency,
            "increaseContrast": NSWorkspace.shared.accessibilityDisplayShouldIncreaseContrast,
            "timestamp": ISO8601DateFormatter().string(from: Date())]
        let data = try JSONSerialization.data(withJSONObject: record, options: [.prettyPrinted,.sortedKeys])
        try data.write(to: out.appendingPathComponent(name+".json"))
    }
    func move(_ x: Int) {
        if let event = NSEvent.mouseEvent(with: .mouseMoved, location: NSPoint(x: width / 2 + x, y: Int(frame.midY)), modifierFlags: [], timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber, context: nil, eventNumber: 1, clickCount: 0, pressure: 0) {
            window.sendEvent(event)
            view.mouseMoved(with: event)
        }
    }
    move(0)
    try await Task.sleep(for: .milliseconds(400))
    try await screenshot("paused")
    _ = try await view.evaluateJavaScript("v.play(); true")
    try await Task.sleep(for: .milliseconds(150))
    move(4)
    try await Task.sleep(for: .milliseconds(350))
    try await screenshot("playing")
    if args.contains("--idle") {
        try await Task.sleep(for: .seconds(5))
        try await screenshot("idle")
    }
    _ = try await view.evaluateJavaScript("v.pause(); v.currentTime = 36; true")
    move(2)
    try await Task.sleep(for: .milliseconds(400))
    try await screenshot("afterPause")
    if args.contains("--idle") {
        _ = try await view.evaluateJavaScript("v.controls = false; true")
        try await Task.sleep(for: .milliseconds(600))
        try await screenshot("noControls")
    }
}
@main enum Main {
    @MainActor static func main() {
        let app = NSApplication.shared
        app.setActivationPolicy(.regular)
        let args = CommandLine.arguments
        guard args.count >= 3 else { print("Specify a video and new output directory"); exit(1) }
        let out = URL(fileURLWithPath: args[2])
        Task { @MainActor in
            do {
                try FileManager.default.createDirectory(at: out, withIntermediateDirectories: false)
                try await probe(movie: URL(fileURLWithPath: args[1]), out: out, args: args)
                exit(0)
            } catch { print(error); exit(1) }
        }
        app.run()
    }
}
