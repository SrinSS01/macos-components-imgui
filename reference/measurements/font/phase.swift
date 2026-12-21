// Sweep one physical pixel with the public system fonts and record where
// quantized grayscale coverage changes. No glyph images are exported.
import CoreText
import Foundation

func boundaries(_ font: CTFont, _ scale: Int) -> [Int] {
    let side = 192
    let context = CGContext(data: nil, width: side, height: side,
        bitsPerComponent: 8, bytesPerRow: side * 4, space: CGColorSpaceCreateDeviceRGB(),
        bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)!
    context.setShouldSubpixelPositionFonts(true)
    context.setShouldSubpixelQuantizeFonts(true)
    context.setShouldSmoothFonts(true)
    context.scaleBy(x: CGFloat(scale), y: CGFloat(scale))
    var ch: UniChar = 72 // H
    var glyph: CGGlyph = 0
    precondition(CTFontGetGlyphsForCharacters(font, &ch, &glyph, 1))
    var starts = [Int]()
    var last = Data()
    for i in 0...64 {
        context.setFillColor(gray: 1, alpha: 1)
        context.fill(CGRect(x: 0, y: 0, width: side, height: side))
        context.setFillColor(gray: 0, alpha: 1)
        var pos = CGPoint(x: 4 + CGFloat(i) / CGFloat(64 * scale), y: 4)
        CTFontDrawGlyphs(font, &glyph, &pos, 1, context)
        let pixels = Data(bytes: context.data!, count: side * side * 4)
        if pixels != last {
            starts.append(i)
            last = pixels
        }
    }
    return starts
}

print(ProcessInfo.processInfo.operatingSystemVersionString)
for scale in [1, 2] {
    for usage in [CTFontUIFontType.system, .emphasizedSystem] {
        var last = [Int]()
        for size in 8...64 {
            let f = CTFontCreateUIFontForLanguage(usage, CGFloat(size), nil)!
            let starts = boundaries(f, scale)
            if starts != last {
                print("scale", scale, CTFontCopyPostScriptName(f), "from", size, "pt", starts)
                last = starts
            }
        }
    }
}
