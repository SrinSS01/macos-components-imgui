import AVKit
import AVFoundation
import AppKit
import ScreenCaptureKit
import UniformTypeIdentifiers
import ImageIO

struct ProbeError: Error { let message: String }
typealias Values = [String: Any]

@MainActor final class ProbeWindow: NSWindow {
    override var canBecomeKey: Bool { true }
}

@MainActor func probe(movie: URL, out: URL, args: [String]) async throws {
    let frame = NSRect(x: 0, y: 0, width: 856, height: 480)
    let window = ProbeWindow(contentRect: frame, styleMask: .borderless, backing: .buffered, defer: false)
    let view = AVPlayerView(frame: frame)
    let player = AVPlayer(url: movie)
    player.volume = 0.65
    let inline = args.contains("--inline")
    view.controlsStyle = inline ? .inline : .floating
    view.showsFullScreenToggleButton = true
    view.allowsPictureInPicturePlayback = true
    view.player = player
    window.contentView = view
    window.colorSpace = .sRGB
    window.appearance = NSAppearance(named: args.contains("--dark") ? .darkAqua : .aqua)
    window.acceptsMouseMovedEvents = true
    window.center()
    NSApp.activate(ignoringOtherApps: true)
    window.makeKeyAndOrderFront(nil)
    window.makeFirstResponder(view)
    window.display()
    for _ in 0..<60 {
        if view.isReadyForDisplay { break }
        try await Task.sleep(for: .milliseconds(100))
    }
    guard view.isReadyForDisplay else { throw ProbeError(message: "Video not ready") }
    await player.seek(to: CMTime(seconds: 36, preferredTimescale: 600), toleranceBefore: .zero, toleranceAfter: .zero)
    try await Task.sleep(for: .milliseconds(450))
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
    func frames(_ v: NSView) -> [Values] {
        guard !v.isHidden, v.alphaValue > 0 else { return [] }
        let r = v.convert(v.bounds, to: nil)
        var fields: Values = ["type": String(describing: type(of: v)), "frame": [r.minX, frame.height-r.maxY, r.width, r.height]]
        if let button = v as? NSButton {
            fields["enabled"] = button.isEnabled
            fields["label"] = button.accessibilityLabel()
        }
        if let text = v as? NSTextField { fields["text"] = text.stringValue }
        return [fields] + v.subviews.flatMap { frames($0) }
    }
    func screenshot(_ name: String) async throws {
        let img = try await SCScreenshotManager.captureImage(contentFilter: filter, configuration: config)
        guard let dest = CGImageDestinationCreateWithURL(out.appendingPathComponent(name+".png") as CFURL, UTType.png.identifier as CFString, 1, nil)
        else { throw ProbeError(message: "PNG destination unavailable") }
        CGImageDestinationAddImage(dest, img, nil)
        guard CGImageDestinationFinalize(dest) else { throw ProbeError(message: "PNG write failed") }
        let record: Values = [
            "os": ProcessInfo.processInfo.operatingSystemVersionString,
            "scale": scale, "appearance": args.contains("--dark") ? "dark" : "light",
            "key": window.isKeyWindow, "controlStyle": inline ? "inline" : "floating",
            "capture": "ScreenCaptureKit sRGB", "width": img.width, "height": img.height,
            "position": player.currentTime().seconds, "duration": player.currentItem!.duration.seconds,
            "rate": player.rate, "volume": player.volume, "muted": player.isMuted,
            "reduceMotion": NSWorkspace.shared.accessibilityDisplayShouldReduceMotion,
            "reduceTransparency": NSWorkspace.shared.accessibilityDisplayShouldReduceTransparency,
            "increaseContrast": NSWorkspace.shared.accessibilityDisplayShouldIncreaseContrast,
            "timestamp": ISO8601DateFormatter().string(from: Date()), "views": frames(view)]
        let data = try JSONSerialization.data(withJSONObject: record, options: [.prettyPrinted,.sortedKeys])
        try data.write(to: out.appendingPathComponent(name+".json"))
    }
    func move() {
        if let event = NSEvent.mouseEvent(with: .mouseMoved, location: NSPoint(x: 428, y: 170), modifierFlags: [], timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber, context: nil, eventNumber: 1, clickCount: 0, pressure: 0) {
            window.sendEvent(event)
            view.mouseMoved(with: event)
        }
    }
    move()
    try await Task.sleep(for: .milliseconds(400))
    try await screenshot("paused")
    player.play()
    move()
    try await Task.sleep(for: .milliseconds(450))
    try await screenshot("playing")
    player.pause()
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
