// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.

import AppKit

/// The Touch ID fingerprint for the menu bar, the size of Actual Control's logo: dim
/// while Touch ID waits; once it recognized the finger, each ridge is drawn
/// over in red from one end, the ridges starting one after another, like the
/// system's animation
final class TouchIdSymbolView: NSView {
    /// The whole fill: the last ridge's start plus its drawing
    static let fillDuration: TimeInterval = 0.75

    private let side: CGFloat
    private var dimLayers: [CAShapeLayer] = []
    private var redLayers: [CAShapeLayer] = []

    /// Dim, like a menu bar item that is not active
    private static let waitingAlpha: CGFloat = 0.4
    /// Ridge width, in points: lighter than the logo's lines (1.5), the
    /// ridges being close together (wider ones merge at 18 pt)
    private static let lineWidth: CGFloat = 1

    private enum Segment {
        case move(CGPoint)
        case curve(CGPoint, CGPoint, CGPoint)
    }

    /// The ridges of the SF Symbols "touchid" glyph, traced as centre lines
    /// (y down, in `bounds`), each from the end where it starts filling
    private static let ridges: [[Segment]] = {
        typealias P = (CGFloat, CGFloat)
        func move(_ p: P) -> Segment { .move(CGPoint(x: p.0, y: p.1)) }
        func curve(_ a: P, _ b: P, _ c: P) -> Segment {
            .curve(CGPoint(x: a.0, y: a.1), CGPoint(x: b.0, y: b.1), CGPoint(x: c.0, y: c.1))
        }
        return [
        [move((165, 410)), curve((230, 250), (370, 158), (515, 158)), curve((590, 158), (640, 175), (683, 198))],
        [move((748, 240)), curve((815, 300), (870, 385), (885, 540))],
        [move((153, 490)), curve((150, 535), (155, 580), (165, 620))],
        [move((228, 728)), curve((265, 690), (270, 640), (255, 600)), curve((240, 550), (230, 520), (240, 460)), curve((260, 330), (380, 245), (515, 245)), curve((680, 245), (790, 360), (805, 600)), curve((810, 680), (800, 730), (780, 780))],
        [move((350, 625)), curve((320, 555), (320, 500), (335, 450)), curve((365, 380), (430, 335), (515, 335)), curve((555, 335), (580, 345), (600, 355))],
        [move((662, 400)), curve((700, 455), (718, 530), (718, 620)), curve((718, 720), (690, 800), (650, 855))],
        [move((355, 840)), curve((410, 795), (440, 730), (438, 650)), curve((437, 590), (418, 560), (418, 510)), curve((418, 460), (460, 425), (520, 425)), curve((600, 425), (625, 520), (625, 620)), curve((625, 720), (590, 820), (530, 880))],
        [move((517, 530)), curve((535, 585), (540, 640), (528, 690))],
        [move((348, 705)), curve((340, 735), (320, 765), (285, 790))],
        [move((510, 760)), curve((495, 800), (475, 840), (440, 870))],
        ]
    }()
    /// The traced box: the ridges' extent plus half a ridge
    private static let traced = CGRect(x: 133, y: 137, width: 772, height: 763)

    /// When each ridge starts filling, and how long it takes (seconds),
    /// scattered as in the system's animation
    private static let timing: [(start: Double, duration: Double)] = [
        (0.10, 0.50), (0.25, 0.35), (0.00, 0.30), (0.05, 0.70),
        (0.15, 0.45), (0.30, 0.40), (0.20, 0.55), (0.00, 0.35),
        (0.35, 0.30), (0.40, 0.30),
    ]

    init(side: CGFloat) {
        self.side = side
        super.init(frame: NSRect(x: 0, y: 0, width: side, height: side))
        wantsLayer = true
        let scale = side / Self.traced.width
        // traced coordinates (y down) to the layer's (y up), centred
        var transform = CGAffineTransform(
            a: scale, b: 0, c: 0, d: -scale,
            tx: -Self.traced.minX * scale,
            ty: side / 2 + Self.traced.midY * scale
        )
        for ridge in Self.ridges {
            let path = CGMutablePath()
            for segment in ridge {
                switch segment {
                case .move(let p): path.move(to: p)
                case .curve(let a, let b, let c): path.addCurve(to: c, control1: a, control2: b)
                }
            }
            let placed = path.copy(using: &transform)
            for red in [false, true] {
                let shape = CAShapeLayer()
                shape.frame = CGRect(x: 0, y: 0, width: side, height: side)
                shape.path = placed
                shape.fillColor = nil
                shape.lineWidth = Self.lineWidth
                shape.lineCap = .round
                shape.contentsScale = 2
                if red {
                    shape.strokeEnd = 0
                    redLayers.append(shape)
                } else {
                    dimLayers.append(shape)
                }
                layer?.addSublayer(shape)
            }
        }
        updateColors()
    }

    @available(*, unavailable)
    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not supported")
    }

    /// Clicks go to the status item's button
    override func hitTest(_ point: NSPoint) -> NSView? {
        nil
    }

    override func viewDidChangeEffectiveAppearance() {
        super.viewDidChangeEffectiveAppearance()
        updateColors()
    }

    private func updateColors() {
        effectiveAppearance.performAsCurrentDrawingAppearance {
            let dim = NSColor.labelColor.withAlphaComponent(Self.waitingAlpha).cgColor
            let red = NSColor.systemRed.cgColor
            for shape in dimLayers {
                shape.strokeColor = dim
            }
            for shape in redLayers {
                shape.strokeColor = red
            }
        }
    }

    /// Draw every ridge over in red, over `fillDuration`
    func fill() {
        let now = CACurrentMediaTime()
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        for (index, shape) in redLayers.enumerated() {
            let timing = Self.timing[index % Self.timing.count]
            let animation = CABasicAnimation(keyPath: "strokeEnd")
            animation.fromValue = 0
            animation.toValue = 1
            animation.beginTime = now + timing.start
            animation.duration = timing.duration
            animation.timingFunction = CAMediaTimingFunction(name: .easeInEaseOut)
            // empty until it starts
            animation.fillMode = .backwards
            shape.add(animation, forKey: "fill")
            shape.strokeEnd = 1
        }
        CATransaction.commit()
    }
}
