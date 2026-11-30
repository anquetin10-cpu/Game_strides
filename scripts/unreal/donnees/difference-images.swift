// Semaine 3, lot T2 : différence de pixels entre deux captures de même taille, dans un rectangle.
// Usage : swift difference-images.swift <a.png> <b.png> <x0> <y0> <x1> <y1> [seuil=8] [masque.png]
// Un pixel « diffère » si l'écart d'un canal (0-255) dépasse le seuil. Imprime : pixels comparés, pixels différents,
// écart maximal, boîte englobante des différences ; écrit le masque (blanc = différent) si demandé.
import AppKit
let a = CommandLine.arguments
guard a.count >= 7 else { print("usage"); exit(2) }
func rep(_ p: String) -> NSBitmapImageRep {
  guard let i = NSImage(contentsOfFile: p), let cg = i.cgImage(forProposedRect: nil, context: nil, hints: nil) else { print("illisible : \(p)"); exit(1) }
  // Normalisation en RVBA 8 bits pour lire les octets directement.
  let r = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: cg.width, pixelsHigh: cg.height, bitsPerSample: 8, samplesPerPixel: 4,
                           hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: cg.width * 4, bitsPerPixel: 32)!
  NSGraphicsContext.saveGraphicsState()
  NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: r)
  NSGraphicsContext.current!.cgContext.draw(cg, in: CGRect(x: 0, y: 0, width: cg.width, height: cg.height))
  NSGraphicsContext.restoreGraphicsState()
  return r
}
let A = rep(a[1]), B = rep(a[2])
guard A.pixelsWide == B.pixelsWide, A.pixelsHigh == B.pixelsHigh else { print("tailles différentes : \(A.pixelsWide)x\(A.pixelsHigh) / \(B.pixelsWide)x\(B.pixelsHigh)"); exit(1) }
let x0 = Int(a[3])!, y0 = Int(a[4])!, x1 = min(Int(a[5])!, A.pixelsWide), y1 = min(Int(a[6])!, A.pixelsHigh)
let seuil = a.count > 7 ? Int(a[7])! : 8
let pa = A.bitmapData!, pb = B.bitmapData!, w = A.pixelsWide
var n = 0, d = 0, mx = 0, bx0 = Int.max, by0 = Int.max, bx1 = -1, by1 = -1
var mask: NSBitmapImageRep? = nil
if a.count > 8 { mask = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: x1 - x0, pixelsHigh: y1 - y0, bitsPerSample: 8, samplesPerPixel: 1, hasAlpha: false, isPlanar: false, colorSpaceName: .deviceWhite, bytesPerRow: x1 - x0, bitsPerPixel: 8) }
let pm = mask?.bitmapData
for y in y0..<y1 {
  for x in x0..<x1 {
    let o = (y * w + x) * 4
    var e = 0
    for c in 0..<3 { e = max(e, abs(Int(pa[o + c]) - Int(pb[o + c]))) }
    n += 1; mx = max(mx, e)
    let diff = e > seuil
    if diff { d += 1; bx0 = min(bx0, x); by0 = min(by0, y); bx1 = max(bx1, x); by1 = max(by1, y) }
    if let pm = pm { pm[(y - y0) * (x1 - x0) + (x - x0)] = diff ? 255 : 0 }
  }
}
print("comparés \(n) ; différents \(d) (\(String(format: "%.4f", Double(d) * 100 / Double(max(n, 1)))) %) ; écart max \(mx) ; seuil \(seuil)" +
      (d > 0 ? " ; boîte x \(bx0)-\(bx1) y \(by0)-\(by1)" : ""))
if let m = mask, a.count > 8 { try! m.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: a[8])) }
