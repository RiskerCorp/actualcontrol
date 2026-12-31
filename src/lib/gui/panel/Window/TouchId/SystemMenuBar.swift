// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.

import AppKit

/// The system's part of the menu bar, read through accessibility (Actual Control has
/// it): MenuBarAgent (macOS 27) holds Apple's menu extras, and the « that
/// shows the items folded for lack of room, the only button among them
struct SystemMenuBar {
    var overflowButton: NSRect?
    var controlCenter: NSRect?

    /// nil without accessibility, or before macOS 27
    @MainActor
    static func read() -> SystemMenuBar? {
        guard AXIsProcessTrusted(),
              let agent = NSRunningApplication.runningApplications(withBundleIdentifier: "com.apple.MenuBarAgent").first
        else { return nil }
        let app = AXUIElementCreateApplication(agent.processIdentifier)
        // the main thread waits for it
        AXUIElementSetMessagingTimeout(app, 0.25)
        guard let extras = element(app, kAXExtrasMenuBarAttribute) else { return nil }
        var menuBar = SystemMenuBar()
        for child in children(extras) {
            if string(child, kAXRoleAttribute) == kAXButtonRole as String {
                menuBar.overflowButton = frame(child)
            }
            for item in children(child) where string(item, kAXIdentifierAttribute) == "com.apple.menuextra.controlcenter" {
                menuBar.controlCenter = frame(item)
            }
        }
        return menuBar
    }

    private static func value(_ element: AXUIElement, _ attribute: String) -> CFTypeRef? {
        var value: CFTypeRef?
        guard AXUIElementCopyAttributeValue(element, attribute as CFString, &value) == .success else { return nil }
        return value
    }

    private static func element(_ element: AXUIElement, _ attribute: String) -> AXUIElement? {
        guard let value = value(element, attribute), CFGetTypeID(value) == AXUIElementGetTypeID() else { return nil }
        return (value as! AXUIElement)
    }

    private static func children(_ element: AXUIElement) -> [AXUIElement] {
        (value(element, kAXChildrenAttribute) as? [AXUIElement]) ?? []
    }

    private static func string(_ element: AXUIElement, _ attribute: String) -> String? {
        value(element, attribute) as? String
    }

    /// In AppKit's coordinates (accessibility's start at the top left of the
    /// main screen, going down)
    @MainActor
    private static func frame(_ element: AXUIElement) -> NSRect? {
        guard let position = value(element, kAXPositionAttribute), let size = value(element, kAXSizeAttribute),
              CFGetTypeID(position) == AXValueGetTypeID(), CFGetTypeID(size) == AXValueGetTypeID(),
              let top = NSScreen.screens.first?.frame.maxY
        else { return nil }
        var origin = CGPoint.zero
        var extent = CGSize.zero
        guard AXValueGetValue(position as! AXValue, .cgPoint, &origin),
              AXValueGetValue(size as! AXValue, .cgSize, &extent)
        else { return nil }
        return NSRect(x: origin.x, y: top - origin.y - extent.height, width: extent.width, height: extent.height)
    }
}
