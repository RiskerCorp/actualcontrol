// SPDX-FileCopyrightText: (C) 2026 A. Ichou
// SPDX-License-Identifier: MIT
// Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.

// Draws the background of the dmg: two screens that share one picture, as the
// app shares one mouse. Finder puts the app on the left one and Applications on
// the right one (settings.py). It stays light where Finder writes the names: they
// are black, also in dark mode.
// usage, in this folder: swift background.swift

import AppKit

let size = CGSize(width: 680, height: 408)
let screens = [CGRect(x: 40, y: 88, width: 286, height: 216), CGRect(x: 354, y: 88, width: 286, height: 216)]

func color(_ hex: Int, _ alpha: CGFloat = 1) -> CGColor {
    CGColor(
        srgbRed: CGFloat(hex >> 16 & 255) / 255, green: CGFloat(hex >> 8 & 255) / 255,
        blue: CGFloat(hex & 255) / 255, alpha: alpha)
}

func fill(_ context: CGContext, _ path: CGPath, _ colors: [CGColor], from: CGPoint, to: CGPoint) {
    context.saveGState()
    context.addPath(path)
    context.clip()
    let gradient = CGGradient(colorsSpace: CGColorSpace(name: CGColorSpace.sRGB), colors: colors as CFArray, locations: nil)!
    context.drawLinearGradient(
        gradient, start: from, end: to, options: [.drawsBeforeStartLocation, .drawsAfterEndLocation])
    context.restoreGState()
}

func rounded(_ rect: CGRect, _ radius: CGFloat) -> CGPath {
    CGPath(roundedRect: rect, cornerWidth: radius, cornerHeight: radius, transform: nil)
}

/// One wave over both screens: the picture goes on where the next screen starts.
func wave(_ left: CGFloat, _ dip: CGFloat, _ rise: CGFloat, _ right: CGFloat) -> CGPath {
    let path = CGMutablePath()
    path.move(to: CGPoint(x: 40, y: left))
    path.addCurve(
        to: CGPoint(x: 640, y: right), control1: CGPoint(x: 250, y: dip), control2: CGPoint(x: 400, y: rise))
    path.addLine(to: CGPoint(x: 640, y: 320))
    path.addLine(to: CGPoint(x: 40, y: 320))
    path.closeSubpath()
    return path
}

func write(_ text: String, _ size: CGFloat, _ weight: NSFont.Weight, _ hex: Int, centerY: CGFloat) {
    let string = NSAttributedString(
        string: text,
        attributes: [.font: NSFont.systemFont(ofSize: size, weight: weight), .foregroundColor: NSColor(cgColor: color(hex))!])
    let bounds = string.size()
    string.draw(at: CGPoint(x: (680 - bounds.width) / 2, y: centerY - bounds.height / 2))
}

func draw(_ context: CGContext) {
    fill(context, CGPath(rect: CGRect(origin: .zero, size: size), transform: nil),
         [color(0xFFFFFF), color(0xE9EEF5)], from: .zero, to: CGPoint(x: 0, y: size.height))

    for screen in screens {
        // the stand
        let middle = screen.midX
        let neck = CGMutablePath()
        neck.addLines(between: [
            CGPoint(x: middle - 24, y: screen.maxY - 2), CGPoint(x: middle + 24, y: screen.maxY - 2),
            CGPoint(x: middle + 29, y: screen.maxY + 20), CGPoint(x: middle - 29, y: screen.maxY + 20),
        ])
        neck.closeSubpath()
        fill(context, neck, [color(0x9AA5B4), color(0xCBD3DD)],
             from: CGPoint(x: 0, y: screen.maxY), to: CGPoint(x: 0, y: screen.maxY + 18))
        fill(context, rounded(CGRect(x: middle - 46, y: screen.maxY + 18, width: 92, height: 5), 2.5),
             [color(0xD5DCE5), color(0xA9B3C1)],
             from: CGPoint(x: 0, y: screen.maxY + 18), to: CGPoint(x: 0, y: screen.maxY + 23))

        // the frame, as black as the one of the app icon
        context.saveGState()
        context.setShadow(offset: CGSize(width: 0, height: -10), blur: 26, color: color(0x1B3A66, 0.28))
        context.addPath(rounded(screen, 18))
        context.setFillColor(color(0x15171B))
        context.fillPath()
        context.restoreGState()

        // the picture
        context.saveGState()
        context.addPath(rounded(screen.insetBy(dx: 6, dy: 6), 12))
        context.clip()
        fill(context, CGPath(rect: screen, transform: nil), [color(0xF4F9FF), color(0xCFE2FA)],
             from: CGPoint(x: 40, y: 88), to: CGPoint(x: 640, y: 304))
        for (path, top, bottom) in [
            (wave(170, 120, 250, 120), 0xBBD7F8, 0xA9CCF6),
            (wave(214, 190, 290, 176), 0x9CC5F6, 0x86B7F3),
            (wave(292, 226, 320, 250), 0x5C9FEE, 0x2F7FE0),
        ] {
            fill(context, path, [color(top, 0.75), color(bottom, 0.75)],
                 from: CGPoint(x: 40, y: 120), to: CGPoint(x: 640, y: 304))
        }
        context.restoreGState()
    }

    // the way from one screen to the other
    let arrow = CGMutablePath()
    arrow.move(to: CGPoint(x: 268, y: 178))
    arrow.addQuadCurve(to: CGPoint(x: 412, y: 176), control: CGPoint(x: 340, y: 128))
    arrow.move(to: CGPoint(x: 393, y: 180))
    arrow.addLine(to: CGPoint(x: 412, y: 176))
    arrow.addLine(to: CGPoint(x: 406, y: 157))
    context.setLineCap(.round)
    context.setLineJoin(.round)
    for (width, hex) in [(11.0, 0xFFFFFF), (5.0, 0x0A5FC0)] {
        context.addPath(arrow)
        context.setLineWidth(width)
        context.setStrokeColor(color(hex))
        context.strokePath()
    }

    write("Drag Actual Control into Applications", 24, .bold, 0x15171B, centerY: 46)
    write("Do this on every Mac you want to use together.", 13, .regular, 0x566070, centerY: 366)
}

for scale in [1, 2] {
    let bitmap = NSBitmapImageRep(
        bitmapDataPlanes: nil, pixelsWide: Int(size.width) * scale, pixelsHigh: Int(size.height) * scale,
        bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB,
        bytesPerRow: 0, bitsPerPixel: 0)!.retagging(with: .sRGB)!
    let context = NSGraphicsContext(bitmapImageRep: bitmap)!.cgContext
    // y goes down, as in Finder
    context.scaleBy(x: CGFloat(scale), y: CGFloat(-scale))
    context.translateBy(x: 0, y: -size.height)
    NSGraphicsContext.current = NSGraphicsContext(cgContext: context, flipped: true)
    draw(context)
    let name = scale == 1 ? "background.png" : "background@2x.png"
    try bitmap.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: name))
}
