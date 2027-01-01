/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2016 - 2025 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "common/IniFile.h"
#include "common/NetworkProtocol.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

//! The settings of the user, shared by the app and the core
/*!
Each of them has the whole file in memory. What one of them sets goes to the
file at once; the other one sees it after reload().
*/
class Settings
{
public:
  struct Client
  {
    static constexpr std::string_view DynamicConnectionRetry = "client/dynamicConnectionInterval";
    static constexpr std::string_view YScrollScale = "client/yScrollScale";
    static constexpr std::string_view XScrollScale = "client/xScrollScale";
    static constexpr std::string_view LanguageSync = "client/languageSync";
    static constexpr std::string_view RemoteHost = "client/remoteHost";
  };
  struct Core
  {
    static constexpr std::string_view CoreMode = "core/coreMode";
    static constexpr std::string_view Interface = "core/interface";
    static constexpr std::string_view LastVersion = "core/lastVersion";
    static constexpr std::string_view Port = "core/port";
    static constexpr std::string_view PreventSleep = "core/preventSleep";
    static constexpr std::string_view ComputerName = "core/computerName";
    static constexpr std::string_view EnableEnterCommand = "core/enableEnterCommand";
    static constexpr std::string_view ComputerEnterCommand = "core/enterCommand";
    static constexpr std::string_view EnableExitCommand = "core/enableExitCommand";
    static constexpr std::string_view ComputerExitCommand = "core/exitCommand";
  };
  struct Gui
  {
    static constexpr std::string_view AnimatedMenuBarIcon = "gui/animatedMenuBarIcon";
    static constexpr std::string_view IgnoreMissingKeyboardLayouts = "gui/ignoreMissingKeyboardLayouts";
  };
  struct Log
  {
    static constexpr std::string_view File = "log/file";
    static constexpr std::string_view Level = "log/level";
    static constexpr std::string_view ToFile = "log/toFile";
    static constexpr std::string_view GuiDebug = "log/guiDebug";
  };
  struct Security
  {
    static constexpr std::string_view CheckPeers = "security/checkPeerFingerprints";
    static constexpr std::string_view Certificate = "security/certificate";
    static constexpr std::string_view KeySize = "security/keySize";
    static constexpr std::string_view TlsEnabled = "security/tlsEnabled";
  };
  struct Server
  {
    static constexpr std::string_view ClipboardSize = "server/clipboardSize";
    static constexpr std::string_view DefaultLockToComputerState = "server/defaultLockToComputerState";
    static constexpr std::string_view DisableLockToComputer = "server/disableLockToComputer";
    static constexpr std::string_view EnableClipboard = "server/enableClipboard";
    static constexpr std::string_view EnableFileDragDrop = "server/enableFileDragDrop";
    static constexpr std::string_view EnableHeartbeat = "server/enableHeartbeat";
    static constexpr std::string_view EnableSwitchDelay = "server/enableSwitchDelay";
    static constexpr std::string_view EnableSwitchDoubleTap = "server/enableSwitchDoubleTap";
    static constexpr std::string_view ExternalConfig = "server/externalConfig";
    static constexpr std::string_view ExternalConfigFile = "server/externalConfigFile";
    static constexpr std::string_view GridHeight = "server/gridHeight";
    static constexpr std::string_view GridWidth = "server/gridWidth";
    static constexpr std::string_view Heartbeat = "server/heartbeat";
    static constexpr std::string_view Protocol = "server/protocol";
    static constexpr std::string_view RelativeMouseMoves = "server/relativeMouseMoves";
    static constexpr std::string_view SwitchDelay = "server/switchDelay";
    static constexpr std::string_view SwitchDoubleTap = "server/switchDoubleTap";
    static constexpr std::string_view TrackpadGestures = "server/trackpadGestures";
    static constexpr std::string_view TouchIdInMenuBar = "server/touchIdInMenuBar";
  };

  //! Each computer has these, in a section of its own: see key()
  struct Computer
  {
    static constexpr std::string_view Aliases = "aliases";
    static constexpr std::string_view Name = "name";
    static constexpr std::string_view HalfDuplexCapsLock = "halfDuplexCapsLock";
    static constexpr std::string_view HalfDuplexNumLock = "halfDuplexNumLock";
    static constexpr std::string_view HalfDuplexScrollLock = "halfDuplexScrollLock";
    static constexpr std::string_view ModifierAlt = "modifierAlt";
    static constexpr std::string_view ModifierAltGr = "modifierAltGr";
    static constexpr std::string_view ModifierCtrl = "modifierCtrl";
    static constexpr std::string_view ModifierMeta = "modifierMeta";
    static constexpr std::string_view ModifierShift = "modifierShift";
    static constexpr std::string_view ModifierSuper = "modifierSuper";
    static constexpr std::string_view SwitchCornerSize = "switchCornerSize";
    static constexpr std::string_view SwitchCornerTopLeft = "switchCornerTopLeft";
    static constexpr std::string_view SwitchCornerTopRight = "switchCornerTopRight";
    static constexpr std::string_view SwitchCornerBottomLeft = "switchCornerBottomLeft";
    static constexpr std::string_view SwitchCornerBottomRight = "switchCornerBottomRight";

    static std::string key(std::string_view computer, std::string_view setting);
  };

  //! What a setting is set to, as the kind of value that is asked for
  class Value
  {
  public:
    //! Nothing
    Value() = default;
    Value(const std::string &text);
    Value(const char *text);
    Value(bool value);
    Value(int value);
    Value(double value);
    Value(const std::vector<std::string> &texts);
    //! @p text as it is in the file
    static Value written(const std::string &text);

    std::string toString() const;
    //! False for nothing, "0" and "false"
    bool toBool() const;
    int toInt() const;
    double toDouble() const;
    std::vector<std::string> toStringList() const;

    //! As it goes in the file
    const std::optional<std::string> &written() const
    {
      return m_written;
    }
    bool operator==(const Value &) const = default;

  private:
    std::optional<std::string> m_written;
  };

  static void setSettingsFile(const std::string &settingsFile);
  //! Takes what the other program set
  static void reload();

  //! The default value if it is not set
  static Value value(std::string_view key);
  static Value defaultValue(std::string_view key);
  //! Goes back to the default without a @p value
  static void setValue(std::string_view key, const Value &value = {});
  //! Everything under @p group becomes @p values, which have their keys without it
  static void replaceGroup(std::string_view group, const std::map<std::string, Value> &values);
  static void clear();

  static const std::vector<std::string_view> &validKeys();
  //! The names of those with settings of their own
  static std::vector<std::string> knownComputers();
  static NetworkProtocol networkProtocol();

  static std::string settingsFile();
  static std::string settingsPath();
  static std::string serverConfigFile();
  static std::string tlsDir();
  static std::string tlsTrustedServersDb();
  static std::string tlsTrustedClientsDb();

private:
  class Store;
  static Store &store();
};
