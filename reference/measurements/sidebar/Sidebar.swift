import AppKit
import ScreenCaptureKit
import UniformTypeIdentifiers
import ImageIO

struct ProbeError: Error { let message: String }
typealias Values = [String: Any]

@MainActor final class Detail: NSView {
    override func draw(_ dirtyRect: NSRect) {
        NSColor.windowBackgroundColor.setFill()
        bounds.fill()
        NSColor(srgbRed: 0, green: 1, blue: 0, alpha: 1).setFill()
        NSRect(x: 32, y: bounds.midY - 50, width: 5, height: 100).fill()
    }
}

// Read only the horizontal center line of this app's captured window.
// Keep the presentation timestamps and the left edge of the green stripe.
final class Trace: NSObject, SCStreamOutput, @unchecked Sendable {
    let queue = DispatchQueue(label: "macui.sidebar")
    var samples: [[Double]] = []
    var scanlines = Data()
    func stream(_ stream: SCStream, didOutputSampleBuffer s: CMSampleBuffer, of type: SCStreamOutputType) {
        guard s.isValid, let image = s.imageBuffer,
              let info = (CMSampleBufferGetSampleAttachmentsArray(s,createIfNecessary:false)
                          as? [[SCStreamFrameInfo:Any]])?.first,
              info[.status] as? Int == SCFrameStatus.complete.rawValue else { return }
        CVPixelBufferLockBaseAddress(image, .readOnly)
        defer { CVPixelBufferUnlockBaseAddress(image, .readOnly) }
        guard let start = CVPixelBufferGetBaseAddress(image) else { return }
        let row = start.advanced(by: CVPixelBufferGetBytesPerRow(image) * (CVPixelBufferGetHeight(image)/2))
                       .assumingMemoryBound(to: UInt8.self)
        for x in 0..<CVPixelBufferGetWidth(image) {
            if row[x*4] < 100 && row[x*4+1] > 180 && row[x*4+2] < 100 {
                for y in [78,440] {
                    let yPixel = y * CVPixelBufferGetHeight(image) / 764
                    let bytes = start.advanced(by: CVPixelBufferGetBytesPerRow(image) * yPixel)
                    scanlines.append(bytes.assumingMemoryBound(to:UInt8.self),count: CVPixelBufferGetWidth(image)*4)
                }
                samples.append([s.presentationTimeStamp.seconds,Double(x)])
                break
            }
        }
    }
}

@MainActor final class Probe: NSObject, NSToolbarDelegate, NSTableViewDataSource, NSTableViewDelegate {
    let window = NSWindow(contentRect:NSRect(x:0,y:0,width:1140,height:764),
                          styleMask:[.closable,.titled,.resizable,.miniaturizable,.fullSizeContentView],
                          backing:.buffered, defer:false)
    let split = NSSplitViewController()
    let sidebar = NSViewController()
    let detail = NSViewController()
    let table = NSTableView()
    let toolbar = NSToolbar(identifier:"Sidebar")
    let names = ["Liquid Glass", "Catalogue", "Buttons", "Controls", "Text & Pickers", "Menus & Popovers"]
    let out: URL
    let dark: Bool
    init(folder:URL, dark:Bool) {
        out = folder
        self.dark = dark
    }
    func numberOfRows(in tableView:NSTableView) -> Int { names.count }
    func tableView(_ tableView:NSTableView, viewFor tableColumn:NSTableColumn?, row:Int) -> NSView? {
        let cell = NSTableCellView()
        let title = NSTextField(labelWithString:names[row])
        title.translatesAutoresizingMaskIntoConstraints = false
        cell.addSubview(title)
        cell.textField = title
        NSLayoutConstraint.activate([title.leadingAnchor.constraint(equalTo: cell.leadingAnchor),
                                     title.centerYAnchor.constraint(equalTo:cell.centerYAnchor)])
        return cell
    }
    func toolbarDefaultItemIdentifiers(_ toolbar: NSToolbar) -> [NSToolbarItem.Identifier] {
        [.toggleSidebar,.sidebarTrackingSeparator,.flexibleSpace]
    }
    func toolbar(_ toolbar:NSToolbar, itemForItemIdentifier id:NSToolbarItem.Identifier,
                 willBeInsertedIntoToolbar flag:Bool) -> NSToolbarItem? { nil }
    func toolbarAllowedItemIdentifiers(_ toolbar: NSToolbar) -> [NSToolbarItem.Identifier] {
        toolbarDefaultItemIdentifiers(toolbar)
    }
    func setup() {
        let column = NSTableColumn(identifier:NSUserInterfaceItemIdentifier("Section"))
        table.addTableColumn(column)
        table.headerView = nil
        table.style = .sourceList
        table.delegate = self
        table.dataSource = self
        let scroll = NSScrollView()
        scroll.documentView = table
        scroll.hasVerticalScroller = true
        scroll.drawsBackground = false
        sidebar.view = scroll
        detail.view = Detail(frame:NSRect(x:0,y:0,width:913,height:764))
        split.splitView.isVertical = true
        let item = NSSplitViewItem(sidebarWithViewController: sidebar)
        split.addSplitViewItem(item)
        split.addSplitViewItem(NSSplitViewItem(viewController:detail))
        window.contentViewController = split
        window.title = "MacUI"
        window.toolbarStyle = .unified
        toolbar.displayMode = .iconOnly
        toolbar.delegate = self
        window.toolbar = toolbar
        window.colorSpace = .sRGB
        window.appearance = NSAppearance(named:dark ? .darkAqua : .aqua)
        window.setFrame(NSRect(x:0,y:0,width:1140,height:764),display:true)
        window.center()
        NSApp.activate(ignoringOtherApps:true)
        window.makeKeyAndOrderFront(nil)
        if toolbar.items.isEmpty {
            toolbar.insertItem(withItemIdentifier:.toggleSidebar,at:0)
            toolbar.insertItem(withItemIdentifier:.sidebarTrackingSeparator,at:1)
        }
        split.splitView.setPosition(226,ofDividerAt:0)
        table.selectRowIndexes(IndexSet(integer:0),byExtendingSelection:false)
        window.makeFirstResponder(table)
        window.display()
    }
    func rect(_ box:NSRect) -> [Double] { [box.minX, window.frame.height-box.maxY, box.width, box.height] }
    func bounds(_ v:NSView) -> [Double] { rect(v.convert(v.bounds,to:nil)) }
    func geometry() -> Values {
        let item = split.splitViewItems[0]
        let inset = sidebar.view.safeAreaInsets
        var fields:Values = [
          "window":[window.frame.width,window.frame.height], "key":window.isKeyWindow,
          "contentLayout":rect(window.contentLayoutRect),
          "dividerThickness":split.splitView.dividerThickness, "minimumThickness":item.minimumThickness,
          "maximumThickness":item.maximumThickness,"preferredThicknessFraction":item.preferredThicknessFraction,
          "collapsed":item.isCollapsed,"detail":bounds(detail.view),
          "sidebarSafeAreaTLBR":[inset.top,inset.left,inset.bottom,inset.right],
          "toolbarItems":toolbar.items.map { $0.itemIdentifier.rawValue }
        ]
        if !item.isCollapsed {
            fields["sidebar"] = bounds(sidebar.view)
            fields["rows"] = names.indices.map {rect(table.convert(table.rect(ofRow:$0),to:nil))}
        }
        if let toggle = toolbar.items.first(where:{$0.itemIdentifier == .toggleSidebar})?.view {
            fields["toggle"] = bounds(toggle)
        }
        return fields
    }
    func run() async throws {
        setup()
        try await Task.sleep(for:.milliseconds(700))
        let scale = window.backingScaleFactor
        var record:Values = ["scanlines":[78,440],"os":ProcessInfo.processInfo.operatingSystemVersionString,
            "scale":scale, "appearance":dark ? "dark":"light",
            "reduceMotion":NSWorkspace.shared.accessibilityDisplayShouldReduceMotion,
            "reduceTransparency":NSWorkspace.shared.accessibilityDisplayShouldReduceTransparency,
            "increaseContrast":NSWorkspace.shared.accessibilityDisplayShouldIncreaseContrast,
            "timestamp":ISO8601DateFormatter().string(from:Date()),"expanded":geometry()]
        print(geometry())
        let list = try await SCShareableContent.currentProcess
        guard let host = list.windows.first(where:{$0.windowID==window.windowNumber})
        else { throw ProbeError(message:"Window unavailable") }
        let filter = SCContentFilter(desktopIndependentWindow:host)
        let config = SCStreamConfiguration()
        config.showsCursor = false
        config.width = Int(window.frame.width*scale)
        config.height = Int(window.frame.height*scale)
        config.ignoreShadowsSingleWindow = true
        config.colorSpaceName = CGColorSpace.sRGB
        config.minimumFrameInterval = CMTime(value:1,timescale:120)
        config.pixelFormat = kCVPixelFormatType_32BGRA
        func screenshot(_ name:String) async throws {
            let img = try await SCScreenshotManager.captureImage(contentFilter:filter,configuration:config)
            guard let dest = CGImageDestinationCreateWithURL(out.appendingPathComponent(name+".png") as CFURL,UTType.png.identifier as CFString,1,nil)
            else { throw ProbeError(message:"PNG destination unavailable") }
            CGImageDestinationAddImage(dest,img,nil)
            guard CGImageDestinationFinalize(dest) else { throw ProbeError(message:"PNG write failed") }
        }
        try await screenshot("expanded")
        for name in ["collapse","expand"] {
            let trace = Trace()
            let stream = SCStream(filter:filter,configuration:config,delegate:nil)
            try stream.addStreamOutput(trace,type:.screen,sampleHandlerQueue:trace.queue)
            try await stream.startCapture()
            try await Task.sleep(for:.milliseconds(240))
            let trigger = CMClockGetTime(CMClockGetHostTimeClock()).seconds
            split.toggleSidebar(nil)
            try await Task.sleep(for:.milliseconds(1000))
            try await stream.stopCapture()
            let pts = trace.queue.sync {trace.samples.map {[$0[0]-trigger, $0[1]]}}
            try trace.queue.sync {
                try trace.scanlines.write(to:out.appendingPathComponent(name+".bgra"))
            }
            record[name] = ["trigger": trigger,"secondsAndMarkerX":pts,"end":geometry()] as Values
            print(name,pts)
            if name=="collapse" { try await screenshot("collapsed") }
        }
        let data = try JSONSerialization.data(withJSONObject:record,options:[.prettyPrinted,.sortedKeys])
        try data.write(to:out.appendingPathComponent("measurements.json"))
    }
}

@main enum Main {
    @MainActor static func main() {
        let app = NSApplication.shared
        app.setActivationPolicy(.regular)
        guard CommandLine.arguments.count>1 else {print("Specify a new output directory");exit(1)}
        let out=URL(fileURLWithPath:CommandLine.arguments[1])
        Task { @MainActor in
            do {
                try FileManager.default.createDirectory(at:out,withIntermediateDirectories:false)
                let probe=Probe(folder:out,dark:CommandLine.arguments.contains("--dark"))
                try await probe.run()
                exit(0)
            } catch {print(error);exit(1)}
        }
        app.run()
    }
}
