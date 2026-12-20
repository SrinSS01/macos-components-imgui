import AppKit
import CoreText
for size in 9...17 { let font=NSFont.systemFont(ofSize:CGFloat(size))
 print(font,font.fontDescriptor.fontAttributes,font.ascender,font.descender)
 let line=CTLineCreateWithAttributedString(NSAttributedString(string:"Continue",attributes:[.font:font]))
 for run in CTLineGetGlyphRuns(line) as! [CTRun] {
 let n=CTRunGetGlyphCount(run)
 var g=[CGGlyph](repeating:0,count:n)
 var p=[CGPoint](repeating:.zero,count:n)
 CTRunGetGlyphs(run,CFRange(),&g);CTRunGetPositions(run,CFRange(),&p)
 print(g,p.map{$0.x},CTLineGetTypographicBounds(line,nil,nil,nil))
 }
}
