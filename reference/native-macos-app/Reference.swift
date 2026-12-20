import AppKit
import SwiftUI
import ScreenCaptureKit
import ImageIO
import UniformTypeIdentifiers

struct Failure: Error, CustomStringConvertible {
    let description: String
    init(_ s: String) { description = s }
}

func option(_ key: String, _ fallback: String) -> String {
    let args = CommandLine.arguments
    guard let i = args.firstIndex(of: "--" + key), i + 1 < args.count else { return fallback }
    return args[i+1]
}

// A typo in a capture option must not silently select a default fixture.
func validateArguments() throws {
    let options: Set<String> = ["--appearance","--accent","--background","--scale","--size",
                                "--components","--state","--out"]
    let flags: Set<String> = ["--bitmap","--record","--inactive","--contrast","--optics","--overlap",
                              "--require-reduce-motion","--require-reduce-transparency"]
    var seen = Set<String>()
    var args = CommandLine.arguments.dropFirst().makeIterator()
    while let key = args.next() {
        guard seen.insert(key).inserted else { throw Failure("Repeated argument " + key) }
        if flags.contains(key) { continue }
        guard options.contains(key) else { throw Failure("Unknown argument " + key) }
        guard let value = args.next(), !value.isEmpty, !value.hasPrefix("--")
        else { throw Failure("Missing value for " + key) }
        if key == "--components" {
            let names = value.split(separator:",",omittingEmptySubsequences:false)
            guard Set(names).count == names.count, !names.contains("")
            else { throw Failure("Empty or duplicate component") }
        }
    }
    if seen.contains("--overlap") && (option("components","") != "glass" || seen.contains("--optics")) {
        throw Failure("Use --overlap with --components glass")
    }
    if seen.contains("--optics") && !seen.isDisjoint(with:["--components","--background","--bitmap","--record"]) {
        throw Failure("--optics supplies its own components, backgrounds and capture method")
    }
}

func color(_ hex: Int) -> NSColor {
    NSColor(srgbRed: CGFloat((hex >> 16) & 255)/255, green: CGFloat((hex >> 8) & 255)/255,
            blue: CGFloat(hex & 255)/255, alpha: 1)
}

final class Window: NSWindow {
    override var canBecomeKey: Bool { true }
    override var canBecomeMain: Bool { true }
}
final class Canvas: NSView {
    var background = "#eeeeee"
    var photo: CGImage?
    override var isOpaque: Bool { true }
    override func draw(_ dirtyRect: NSRect) {
        let base = background.first == "#" ? Int(background.dropFirst(), radix:16)! : 0xeeeeee
        color(base).setFill()
        bounds.fill()
        if background == "photo", let photo, let context = NSGraphicsContext.current?.cgContext {
            context.saveGState()
            context.interpolationQuality = .none
            context.draw(photo, in: CGRect(x:-140,y:-120,width:600,height:400))
            context.restoreGState()
        } else if background == "vertical" || background == "rg" {
            for y in 0..<160 {
                let v = Int((Double(y)*255/159).rounded())
                if background == "vertical" {
                    color(v*0x010101).setFill()
                    NSRect(x:0,y:159-y,width:320,height:1).fill()
                } else {
                    for x in 0..<320 {
                        let u = Int((Double(x)*255/319).rounded())
                        color((u<<16) + (v<<8)).setFill()
                        NSRect(x:x,y:159-y,width:1,height:1).fill()
                    }
                }
            }
        } else if background == "gradient" {
            for x in 0..<320 {
                let v = Int((Double(x)*255/319).rounded())
                color(v*0x010101).setFill()
                NSRect(x:x,y:0,width:1,height:160).fill()
            }
        } else if background == "stripes" {
            color(0).setFill()
            for x in stride(from:0, to:320, by:2) {
                NSRect(x:x,y:0,width:1,height:160).fill()
            }
        } else if background == "text" {
            for y in stride(from:0, to:160, by:20) {
                ("Optics 0123456789  Refraction and shadows" as NSString)
                    .draw(at:NSPoint(x:6,y:y),withAttributes:[.font:NSFont.systemFont(ofSize:14), .foregroundColor:color(0)])
            }
        } else if background == "checker" {
            color(0x4488cc).setFill()
            for y in 0..<10 {
                for x in 0..<20 where (x+y)%2 == 0 {
                    NSRect(x:x*16,y:y*16,width:16,height:16).fill()
                }
            }
        }
    }
}

@main @MainActor
struct Reference {
    static let bounds = NSRect(x:0,y:0,width:320,height:160)
    static let canvas = Canvas(frame:bounds)
    static let window = Window(contentRect:bounds,styleMask:[.borderless],backing:.buffered,defer:false)
    static let bitmap = CommandLine.arguments.contains("--bitmap")
    static let recording = CommandLine.arguments.contains("--record")
    static let contrast = NSWorkspace.shared.accessibilityDisplayShouldIncreaseContrast
    static let inactive = CommandLine.arguments.contains("--inactive")
    static var auxiliary: Window?
    static let dark = option("appearance", "light") == "dark"
    static let state = option("state", "normal")
    static let output = URL(fileURLWithPath:option("out","reference/screenshots"))
    static var folder = output
    static var popover: NSPopover?

    static let allowed: [String:Set<String>] = [
        "off":["toggle","checkbox","radio","swiftToggle","toggleButton"],
        "empty":["text","search","secure","numeric","combo"],
        "focused":["text","search","secure","numeric","combo","editor"],
        "selected":["text","search","secure","numeric","combo","disclosure"],
        "pressed":["button","prominent","destructive","checkbox","radio","disclosure","icon","circular","help","borderless","toggleButton"],
        "disabled":["button","prominent","destructive","checkbox","mixed","radio","disclosure","icon","circular","help","borderless","toggleButton","toggle","slider","stepper","segmented","text","search","combo","secure","numeric","date","time","color","menu","pulldown","editor","swiftButton","swiftToggle"]
    ]

    static func make(_ key: String) throws -> NSView {
        switch key {
        case "button":
            let b = NSButton(title:"Continue",target:nil,action:nil)
            b.bezelStyle = .rounded
            return b
        case "toggle":
            let t = NSSwitch()
            t.state = state == "off" || recording ? .off : .on
            return t
        case "menu":
            let p = NSPopUpButton(frame:.zero,pullsDown:false)
            p.addItems(withTitles:["Options","Settings","About"])
            return p
        case "glass":
            let g = NSGlassEffectView(frame:NSRect(x:0,y:0,width:200,height:72))
            g.cornerRadius = 24
            return g
        case "popover":
            let vc = NSViewController()
            vc.view = NSHostingView(rootView: Text("Details").frame(width:160,height:64))
            vc.view.frame = NSRect(x:0,y:0,width:160,height:64)
            let p = NSPopover()
            p.animates = false
            p.contentViewController = vc
            p.contentSize = vc.view.frame.size
            p.show(relativeTo:NSRect(x:159,y:124,width:2,height:1),of:canvas,preferredEdge:.minY)
            popover = p
            return vc.view
        default: return try control(key)
        }
    }

    static func captureSetup() async throws -> (SCContentFilter, SCStreamConfiguration) {
        let list = try await SCShareableContent.currentProcess
        guard let host = list.windows.first(where: {$0.windowID == window.windowNumber}) else {
            throw Failure("Window missing from ScreenCaptureKit")
        }
        let config = SCStreamConfiguration()
        config.showsCursor = false
        config.width = Int(bounds.width * window.backingScaleFactor)
        config.height = Int(bounds.height * window.backingScaleFactor)
        config.colorSpaceName = CGColorSpace.sRGB
        config.ignoreShadowsSingleWindow = true
        let filter: SCContentFilter
        if let p = popover {
            guard let display = list.displays.first(where: {$0.frame.contains(host.frame)}),
                  let pw = list.windows.first(where: {Int($0.windowID) == p.contentViewController?.view.window?.windowNumber})
            else { throw Failure("Popover missing from shareable windows") }
            filter = SCContentFilter(display:display,including:[host,pw])
            config.sourceRect = host.frame.offsetBy(dx:-display.frame.minX,dy:-display.frame.minY)
        } else {
            filter = SCContentFilter(desktopIndependentWindow:host)
        }
        return (filter, config)
    }

    static func capture(_ key: String, background: String? = nil) async throws {
        if let states = allowed[state], !states.contains(key) { throw Failure("Unsupported state/component pair") }
        canvas.subviews = []
        canvas.background = background ?? option("background",key == "glass" ? "checker" : (dark ? "#222222" : "#eeeeee"))
        if canvas.background == "photo" {
            let url = URL(fileURLWithPath:"reference/assets/coffee.png")
            guard let src = CGImageSourceCreateWithURL(url as CFURL,nil),
                  let photo = CGImageSourceCreateImageAtIndex(src,0,nil),
                  photo.width == 600, photo.height == 400,
                  let space = CGColorSpace(name:CGColorSpace.sRGB),
                  let tagged = photo.copy(colorSpace:space) else {
                throw Failure("Missing or invalid coffee.png. Run from the project root.")
            }
            canvas.photo = tagged
        }
        let overlap = CommandLine.arguments.contains("--overlap")
        guard ["photo","checker","gradient","stripes","text","vertical","rg"].contains(canvas.background)
           || canvas.background.range(of:"^#[A-Fa-f0-9]{6}$",options:.regularExpression) != nil else { throw Failure("Invalid background") }
        canvas.needsDisplay = true
        let v = try make(key)
        if popover == nil {
            canvas.addSubview(v)
            if let c = v as? NSControl {
                c.controlSize = controlSizes[sizeName]!
                if key != "color" { c.sizeToFit() }
                c.isEnabled = state != "disabled"
                if state == "pressed" { (c as? NSButton)?.highlight(true) }
            }
            if key.hasPrefix("swift") { v.setFrameSize(v.fittingSize) }
            if let width = sizes[key] { v.setFrameSize(NSSize(width:width,height:v.frame.height)) }
            guard v.frame.width > 0, v.frame.height > 0, v.frame.width <= 320, v.frame.height <= 160 else {
                throw Failure("Invalid view geometry for " + key + " " + String(describing:v.frame))
            }
            v.setFrameOrigin(NSPoint(x:floor(160 - v.frame.width/2),y:floor(80 - v.frame.height/2)))
            if overlap {
                let front = NSGlassEffectView(frame:NSRect(x:150,y:24,width:136,height:64))
                front.cornerRadius = 22
                canvas.addSubview(front)
            }
            window.makeFirstResponder(state == "focused" || state == "selected" && v is NSTextField ? v : nil)
            if state == "selected" { (v as? NSTextField)?.selectText(nil) }
        }
        window.displayIfNeeded()
        try await Task.sleep(for:.milliseconds(400))
        let pointerInside = v.bounds.contains(v.convert(v.window!.mouseLocationOutsideOfEventStream, from:nil))
        if state == "hovered" && !pointerInside { throw Failure("Mouse outside control") }
        guard window.isKeyWindow == !inactive else {
            throw Failure("Fixture key-window state changed before capture of " + key)
        }
        let watchdog = DispatchWorkItem {
            print("Timed out waiting for capture. Check the ScreenCaptureKit service.")
            exit(2)
        }
        DispatchQueue.global().asyncAfter(deadline:.now()+12,execute:watchdog)
        defer { watchdog.cancel() }
        let image: CGImage
        if bitmap {
            guard !recording, popover == nil, !key.lowercased().contains("glass"),
                  let bitmap = canvas.bitmapImageRepForCachingDisplay(in:bounds) else {
                throw Failure("Unsupported bitmap capture")
            }
            canvas.cacheDisplay(in:bounds,to:bitmap)
            guard let screenshot = bitmap.cgImage else { throw Failure("Bitmap capture failed") }
            image = screenshot
        } else {
            let (filter, config) = try await captureSetup()
            image = try await SCScreenshotManager.captureImage(contentFilter:filter,configuration:config)
        }
        guard window.isKeyWindow == !inactive else {
            throw Failure("Fixture key-window state changed during capture of " + key)
        }
        guard image.width == Int(bounds.width * window.backingScaleFactor),
              image.height == Int(bounds.height * window.backingScaleFactor)
        else { throw Failure("Backing scale changed during capture of " + key) }
        let base = folder.appendingPathComponent(key)
        guard !FileManager.default.fileExists(atPath:base.appendingPathExtension("png").path),
              !FileManager.default.fileExists(atPath:base.appendingPathExtension("json").path)
        else { throw Failure("Pick a new --out directory to preserve existing evidence") }
        guard let dest = CGImageDestinationCreateWithURL(base.appendingPathExtension("png") as CFURL,
            UTType.png.identifier as CFString,1,nil) else { throw Failure("Cannot write PNG") }
        CGImageDestinationAddImage(dest,image,nil)
        guard CGImageDestinationFinalize(dest) else { throw Failure("PNG encoding error") }
        let f = window.convertFromScreen(v.window!.convertToScreen(v.convert(v.bounds,to:nil)))
        let system = NSDictionary(contentsOfFile:"/System/Library/CoreServices/SystemVersion.plist")
        var meta: [String:Any] = [
            "component":key, "appearance":dark ? "dark" : "light","state":state,
            "scale":window.backingScaleFactor, "width":image.width, "height":image.height,
            "frame":[f.minX,160-f.maxY,f.width,f.height],
            "background":canvas.background, "osVersion":system?["ProductVersion"] as? String ?? "",
            "osBuild":system?["ProductBuildVersion"] as? String ?? "",
            "active":window.isKeyWindow, "capture":bitmap ? "NSView.cacheDisplay" : "ScreenCaptureKit",
            "colorSpace":image.colorSpace?.name as String? ?? "untagged",
            "class":NSStringFromClass(type(of:v)), "controlSize":sizeName, "locale":Locale.current.identifier
        ]
        if overlap {
            let front = canvas.subviews.last!.frame
            meta["frontFrame"] = [front.minX,160-front.maxY,front.width,front.height]
            meta["frontRadius"] = 22
        }
        if canvas.background == "photo" { meta["photoViewport"] = [140,120,320,160] }
        if v.firstBaselineOffsetFromTop > 0 { meta["baseline"] = 160 - f.maxY + v.firstBaselineOffsetFromTop }
        let workspace = NSWorkspace.shared
        meta["pointerInside"] = pointerInside
        meta["effectiveAppearance"] = v.effectiveAppearance.name.rawValue
        meta["systemIncreaseContrast"] = workspace.accessibilityDisplayShouldIncreaseContrast
        meta["increaseContrast"] = workspace.accessibilityDisplayShouldIncreaseContrast || contrast
        if let c = v as? NSControl {
            meta["enabled"] = c.isEnabled
            meta["focused"] = c.currentEditor() != nil || window.firstResponder === c
            meta["font"] = c.font?.fontName
            meta["fontSize"] = c.font?.pointSize
            meta["effectiveSize"] = controlSizes.first(where: { $0.value == c.controlSize })?.key
        }
        meta["reduceTransparency"] = workspace.accessibilityDisplayShouldReduceTransparency
        meta["reduceMotion"] = workspace.accessibilityDisplayShouldReduceMotion
        let accent = NSColor.controlAccentColor.usingColorSpace(.sRGB)!
        meta["accent"] = String(format:"#%02x%02x%02x", Int(round(accent.redComponent*255)),
                                 Int(round(accent.greenComponent*255)),Int(round(accent.blueComponent*255)))
        meta["requestedAccent"] = option("accent","system")
        meta["timestamp"] = ISO8601DateFormatter().string(from:Date())
        if recording {
            let (filter,config) = try await captureSetup()
            let recorder = try Recording(folder:folder)
            try await recorder.record(filter:filter,config:config,toggle:v as? NSSwitch,metadata:meta)
        }
        let data = try JSONSerialization.data(withJSONObject:meta,options:[.prettyPrinted,.sortedKeys])
        try data.write(to:base.appendingPathExtension("json"))
        print(key,f,image.width,image.height)
        popover?.close()
        popover = nil
    }
    static func main() {
        do { try validateArguments() }
        catch { print("Capture failed:", error); exit(1) }
        if let accent = ["graphite":-1,"red":0,"orange":1,"yellow":2,"green":3,"blue":4,"purple":5,"pink":6][option("accent","system")] {
            let defaults = UserDefaults.standard
            var args = defaults.volatileDomain(forName:UserDefaults.argumentDomain)
            args["AppleAccentColor"] = accent
            defaults.setVolatileDomain(args,forName:UserDefaults.argumentDomain)
        } else if option("accent","system") != "system" { print("Invalid accent"); exit(1) }
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        app.appearance = NSAppearance(named:contrast
            ? (dark ? .accessibilityHighContrastDarkAqua : .accessibilityHighContrastAqua)
            : (dark ? .darkAqua : .aqua))
        window.contentView = canvas
        window.colorSpace = .sRGB
        window.hasShadow = false
        window.center()
        let scale = option("scale","auto")
        if scale != "auto" {
            guard let screen = NSScreen.screens.first(where: {Double($0.backingScaleFactor) == Double(scale)}) else {
                print("Requested backing scale is unavailable on attached displays")
                exit(1)
            }
            window.setFrameOrigin(NSPoint(x:screen.frame.midX-160,y:screen.frame.midY-80))
        }
        if state == "hovered" {
            let cursor = NSEvent.mouseLocation
            window.setFrameOrigin(NSPoint(x:cursor.x-160,y:cursor.y-80))
        }
        window.makeKeyAndOrderFront(nil)
        app.activate()
        Task { @MainActor in
            do {
                guard ["light","dark"].contains(option("appearance","light")),
                      allowed[state] != nil || ["normal","hovered"].contains(state)
                else { throw Failure("Invalid appearance or state") }
                if scale != "auto" && Double(scale) != Double(window.backingScaleFactor) {
                    throw Failure("Backing scale mismatch")
                }
                // Activation can complete after the run loop starts in a CLI launch.
                if !inactive && !window.isKeyWindow {
                    app.activate()
                    window.makeKeyAndOrderFront(nil)
                    for _ in 0..<12 where !window.isKeyWindow {
                        try await Task.sleep(for:.milliseconds(100))
                    }
                }
                if inactive {
                    let aux = Window(contentRect:NSRect(x:window.frame.midX,y:window.frame.midY,width:2,height:2),
                                     styleMask:.borderless,backing:.buffered,defer:false)
                    aux.hasShadow = false
                    aux.isOpaque = false
                    aux.backgroundColor = .clear
                    aux.makeKeyAndOrderFront(nil)
                    auxiliary = aux
                }
                let workspace = NSWorkspace.shared
                if CommandLine.arguments.contains("--require-reduce-motion") && !workspace.accessibilityDisplayShouldReduceMotion {
                    throw Failure("Reduce Motion is not enabled on this reference host")
                }
                if CommandLine.arguments.contains("--require-reduce-transparency") && !workspace.accessibilityDisplayShouldReduceTransparency {
                    throw Failure("Reduce Transparency is not enabled on this reference host")
                }
                guard controlSizes[sizeName] != nil else { throw Failure("Unsupported control size") }
                if CommandLine.arguments.contains("--contrast") && !contrast {
                    throw Failure("Increase Contrast is not enabled on this reference host")
                }
                if recording && !(option("components","") == "toggle" && state == "off" || option("components","") == "spinner" && state == "normal") {
                    throw Failure("Use --components toggle --state off --record or --components spinner --record")
                }
                try FileManager.default.createDirectory(at:folder,withIntermediateDirectories:true)
                if recording, !(try FileManager.default.contentsOfDirectory(atPath:folder.path)).isEmpty {
                    throw Failure("Recording must use a fresh folder")
                }
                try await Task.sleep(for:.milliseconds(300))
                if recording && CommandLine.arguments.contains("--optics") { throw Failure("Optics recordings unsupported") }
                if CommandLine.arguments.contains("--optics") {
                    for (name,bg) in [("black","#000000"),("white","#ffffff"),("grey","#808080"),
                                      ("gradient","gradient"),("red","#ff0000"),("blue","#0000ff"),
                                      ("stripes","stripes"),("text","text"),("checker","checker"),("vertical","vertical"),("rg","rg")] {
                        folder = output.appendingPathComponent(name)
                        try FileManager.default.createDirectory(at:folder,withIntermediateDirectories:true)
                        try await capture("glass",background:bg)
                    }
                } else {
                    for item in option("components","button,toggle,menu,glass,popover").split(separator:",") {
                        try await capture(String(item))
                    }
                }
                exit(0)
            } catch { print("Capture failed:",error); exit(1) }
        }
        app.run()
    }
}
