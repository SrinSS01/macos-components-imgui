import AppKit
import CoreImage
import ScreenCaptureKit

/// Keep the screen timestamps. Missing samples must not be interpreted as 60Hz frames.
final class Recording: NSObject, SCStreamOutput, @unchecked Sendable {
  private let queue = DispatchQueue(label: "org.macui.capture")
  private let context = CIContext()
  private let url: URL
  private var timestamps: [Double] = []
  private var errors: [String] = []

  init(folder: URL) throws {
    self.url = folder
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
  }

  func stream(
    _ stream: SCStream, didOutputSampleBuffer sample: CMSampleBuffer, of type: SCStreamOutputType
  ) {
    guard sample.isValid, let buffer = sample.imageBuffer,
      let info =
        (CMSampleBufferGetSampleAttachmentsArray(sample, createIfNecessary: false)
        as? [[SCStreamFrameInfo: Any]])?.first,
      info[.status] as? Int == SCFrameStatus.complete.rawValue
    else { return }
    let file = url.appendingPathComponent(String(format: "%04d.png", timestamps.count))
    do {
      try context.writePNGRepresentation(
        of: CIImage(cvPixelBuffer: buffer), to: file,
        format: .RGBA8, colorSpace: CGColorSpace(name: CGColorSpace.sRGB)!)
      timestamps.append(sample.presentationTimeStamp.seconds)
    } catch { errors.append(error.localizedDescription) }
  }

  @MainActor func record(filter: SCContentFilter, config: SCStreamConfiguration, probe: Probe)
    async throws
  {
    config.minimumFrameInterval = CMTime(value: 1, timescale: 120)
    config.pixelFormat = kCVPixelFormatType_32BGRA
    config.queueDepth = 6
    let stream = SCStream(filter: filter, configuration: config, delegate: nil)
    try stream.addStreamOutput(self, type: .screen, sampleHandlerQueue: queue)
    try await stream.startCapture()
    try await Task.sleep(for: .milliseconds(350))
    probe.schedule()
    try await Task.sleep(for: .milliseconds(2850))
    try await stream.stopCapture()
    var result = probe.metadata()
    try queue.sync {
      precondition(!timestamps.isEmpty && errors.isEmpty)
      result["timestamps"] = timestamps
      result["timebase"] = "seconds (sample PTS and event posts from CMClockGetHostTimeClock)"
      try JSONSerialization.data(withJSONObject: result, options: [.prettyPrinted, .sortedKeys])
        .write(to: url.appendingPathComponent("frames.json"))
      print("Saved", timestamps.count, "frames", result["key"]!)
    }
  }
}

final class Window: NSWindow {
  override var canBecomeKey: Bool { true }
  override var canBecomeMain: Bool { true }
}

@MainActor final class Probe {
  let window = Window(
    contentRect: NSRect(x: 0, y: 0, width: 320, height: 160), styleMask: .borderless,
    backing: .buffered, defer: false)
  let slider = NSSlider(value: 0.5, minValue: 0, maxValue: 1, target: nil, action: nil)
  let toggle = NSSwitch()
  let dark = CommandLine.arguments.contains("--dark")
  let isSlider = CommandLine.arguments.contains("--slider")
  let reverse = CommandLine.arguments.contains("--reverse")
  let near = CommandLine.arguments.contains("--near")
  let click = CommandLine.arguments.contains("--click")
  var control: NSControl { isSlider ? slider : toggle }
  var prev = NSPoint.zero
  var events: [[String: Any]] = []
  func schedule() {
    let start: Double = isSlider ? 160 : (reverse ? 169 : 151)
    let direction: Double = reverse ? -1 : 1
    func send(_ type: NSEvent.EventType, _ x: Double, _ delay: Double) {
      let timer = Timer(timeInterval: delay, repeats: false) { [self] _ in
        MainActor.assumeIsolated {
          let event = NSEvent.mouseEvent(
            with: type, location: NSPoint(x: x, y: 80), modifierFlags: [],
            timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
            context: nil, eventNumber: 1, clickCount: 1, pressure: type == .leftMouseUp ? 0 : 1)!
          let post = CMClockGetTime(CMClockGetHostTimeClock()).seconds
          events.append([
            "time": post, "type": String(describing: type), "x": x, "y": 80,
            "key": window.isKeyWindow,
            "value": isSlider ? slider.doubleValue : Double(toggle.state.rawValue),
          ])
          if isSlider {
            let point = slider.convert(event.locationInWindow, from: nil)
            let cell = slider.cell!
            if type == .leftMouseDown { print(cell.startTracking(at: point, in: slider)) }
            if type == .leftMouseDragged {
              print(cell.continueTracking(last: prev, current: point, in: slider))
            }
            if type == .leftMouseUp {
              cell.stopTracking(last: prev, current: point, in: slider, mouseIsUp: true)
            }
            prev = point
          } else {
            // Send synthetic events only to this process. Leave the real cursor untouched.
            let cg = event.cgEvent!
            cg.setIntegerValueField(
              .mouseEventDeltaX, value: type == .leftMouseDragged ? Int64(x - prev.x) : 0)
            prev = event.locationInWindow
            cg.postToPid(getpid())
          }
        }
      }
      RunLoop.main.add(timer, forMode: .common)
    }
    send(.leftMouseDown, start, 0.1)
    if click {
      send(.leftMouseUp, start, 0.175)
    } else if !isSlider,
      let options = CommandLine.arguments.first(where: { $0.hasPrefix("--drag=") })
    {
      let positions = options.dropFirst(7).split(separator: ",").map { Double($0)! }
      precondition(
        (1...2).contains(positions.count) && positions.allSatisfy { (133...186).contains($0) })
      for (index, x) in positions.enumerated() {
        send(.leftMouseDragged, x, 0.70 + Double(index) * 0.45)
      }
      send(.leftMouseUp, positions.last!, 1.65)
    } else {
      send(.leftMouseDragged, start + direction * (isSlider ? 16 : (near ? 4 : 9)), 0.70)
      send(.leftMouseDragged, start + direction * (isSlider ? 32 : 18), 1.15)
      send(.leftMouseUp, start + direction * (isSlider ? 32 : 18), 1.65)
    }
  }
  func metadata() -> [String: Any] {
    let r = control.frame
    let accent = NSColor.controlAccentColor.usingColorSpace(.sRGB)!
    return [
      "events": events, "key": window.isKeyWindow,
      "os": ProcessInfo.processInfo.operatingSystemVersionString,
      "scale": window.backingScaleFactor, "appearance": dark ? "dark" : "light",
      "size": [320, 160],
      "capture": "ScreenCaptureKit/sRGB", "controlSize": "regular",
      "method": isSlider ? "NSSliderCell tracking" : "CGEvent.postToPid (own PID)",
      "accent": [accent.redComponent, accent.greenComponent, accent.blueComponent],
      "class": String(describing: type(of: control)), "frame": [r.minX, r.minY, r.width, r.height],
      "background": dark ? "#2c2c2e" : "#eeeeee",
      "endValue": isSlider ? slider.doubleValue : Double(toggle.state.rawValue),
      "reduceMotion": NSWorkspace.shared.accessibilityDisplayShouldReduceMotion,
      "reduceTransparency": NSWorkspace.shared.accessibilityDisplayShouldReduceTransparency,
      "increaseContrast": NSWorkspace.shared.accessibilityDisplayShouldIncreaseContrast,
      "timestamp": ISO8601DateFormatter().string(from: Date()),
    ]
  }
  func run(_ folder: URL) async throws {
    window.colorSpace = .sRGB
    window.appearance = NSAppearance(named: dark ? .darkAqua : .aqua)
    window.backgroundColor =
      dark
      ? NSColor(srgbRed: 44 / 255, green: 44 / 255, blue: 46 / 255, alpha: 1)
      : NSColor(srgbRed: 238 / 255, green: 238 / 255, blue: 238 / 255, alpha: 1)
    slider.frame = NSRect(x: 80, y: 72, width: 160, height: 16)
    toggle.frame = NSRect(x: 133, y: 68, width: 54, height: 24)
    toggle.state = reverse ? .on : .off
    window.contentView!.addSubview(control)
    window.center()
    NSApp.activate(ignoringOtherApps: true)
    window.makeKeyAndOrderFront(nil)
    window.display()
    try await Task.sleep(for: .milliseconds(500))
    let list = try await SCShareableContent.currentProcess
    let host = list.windows.first(where: { $0.windowID == window.windowNumber })!
    let filter = SCContentFilter(desktopIndependentWindow: host)
    let config = SCStreamConfiguration()
    config.showsCursor = false
    config.width = Int(window.frame.width * window.backingScaleFactor)
    config.height = Int(window.frame.height * window.backingScaleFactor)
    config.ignoreShadowsSingleWindow = true
    config.colorSpaceName = CGColorSpace.sRGB
    try await Recording(folder: folder).record(filter: filter, config: config, probe: self)
  }
}
@main enum Main {
  @MainActor static func main() {
    let app = NSApplication.shared
    app.setActivationPolicy(.accessory)
    guard CommandLine.arguments.count > 1 else {
      print("Specify a new output directory")
      exit(1)
    }
    let out = URL(fileURLWithPath: CommandLine.arguments[1])
    Task { @MainActor in
      do {
        try FileManager.default.createDirectory(at: out, withIntermediateDirectories: false)
        let probe = Probe()
        try await probe.run(out)
        exit(0)
      } catch {
        print(error)
        exit(1)
      }
    }
    app.run()
  }
}
