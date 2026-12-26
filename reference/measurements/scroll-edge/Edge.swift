import AppKit

// Controlled test pattern under a standard unified AppKit toolbar.
final class Chart: NSView {
    override var isFlipped: Bool { true }
    override func draw(_ dirtyRect: NSRect) {
        NSColor.windowBackgroundColor.setFill()
        bounds.fill()
        let colors = [0x000000,0xffffff,0xff0000,0x00ff00,0x0000ff,0x808080]
        for (i, color) in colors.enumerated() {
            NSColor(srgbRed: CGFloat(color >> 16)/255, green: CGFloat((color >> 8) & 255)/255,
                    blue: CGFloat(color & 255)/255, alpha: 1).setFill()
            NSRect(x: 144 + 72*i, y: 0, width: 72, height: 560).fill()
        }
        for (i, size) in [2, 4, 8, 16].enumerated() {
            for x in stride(from:0, to:64, by:size) {
                (x % (2*size) == 0 ? NSColor.black : NSColor.white).setFill()
                NSRect(x: 608+i*64+x, y: 0, width: size, height: 560).fill()
            }
        }
        for i in 0..<16 {
            let title = "Gallery  " + String(i)
            title.draw(at:NSPoint(x:12,y:12+i*32),withAttributes:[
                .font:NSFont.boldSystemFont(ofSize:18), .foregroundColor:NSColor.labelColor])
        }
    }
}

@MainActor final class EdgeProbe: NSObject, NSToolbarDelegate {
    let window = NSWindow(contentRect: NSRect(x:0,y:0,width:1140,height:764),
        styleMask:[.titled,.closable,.resizable,.miniaturizable,.fullSizeContentView],
        backing:.buffered, defer:false)
    let toolbar = NSToolbar(identifier:"Edge")
    let split = NSSplitViewController()
    let scroll = NSScrollView()
    func toolbarDefaultItemIdentifiers(_ t: NSToolbar) -> [NSToolbarItem.Identifier] {
        [.toggleSidebar, .sidebarTrackingSeparator, .flexibleSpace]
    }
    func toolbarAllowedItemIdentifiers(_ t: NSToolbar) -> [NSToolbarItem.Identifier] {
        toolbarDefaultItemIdentifiers(t)
    }
    func toolbar(_ t: NSToolbar, itemForItemIdentifier id: NSToolbarItem.Identifier,
                 willBeInsertedIntoToolbar flag:Bool) -> NSToolbarItem? { nil }
    func run(_ out:URL, dark:Bool) async throws {
        let side = NSViewController(), detail = NSViewController()
        side.view = NSView()
        scroll.documentView = Chart(frame:NSRect(x:0,y:0,width:914,height:1600))
        scroll.hasVerticalScroller = true
        scroll.drawsBackground = false
        detail.view = scroll
        split.splitView.isVertical = true
        split.addSplitViewItem(NSSplitViewItem(sidebarWithViewController:side))
        let item = NSSplitViewItem(viewController:detail)
        let accessory = NSSplitViewItemAccessoryViewController()
        accessory.automaticallyAppliesContentInsets = false
        accessory.preferredScrollEdgeEffectStyle = .soft
        accessory.view = NSView(frame:NSRect(x:0,y:0,width:914,height:28))
        let label = NSTextField(labelWithString:"Favorites")
        label.frame = NSRect(x:16,y:4,width:100,height:20)
        accessory.view.addSubview(label)
        accessory.view.heightAnchor.constraint(equalToConstant:28).isActive = true
        item.topAlignedAccessoryViewControllers = [accessory]
        item.titlebarSeparatorStyle = .none
        split.addSplitViewItem(item)
        window.contentViewController = split
        window.title = "Library"
        window.toolbarStyle = .unified
        window.titlebarSeparatorStyle = .none
        toolbar.displayMode = .iconOnly
        toolbar.delegate = self
        window.toolbar = toolbar
        window.colorSpace = .sRGB
        window.appearance = NSAppearance(named:dark ? .darkAqua : .aqua)
        window.setFrame(NSRect(x:0,y:0,width:1140,height:764),display:true)
        window.center()
        NSApp.activate(ignoringOtherApps:true)
        window.makeKeyAndOrderFront(nil)
        split.splitView.setPosition(226,ofDividerAt:0)
        window.display()
        try await Task.sleep(for:.milliseconds(850))
        let clip = scroll.contentView
        let initial = clip.bounds.minY
        let layout = scroll.convert(scroll.bounds,to:nil)
        var info:[String:Any] = ["os":ProcessInfo.processInfo.operatingSystemVersionString,
            "appearance":dark ? "dark":"light","scale":window.backingScaleFactor,
            "toolbarHeight":window.frame.height - window.contentLayoutRect.maxY,
            "key":window.isKeyWindow, "origin":initial, "detailX":layout.minX, "detailWidth":layout.width,
            "reduceTransparency":NSWorkspace.shared.accessibilityDisplayShouldReduceTransparency,
            "increaseContrast":NSWorkspace.shared.accessibilityDisplayShouldIncreaseContrast]
        try FileManager.default.createDirectory(at:out,withIntermediateDirectories:false)
        for offset in [0, 1, 2, 4, 8, 12, 32, 52, 128] {
            clip.scroll(to:NSPoint(x:0,y:initial+CGFloat(offset)))
            scroll.reflectScrolledClipView(clip)
            try await Task.sleep(for:.milliseconds(420))
            guard window.isKeyWindow else { throw CocoaError(.userCancelled) }
            let file = out.appendingPathComponent("offset\(offset).png")
            let capture = Process()
            capture.executableURL = URL(fileURLWithPath:"/usr/sbin/screencapture")
            capture.arguments = ["-x","-o","-l",String(window.windowNumber),file.path]
            try capture.run()
            capture.waitUntilExit()
            guard capture.terminationStatus == 0 else { throw CocoaError(.fileWriteUnknown) }
            info["offset\(offset)"] = clip.bounds.minY
        }
        print(info)
        let json = try JSONSerialization.data(withJSONObject:info,options:[.prettyPrinted,.sortedKeys])
        try json.write(to:out.appendingPathComponent("measurements.json"))
    }
}
@main enum Main {
    @MainActor static func main() {
        let app = NSApplication.shared
        app.setActivationPolicy(.regular)
        guard CommandLine.arguments.count > 1 else { exit(2) }
        Task { @MainActor in
            do {
                let probe = EdgeProbe()
                try await probe.run(URL(fileURLWithPath:CommandLine.arguments[1]),
                                    dark:CommandLine.arguments.contains("--dark"))
                exit(0)
            } catch { print(error); exit(1) }
        }
        app.run()
    }
}
