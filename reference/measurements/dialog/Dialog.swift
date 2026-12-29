import SwiftUI
import AppKit

// A local visual probe only. Neither action touches Bluetooth.
struct Probe: View {
    @State private var showing = false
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
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.45) { showing = true }
        }
        if confirm {
            chart.confirmationDialog(title, isPresented: $showing, titleVisibility: .visible) {
                actions
            } message: { Text(message) }
        } else {
            chart.alert(title, isPresented: $showing) { actions } message: { Text(message) }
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
        let view = Probe(pattern: args.contains("--pattern"), confirm: args.contains("--confirm"))
        let window = NSWindow(contentViewController: NSHostingController(rootView: view))
        window.title = "Dialog reference"
        window.colorSpace = .sRGB
        window.center()
        window.makeKeyAndOrderFront(nil)
        app.activate(ignoringOtherApps: true)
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
