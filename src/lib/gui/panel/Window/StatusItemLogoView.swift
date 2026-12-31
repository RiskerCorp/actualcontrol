// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

import AppKit
import QuartzCore
import SwiftUI

/// The logo in the menu bar, drawn with Core Animation layers: the pointer
/// moves out of the screen and back at the display's refresh rate, animated by
/// the window server, so it is smooth and cheap
final class StatusItemLogoView: NSView {
    var isGreen = false {
        didSet { if isGreen != oldValue { updateColors() } }
    }

    var isMoving = false {
        didSet { if isMoving != oldValue { updateAnimation() } }
    }

    private let screen = CAShapeLayer()
    private let pointer = CAShapeLayer()
    private let travel: CGFloat

    private static let moveKey = "move"

    init(side: CGFloat) {
        travel = LogoGeometry.travel * side / LogoGeometry.size
        super.init(frame: NSRect(x: 0, y: 0, width: side, height: side))
        wantsLayer = true
        buildLayers(side: side)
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

    private func buildLayers(side: CGFloat) {
        guard let root = layer else { return }
        let scale = side / LogoGeometry.size
        // logo coordinates (y down) to the layer's (y up)
        var transform = CGAffineTransform(
            a: scale, b: 0, c: 0, d: -scale,
            tx: -LogoGeometry.origin * scale,
            ty: side + LogoGeometry.origin * scale
        )
        for (part, shape) in [(screen, LogoGeometry.screen), (pointer, LogoGeometry.pointer)] {
            part.path = shape.cgPath.copy(using: &transform)
            part.frame = CGRect(x: 0, y: 0, width: side, height: side)
            part.contentsScale = 2
            root.addSublayer(part)
        }
    }

    private func updateColors() {
        var neutral = NSColor.black.cgColor
        var green = NSColor.black.cgColor
        effectiveAppearance.performAsCurrentDrawingAppearance {
            neutral = NSColor.labelColor.cgColor
            green = NSColor.systemGreen.cgColor
        }
        let color = isGreen ? green : neutral
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        screen.fillColor = color
        pointer.fillColor = color
        CATransaction.commit()
    }

    private func updateAnimation() {
        if isMoving {
            guard pointer.animation(forKey: Self.moveKey) == nil else { return }
            let move = CABasicAnimation(keyPath: "transform.translation")
            move.fromValue = NSValue(size: .zero)
            // out of the screen: to the right and down, the layer's y pointing up
            move.toValue = NSValue(size: NSSize(width: travel, height: -travel))
            move.duration = LogoGeometry.secondsPerMove / 2
            move.autoreverses = true
            move.timingFunction = CAMediaTimingFunction(name: .easeInEaseOut)
            move.repeatCount = .infinity
            move.isRemovedOnCompletion = false
            pointer.add(move, forKey: Self.moveKey)
        } else {
            pointer.removeAnimation(forKey: Self.moveKey)
        }
    }
}
