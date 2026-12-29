import SwiftUI
import AppKit
import ScreenCaptureKit

@MainActor final class PresentationState: ObservableObject {
    @Published var showing = false
}

// Only the probe's own content area, including the compositor's sheet animation.
final class MotionCapture: NSObject, SCStreamOutput, @unchecked Sendable {
    let queue = DispatchQueue(label: "macui.dialog")
    var frames = Data()
    var times: [Double] = []

    func stream(_ stream: SCStream, didOutputSampleBuffer sample: CMSampleBuffer,
                of type: SCStreamOutputType) {
        guard sample.isValid, let image = sample.imageBuffer,
              let info = (CMSampleBufferGetSampleAttachmentsArray(sample, createIfNecessary: false)
                          as? [[SCStreamFrameInfo: Any]])?.first,
              info[.status] as? Int == SCFrameStatus.complete.rawValue else { return }
        CVPixelBufferLockBaseAddress(image, .readOnly)
        defer { CVPixelBufferUnlockBaseAddress(image, .readOnly) }
        guard let base = CVPixelBufferGetBaseAddress(image) else { return }
        times.append(sample.presentationTimeStamp.seconds)
        for y in 0..<CVPixelBufferGetHeight(image) {
            let row = base.advanced(by: y * CVPixelBufferGetBytesPerRow(image))
            frames.append(row.assumingMemoryBound(to: UInt8.self),
                          count: 4 * CVPixelBufferGetWidth(image))
        }
    }

    @MainActor func record(_ window: NSWindow, _ state: PresentationState) async throws {
        let args = CommandLine.arguments
        let content = try await SCShareableContent.currentProcess
        guard let screen = NSScreen.screens.first, screen.frame.contains(window.frame),
              let display = content.displays.first(where: { $0.displayID == CGMainDisplayID() }),
              let app = content.applications.first(where: { $0.processID == getpid() }) else { exit(3) }
        let filter = SCContentFilter(display: display, including: [app], exceptingWindows: [])
        let chart = window.contentRect(forFrameRect: window.frame)
        let config = SCStreamConfiguration()
        config.sourceRect = CGRect(x: chart.minX, y: screen.frame.maxY-chart.maxY, width: 480, height: 360)
        config.showsCursor = false
        config.width = Int(480 * window.backingScaleFactor)
        config.height = Int(360 * window.backingScaleFactor)
        config.colorSpaceName = CGColorSpace.sRGB
        config.minimumFrameInterval = CMTime(value: 1, timescale: 120)
        config.pixelFormat = kCVPixelFormatType_32BGRA
        let stream = SCStream(filter: filter, configuration: config, delegate: nil)
        try stream.addStreamOutput(self, type: .screen, sampleHandlerQueue: queue)
        try await stream.startCapture()
        try await Task.sleep(for: .milliseconds(450))
        let clock = CMClockGetHostTimeClock()
        let start = CMClockGetTime(clock).seconds
        state.showing = true
        try await Task.sleep(for: .milliseconds(900))
        guard let sheet = window.attachedSheet, sheet.isKeyWindow else { exit(4) }
        let close = CMClockGetTime(clock).seconds
        if args.contains("--cancel") {
            sheet.cancelOperation(nil)
        } else {
            state.showing = false
        }
        try await Task.sleep(for: .milliseconds(750))
        try await stream.stopCapture()
        guard window.attachedSheet == nil else { exit(5) }
        let meta: [String: Any] = [
            "os": ProcessInfo.processInfo.operatingSystemVersionString,
            "arguments": Array(args.dropFirst(2)), "width": config.width, "height": config.height,
            "scale": window.backingScaleFactor, "close": close - start,
            "reduceMotion": NSWorkspace.shared.accessibilityDisplayShouldReduceMotion,
            "seconds": queue.sync { times.map { $0 - start } }
        ]
        try queue.sync { try frames.write(to: URL(fileURLWithPath: args[1]+".bgra")) }
        try JSONSerialization.data(withJSONObject: meta, options: [.prettyPrinted, .sortedKeys])
            .write(to: URL(fileURLWithPath: args[1]+".json"))
        print("Captured", times.count, "frames")
    }
}

// A local visual probe only. Neither action touches Bluetooth.
struct Probe: View {
    @ObservedObject var state: PresentationState
    let pattern: Bool
    let confirm: Bool
    let title = "Are you sure you want to turn Bluetooth off?"
    let message = "You won’t be able to control this computer with a Bluetooth keyboard, mouse, or trackpad."
    @ViewBuilder var actions: some View {
        if !CommandLine.arguments.contains("--info") {
            Button("Cancel", role: .cancel) {}
        }
        if CommandLine.arguments.contains("--normal") || CommandLine.arguments.contains("--info") {
            Button("OK") {}
        } else {
            Button("Turn Off", role: .destructive) {}
        }
    }
    var colors: [Color] {
        if CommandLine.arguments.contains("--ramp") {
            return [0, 0, 85, 170, 255, 255].map { Color(.sRGB, white: Double($0) / 255) }
        }
        let values: [Int] = pattern ? [0xff383c, 0x0091ff, 0x34c759, 0xffcc00, 0xcb30e0, 0xff8d28] : [0x1f2121]
        return values.map { v in
            let r = Double(v >> 16) / 255
            let g = Double((v >> 8) & 255) / 255
            return Color(.sRGB, red: r, green: g, blue: Double(v & 255) / 255)
        }
    }
    var body: some View {
        let chart = HStack(spacing: 0) {
            ForEach(colors.indices, id: \.self) { i in
                colors[i].frame(maxWidth: .infinity, maxHeight: .infinity)
            }
        }.frame(width: 480, height: 360).onAppear {
            if !CommandLine.arguments.contains("--motion") {
                DispatchQueue.main.asyncAfter(deadline: .now() + 0.45) { state.showing = true }
            }
        }
        if confirm {
            chart.confirmationDialog(title, isPresented: $state.showing, titleVisibility: .visible) {
                actions
            } message: { Text(message) }
        } else {
            chart.alert(title, isPresented: $state.showing) { actions } message: { Text(message) }
        }
    }
}

@main enum Main {
    @MainActor static func main() {
        let args = CommandLine.arguments
        guard args.count >= 2 else { exit(64) }
        let app = NSApplication.shared
        app.setActivationPolicy(.regular)
        let dark = !args.contains("--light")
        app.appearance = NSAppearance(named: dark ? .darkAqua : .aqua)
        let state = PresentationState()
        let view = Probe(state: state, pattern: args.contains("--pattern"), confirm: args.contains("--confirm"))
        let window = NSWindow(contentViewController: NSHostingController(rootView: view))
        window.title = "Dialog reference"
        window.colorSpace = .sRGB
        window.center()
        window.makeKeyAndOrderFront(nil)
        app.activate(ignoringOtherApps: true)
        if args.contains("--motion") {
            Task { @MainActor in
                do {
                    try await MotionCapture().record(window, state)
                    exit(0)
                } catch { print(error); exit(1) }
            }
            app.run()
            return
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 1.8) {
            print(ProcessInfo.processInfo.operatingSystemVersionString, args, window.backingScaleFactor)
            // A window-only capture drops the compositor's shadow and outer rim.
            guard app.isActive, let sheet = window.attachedSheet, sheet.isKeyWindow,
                  let screen = NSScreen.screens.first, screen.frame.contains(window.frame) else { exit(2) }
            let host = window.frame
            let composite = Process()
            composite.executableURL = URL(fileURLWithPath: "/usr/sbin/screencapture")
            let chart = window.contentRect(forFrameRect: host)
            let region = "\(Int(chart.minX)),\(Int(screen.frame.maxY-chart.maxY)),480,360"
            composite.arguments = ["-x", "-R" + region, args[1] + "-scene.png"]
            try! composite.run()
            composite.waitUntilExit()
            if composite.terminationStatus != 0 { exit(1) }
            for w in app.windows where w.isVisible && (w === window || w === app.keyWindow || w === window.attachedSheet) {
                let name = w === window ? "host" : "dialog"
                print(name, w.frame, "key", w.isKeyWindow)
                let task = Process()
                task.executableURL = URL(fileURLWithPath: "/usr/sbin/screencapture")
                task.arguments = ["-x","-o","-l", String(w.windowNumber), args[1] + "-" + name + ".png"]
                try! task.run()
                task.waitUntilExit()
                if task.terminationStatus != 0 { exit(1) }
            }
            exit(0)
        }
        app.run()
    }
}
