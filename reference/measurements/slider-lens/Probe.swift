import AppKit
import ScreenCaptureKit
import UniformTypeIdentifiers
import ImageIO

final class LensWindow: NSWindow {
  override var canBecomeKey: Bool { true }
  override var canBecomeMain: Bool { true }
}

final class Markers: NSView {
  var pattern = "solid"
  override func draw(_ dirty: NSRect) {
    guard pattern != "solid" else { return }
    let vertical = pattern.hasPrefix("vertical")
    // 8 pt alternating registration bars in the plane of the control.
    let shift = pattern.hasSuffix("-shift") ? 4 : 0
    for i in 0...(vertical ? 40 : 20) {
      let v: CGFloat = i.isMultiple(of: 2) ? 0.125 : 0.875
      NSColor(srgbRed: v, green: v, blue: v, alpha: 1).setFill()
      if vertical {
        NSRect(x: i*8-shift, y: 0, width: 8, height: 160).fill()
      } else {
        NSRect(x: 0, y: 152-i*8+shift, width: 320, height: 8).fill()
      }
    }
  }
}

@main enum Probe {
  @MainActor static func run() async throws {
    let args = CommandLine.arguments
    let folder = URL(fileURLWithPath: args[1])
    try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
    let dark = !args.contains("--light")
    let window = LensWindow(contentRect: NSRect(x:0,y:0,width:320,height:160),styleMask:.borderless,backing:.buffered,defer:false)
    window.colorSpace = .sRGB
    window.appearance = NSAppearance(named: dark ? .darkAqua : .aqua)
    window.backgroundColor = dark
      ? NSColor(srgbRed: 44/255,green: 44/255,blue: 46/255,alpha:1)
      : NSColor(srgbRed: 238/255,green: 238/255,blue: 238/255,alpha:1)
    let markers = Markers(frame: window.contentView!.bounds)
    window.contentView = markers
    let slider = NSSlider(value:0.5,minValue:0,maxValue:1,target:nil,action:nil)
    slider.frame = NSRect(x:80,y:72,width:160,height:16)
    markers.addSubview(slider)
    window.center()
    NSApp.activate(ignoringOtherApps:true)
    window.makeKeyAndOrderFront(nil)
    window.display()
    try await Task.sleep(for:.milliseconds(500))
    let list = try await SCShareableContent.currentProcess
    let host = list.windows.first(where: { $0.windowID == window.windowNumber })!
    let filter = SCContentFilter(desktopIndependentWindow:host)
    let config = SCStreamConfiguration()
    config.showsCursor = false
    config.ignoreShadowsSingleWindow = true
    config.colorSpaceName = CGColorSpace.sRGB
    config.pixelFormat = kCVPixelFormatType_32BGRA
    config.width = Int(window.frame.width * window.backingScaleFactor)
    config.height = Int(window.frame.height * window.backingScaleFactor)
    let accent = NSColor.controlAccentColor.usingColorSpace(.sRGB)!
    var shots = [[String: Any]]()
    func capture(_ name: String, _ point: NSPoint) async throws {
      try await Task.sleep(for:.milliseconds(360))
      let img = try await SCScreenshotManager.captureImage(contentFilter:filter,configuration:config)
      let file = folder.appendingPathComponent(name+".png")
      let dest = CGImageDestinationCreateWithURL(file as CFURL,UTType.png.identifier as CFString,1,nil)!
      CGImageDestinationAddImage(dest,img,nil)
      precondition(CGImageDestinationFinalize(dest))
      shots.append(["name": name, "value":slider.doubleValue,"pointerX":point.x+80,
                    "key":window.isKeyWindow,"background":markers.pattern,
                    "time": ProcessInfo.processInfo.systemUptime])
    }
    let cell = slider.cell!
    func point(_ x: Double) -> NSPoint { NSPoint(x:x-80,y:8) }
    var previous = point(160)
    try await capture("idle",previous)
    precondition(cell.startTracking(at:previous,in:slider))
    try await capture("held",previous)
    var positions = [("min",80.0), ("one",93.85), ("five",99.25), ("low",106),
                     ("quarter",126.25), ("high",214), ("almost",226.15), ("max",240)]
    if args.contains("--sweep") {
      positions = (0...12).map { ("step-\($0)",92.5+Double($0)*0.5) }
    }
    for (name,x) in positions {
      let next = point(x)
      precondition(cell.continueTracking(last:previous,current:next,in:slider))
      previous = next
      try await capture(name,previous)
    }
    cell.stopTracking(last:previous,current:previous,in:slider,mouseIsUp:true)
    try await capture(args.contains("--sweep") ? "end-rest" : "max-rest",previous)
    slider.doubleValue = 0
    try await capture("min-rest",point(90))
    for pattern in args.contains("--sweep") ? [] : ["vertical","horizontal","vertical-shift","horizontal-shift"] {
      markers.pattern = pattern
      markers.needsDisplay = true
      slider.doubleValue = 0.5
      previous = point(160)
      try await capture(pattern+"-rest",previous)
      precondition(cell.startTracking(at:previous,in:slider))
      try await capture(pattern,previous)
      let next = point(176)
      precondition(cell.continueTracking(last:previous,current:next,in:slider))
      try await capture(pattern+"-drag",next)
      cell.stopTracking(last:next,current:next,in:slider,mouseIsUp:true)
    }
    let data: [String:Any] = [
      "os": ProcessInfo.processInfo.operatingSystemVersionString,
      "scale": window.backingScaleFactor, "frame":[80,72,160,16],
      "appearance":dark ? "dark":"light","controlSize":"regular",
      "capture":"ScreenCaptureKit/sRGB","method":"NSSliderCell tracking",
      "accent":[accent.redComponent,accent.greenComponent,accent.blueComponent],
      "increaseContrast":NSWorkspace.shared.accessibilityDisplayShouldIncreaseContrast,
      "reduceMotion":NSWorkspace.shared.accessibilityDisplayShouldReduceMotion,
      "reduceTransparency":NSWorkspace.shared.accessibilityDisplayShouldReduceTransparency,
      "timestamp":ISO8601DateFormatter().string(from:Date()), "shots":shots]
    try JSONSerialization.data(withJSONObject:data,options:[.prettyPrinted,.sortedKeys])
      .write(to:folder.appendingPathComponent("shots.json"))
  }
  @MainActor static func main() {
    NSApplication.shared.setActivationPolicy(.accessory)
    Task { @MainActor in
      do { try await run(); exit(0) }
      catch { print(error); exit(1) }
    }
    NSApp.run()
  }
}
