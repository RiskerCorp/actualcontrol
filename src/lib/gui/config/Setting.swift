// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge

/// The settings the app uses; the others are only for the core. Their names
/// in the settings file are those of common/Settings.h
enum Setting: String, CaseIterable {
    case serverAddress = "client/remoteHost"
    case countsDownToRetry = "client/dynamicConnectionInterval"
    case scrollSpeedVertical = "client/yScrollScale"
    case scrollSpeedHorizontal = "client/xScrollScale"
    case computerName = "core/computerName"
    case coreMode = "core/coreMode"
    case lastVersion = "core/lastVersion"
    case port = "core/port"
    case animatedMenuBarIcon = "gui/animatedMenuBarIcon"
    case ignoresMissingKeyboardLayouts = "gui/ignoreMissingKeyboardLayouts"
    case logFile = "log/file"
    case logsToFile = "log/toFile"
    case showDebugMessages = "log/guiDebug"
    case certificate = "security/certificate"
    case keySize = "security/keySize"
    case usesTls = "security/tlsEnabled"
    case clipboard = "server/enableClipboard"
    case fileDragDrop = "server/enableFileDragDrop"
    case hasOwnConfigFile = "server/externalConfig"
    case gridRows = "server/gridHeight"
    case gridColumns = "server/gridWidth"
    case trackpadGestures = "server/trackpadGestures"
    case touchIdInMenuBar = "server/touchIdInMenuBar"
}

extension SettingsFile {
    static func string(_ setting: Setting) -> String { string(forKey: setting.rawValue) }
    static func bool(_ setting: Setting) -> Bool { bool(forKey: setting.rawValue) }
    static func integer(_ setting: Setting) -> Int { integer(forKey: setting.rawValue) }
    static func double(_ setting: Setting) -> Double { double(forKey: setting.rawValue) }
    static func set(_ setting: Setting, _ value: String) { setString(value, forKey: setting.rawValue) }
    static func set(_ setting: Setting, _ value: Bool) { setBool(value, forKey: setting.rawValue) }
    static func set(_ setting: Setting, _ value: Int) { setInteger(value, forKey: setting.rawValue) }
    static func set(_ setting: Setting, _ value: Double) { setDouble(value, forKey: setting.rawValue) }

    static var port: UInt16 { UInt16(clamping: integer(.port)) }
    static var computerName: String { string(.computerName) }
}
