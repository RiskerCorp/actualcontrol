// SPDX-FileCopyrightText: (C) 2024 Chris Rizzitello <sithord48@gmail.com>
// SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
// SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import AppKit
import ApplicationServices

/// The app: a menu bar icon with its panel, which runs the core
@MainActor
public enum ActualControlApp {
    private static let delegate = AppDelegate()

    /// Returns when the app quits, with its exit code
    public static func run() -> Int32 {
        let options = CommandLine.arguments.dropFirst().filter { $0.hasPrefix("-") }
            .map { String($0.drop { $0 == "-" }) }
        for option in options {
            switch option {
            case "h", "help":
                print("""
                \(AppInfo.name): \(AppInfo.displayVersion)
                  \(AppInfo.summary)

                Options:
                  -h, --help     Display Help on the command line
                  -v, --version  Display version information
                  --reset        Reset all settings
                """)
                return 0
            case "v", "version":
                print("\(AppInfo.name): \(AppInfo.displayVersion)\n\(AppInfo.copyright)")
                return 0
            case "reset":
                delegate.resetsSettings = true
            default:
                print("Unknown option '\(option)'.\nUse --help for more information.")
                return Int32(AppInfo.exitArguments)
            }
        }

        let app = NSApplication.shared
        // a menu bar app, also when it doesn't run from its bundle
        app.setActivationPolicy(.accessory)
        app.delegate = delegate
        app.mainMenu = .standard
        app.run()
        return 0
    }
}

@MainActor
final class AppDelegate: NSObject, NSApplicationDelegate {
    var resetsSettings = false
    private let onlyInstance = OnlyInstance()
    private var controller: AppController?

    func applicationDidFinishLaunching(_: Notification) {
        Task {
            guard await onlyInstance.claim() else { exit(Int32(AppInfo.exitDuplicate)) }
            start()
        }
    }

    private func start() {
        Log.start()
        Log.info("\(AppInfo.name) v\(AppInfo.displayVersion)")
        guard !Bundle.main.bundlePath.hasPrefix("/Volumes/") else {
            Alert(
                title: AppInfo.name,
                text: "Please drag \(AppInfo.name) to the Applications folder, and open it from there."
            ).run()
            exit(1)
        }
        // macOS shows its own question, with a button to System Settings
        let prompt = ["AXTrustedCheckOptionPrompt": true]
        guard AXIsProcessTrustedWithOptions(prompt as CFDictionary) else { exit(1) }

        if resetsSettings {
            SettingsFile.clear()
            // whether it updates by itself
            UserDefaults.standard.removePersistentDomain(forName: AppInfo.identifier)
        }
        let controller = AppController()
        self.controller = controller
        onlyInstance.onSecondStart = { controller.panel.show() }
        controller.start()
    }

    /// The app is opened while it runs, as from the Finder
    func applicationShouldHandleReopen(_: NSApplication, hasVisibleWindows _: Bool) -> Bool {
        controller?.panel.show()
        return false
    }

    func applicationShouldTerminate(_: NSApplication) -> NSApplication.TerminateReply {
        guard let controller else { return .terminateNow }
        // the core gives the mouse and keyboard back first
        Task {
            await controller.end()
            NSApplication.shared.reply(toApplicationShouldTerminate: true)
        }
        return .terminateLater
    }
}

private extension NSMenu {
    /// Never in sight, but its shortcuts work in the panel
    static var standard: NSMenu {
        let app = NSMenu()
        app.addItem(withTitle: "Quit \(AppInfo.name)", action: #selector(NSApplication.terminate), keyEquivalent: "q")
        let edit = NSMenu(title: "Edit")
        edit.addItem(withTitle: "Undo", action: Selector(("undo:")), keyEquivalent: "z")
        edit.addItem(withTitle: "Redo", action: Selector(("redo:")), keyEquivalent: "Z")
        edit.addItem(.separator())
        edit.addItem(withTitle: "Cut", action: #selector(NSText.cut), keyEquivalent: "x")
        edit.addItem(withTitle: "Copy", action: #selector(NSText.copy(_:)), keyEquivalent: "c")
        edit.addItem(withTitle: "Paste", action: #selector(NSText.paste), keyEquivalent: "v")
        edit.addItem(withTitle: "Select All", action: #selector(NSText.selectAll), keyEquivalent: "a")

        let menu = NSMenu()
        for submenu in [app, edit] {
            menu.addItem(withTitle: submenu.title, action: nil, keyEquivalent: "").submenu = submenu
        }
        return menu
    }
}
