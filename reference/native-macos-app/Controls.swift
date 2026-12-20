import AppKit
import SwiftUI

extension Reference {
    static let controlSizes: [String:NSControl.ControlSize] = [
        "mini": .mini, "small": .small, "regular": .regular, "large": .large, "extraLarge": .extraLarge
    ]
    static let sizeName = option("size", "regular")
    static let sizes: [String:CGFloat] = ["slider":160, "text":160, "search":160, "secure":160, "combo":160,
                                         "numeric":96, "color":44, "progress":160, "level":160]
    static func control(_ key: String) throws -> NSView {
        switch key {
        case "prominent", "destructive", "borderless","toggleButton","help","disclosure","circular","icon":
            let b = NSButton(title:"Continue",target:nil,action:nil)
            b.bezelStyle = .rounded
            switch key {
            case "prominent": b.keyEquivalent = "\r"
            case "destructive":
                b.title = "Delete"
                b.hasDestructiveAction = true
            case "borderless": b.isBordered = false
            case "toggleButton":
                b.setButtonType(.pushOnPushOff)
                b.state = state == "off" ? .off : .on
            case "help": b.title = ""; b.bezelStyle = .helpButton
            case "disclosure":
                b.title = ""
                b.bezelStyle = .disclosure
                b.setButtonType(.onOff)
                b.state = state == "selected" ? .on : .off
            default:
                b.title = "+"
                if key == "circular" { b.bezelStyle = .circular }
            }
            return b
        case "checkbox", "mixed", "radio":
            let b = key == "radio" ? NSButton(radioButtonWithTitle:"Choice",target:nil,action:nil)
                                     : NSButton(checkboxWithTitle:"Enable",target:nil,action:nil)
            b.allowsMixedState = key == "mixed"
            b.state = key == "mixed" ? .mixed : state == "off" ? .off : .on
            return b
        case "stepper": return NSStepper()
        case "slider": return NSSlider(value:0.5,minValue:0,maxValue:1,target:nil,action:nil)
        case "segmented":
            let c = NSSegmentedControl(labels:["One","Two","Three"],trackingMode:.selectOne,target:nil,action:nil)
            c.selectedSegment = 1
            return c
        case "progress","spinner":
            let p = NSProgressIndicator()
            p.style = key == "progress" ? .bar : .spinning
            p.controlSize = controlSizes[sizeName]!
            p.isIndeterminate = key == "spinner"
            p.minValue = 0
            p.maxValue = 100
            p.doubleValue = 50
            p.sizeToFit()
            if p.isIndeterminate { p.startAnimation(nil) }
            return p
        case "level":
            let l = NSLevelIndicator()
            l.levelIndicatorStyle = .continuousCapacity
            l.maxValue = 10
            l.doubleValue = 5
            return l
        case "text","search","secure","numeric","combo":
            let f: NSTextField
            switch key {
            case "search": f = NSSearchField()
            case "secure": f = NSSecureTextField()
            case "combo":
                let c = NSComboBox()
                c.addItems(withObjectValues:["One","Two","Three"])
                f = c
            case "numeric": f = NSTextField(); f.formatter = NumberFormatter()
            default: f = NSTextField()
            }
            f.placeholderString = key == "search" ? "Search" : "Name"
            if state != "empty" && (key != "search" || state == "selected") {
                f.stringValue = key == "numeric" ? "42" : key == "combo" ? "One" : "Hello"
            }
            return f
        case "label": return NSTextField(labelWithString:"Hello")
        case "date","time":
            let d = NSDatePicker()
            d.datePickerElements = key == "date" ? .yearMonthDay : .hourMinuteSecond
            d.timeZone = TimeZone(secondsFromGMT:0)
            d.dateValue = Date(timeIntervalSince1970:1704112496)
            return d
        case "color":
            let c = NSColorWell(frame:NSRect(x:0,y:0,width:44,height:24))
            c.color = color(0x4488cc)
            return c
        case "pulldown":
            let p = NSPopUpButton(frame:.zero,pullsDown:true)
            p.addItems(withTitles:["Options","Settings","About"])
            return p
        case "group":
            let b = NSBox(frame:NSRect(x:0,y:0,width:200,height:72))
            b.title = "Settings"
            return b
        case "separator":
            let b = NSBox(frame:NSRect(x:0,y:0,width:200,height:2))
            b.boxType = .separator
            return b
        case "editor":
            let t = NSTextView(frame:NSRect(x:0,y:0,width:200,height:72))
            t.string = "First line\nSecond line"
            t.isEditable = state != "disabled"
            t.font = .systemFont(ofSize:NSFont.systemFontSize)
            return t
        case "swiftButton":
            return NSHostingView(rootView:Button("Continue") {}.disabled(state == "disabled").fixedSize())
        case "swiftToggle":
            return NSHostingView(rootView:Toggle("Enable",isOn:.constant(state != "off"))
                .toggleStyle(.switch).disabled(state == "disabled").fixedSize())
        case "swiftGlass":
            return NSHostingView(rootView:Color.clear.frame(width:200,height:72)
                .glassEffect(.regular,in:.rect(cornerRadius:24)))
        default: throw Failure("Unsupported component: " + key)
        }
    }
}
