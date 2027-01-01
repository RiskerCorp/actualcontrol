/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "Settings.h"

#include "base/FinalAction.h"
#include "base/Log.h"
#include "base/LogLevel.h"
#include "common/Constants.h"
#include "common/HomePath.h"
#include "common/KeyboardModifier.h"
#include "common/OrbitSettings.h"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <ranges>
#include <set>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/utsname.h>
#include <unistd.h>

namespace fs = std::filesystem;
using IniFile::Entries;

namespace {

const std::vector<std::string_view> kValidKeys = {
    Settings::Client::DynamicConnectionRetry,
    Settings::Client::LanguageSync,
    Settings::Client::RemoteHost,
    Settings::Client::YScrollScale,
    Settings::Client::XScrollScale,
    Settings::Core::CoreMode,
    Settings::Core::Interface,
    Settings::Core::LastVersion,
    Settings::Core::Port,
    Settings::Core::PreventSleep,
    Settings::Core::EnableEnterCommand,
    Settings::Core::EnableExitCommand,
    Settings::Core::ComputerEnterCommand,
    Settings::Core::ComputerExitCommand,
    Settings::Core::ComputerName,
    Settings::Log::File,
    Settings::Log::Level,
    Settings::Log::ToFile,
    Settings::Log::GuiDebug,
    Settings::Gui::AnimatedMenuBarIcon,
    Settings::Gui::IgnoreMissingKeyboardLayouts,
    Settings::Security::Certificate,
    Settings::Security::CheckPeers,
    Settings::Security::KeySize,
    Settings::Security::TlsEnabled,
    Settings::Server::ClipboardSize,
    Settings::Server::DefaultLockToComputerState,
    Settings::Server::DisableLockToComputer,
    Settings::Server::EnableClipboard,
    Settings::Server::EnableFileDragDrop,
    Settings::Server::EnableHeartbeat,
    Settings::Server::EnableSwitchDelay,
    Settings::Server::EnableSwitchDoubleTap,
    Settings::Server::ExternalConfig,
    Settings::Server::ExternalConfigFile,
    Settings::Server::GridHeight,
    Settings::Server::GridWidth,
    Settings::Server::Heartbeat,
    Settings::Server::Protocol,
    Settings::Server::RelativeMouseMoves,
    Settings::Server::SwitchDelay,
    Settings::Server::SwitchDoubleTap,
    Settings::Server::TrackpadGestures,
    Settings::Server::TouchIdInMenuBar,
};

// "daemon" is no longer used: its old keys are cleaned up
const std::set<std::string_view> kGroups = {"client", "core", "daemon", "gui", "log", "security", "server"};

// The other switches are off by default
const std::set<std::string_view> kOnByDefault = {
    Settings::Security::TlsEnabled,       Settings::Security::CheckPeers,     Settings::Server::EnableClipboard,
    Settings::Server::EnableFileDragDrop, Settings::Server::TrackpadGestures,
};

// Settings that got another name in Deskflow, REMOVE FOR 2.0
const std::map<std::string_view, std::string_view> kNewNames = {
    {"core/screenName", Settings::Core::ComputerName},
    {"internalConfig/numColumns", Settings::Server::GridWidth},
    {"internalConfig/numRows", Settings::Server::GridHeight},
    {"internalConfig/heartbeat", Settings::Server::Heartbeat},
    {"internalConfig/switchDelay", Settings::Server::SwitchDelay},
    {"internalConfig/hasHeartbeat", Settings::Server::EnableHeartbeat},
    {"internalConfig/hasSwitchDelay", Settings::Server::EnableSwitchDelay},
    {"internalConfig/hasSwitchDoubleTap", Settings::Server::EnableSwitchDoubleTap},
    {"internalConfig/clipboardSharing", Settings::Server::EnableClipboard},
    {"internalConfig/disableLockToScreen", Settings::Server::DisableLockToComputer},
    {"internalConfig/defaultLockToScreenState", Settings::Server::DefaultLockToComputerState},
    {"internalConfig/switchDoubleTap", Settings::Server::SwitchDoubleTap},
    {"internalConfig/relativeMouseMoves", Settings::Server::RelativeMouseMoves},
    {"internalConfig/protocol", Settings::Server::Protocol},
    {"internalConfig/clipboardSharingSize", Settings::Server::ClipboardSize},
    {"internalConfig/win32KeepForeground", ""}, // gone
    {"internalConfig/switchCorner", ""},        // gone
};

constexpr std::string_view kComputerGroup = "computer_";
constexpr std::string_view kOldComputerGroup = "screen_";

using Value = Settings::Value;
using Computer = Settings::Computer;

bool isAsciiLetterOrDigit(char c)
{
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

//! A name that works in the configuration of the server and as a host name
std::string cleanComputerName(const std::string &name)
{
  std::string clean;
  bool isAfterSpace = false;
  for (const char c : name) {
    if (c == ' ' || (c >= '\t' && c <= '\r')) {
      isAfterSpace = true;
      continue;
    }
    if (isAfterSpace)
      clean += '_';
    isAfterSpace = false;
    if (isAsciiLetterOrDigit(c) || c == '_' || c == '-' || c == '.')
      clean += c;
  }
  const auto trim = [&clean] {
    constexpr auto kMarks = "-_.";
    clean.erase(0, clean.find_first_not_of(kMarks));
    clean.erase(clean.find_last_not_of(kMarks) + 1);
  };
  trim();
  if (clean.size() > 255) {
    clean.resize(255);
    trim();
  }
  return clean;
}

Value valueOf(const Entries &entries, const std::string &key)
{
  const auto entry = entries.find(key);
  return entry == entries.end() ? Value() : Value::written(entry->second);
}

//! The parts of an array in @p entries, such as "screens", as the prefix of their keys
std::vector<std::string> array(const Entries &entries, const std::string &name)
{
  std::vector<std::string> parts;
  const int size = valueOf(entries, name + "/size").toInt();
  for (int i = 1; i <= size; ++i)
    parts.push_back(name + "/" + std::to_string(i) + "/");
  return parts;
}

void setIfMissing(Entries &entries, const std::string &key, const Value &value)
{
  if (value.written())
    entries.try_emplace(key, *value.written());
}

//! What belonged to a place in the arrangement is now kept by the name of the
//! computer there, REMOVE FOR 2.0
void moveToComputers(Entries &entries)
{
  for (const auto &place : array(entries, "internalConfig/screens")) {
    const auto name = valueOf(entries, place + "name").toString();
    if (name.empty())
      continue;
    const auto set = [&entries, &name](std::string_view setting, const Value &value) {
      setIfMissing(entries, Computer::key(name, setting), value);
    };
    set(Computer::Name, name);
    set(Computer::SwitchCornerSize, valueOf(entries, place + "switchCornerSize"));

    const auto move = [&](const std::string &list, const std::string &key, const auto &settings, const auto &convert) {
      size_t i = 0;
      for (const auto &part : array(entries, place + list)) {
        if (i < settings.size())
          set(settings[i], convert(valueOf(entries, part + key), i));
        ++i;
      }
    };
    const auto flag = [](const Value &value, size_t) { return Value(value.toBool()); };
    const auto modifier = [](const Value &value, size_t i) {
      const int modifier = value.toInt();
      return Value(valueToKeyboardModifierOption(modifier == -1 ? static_cast<int>(i) : modifier));
    };
    move(
        "fixArray", "fix",
        std::vector{Computer::HalfDuplexCapsLock, Computer::HalfDuplexNumLock, Computer::HalfDuplexScrollLock}, flag
    );
    move(
        "switchCornerArray", "switchCorner",
        std::vector{
            Computer::SwitchCornerTopLeft, Computer::SwitchCornerTopRight, Computer::SwitchCornerBottomLeft,
            Computer::SwitchCornerBottomRight
        },
        flag
    );
    move(
        "modifierArray", "modifier",
        std::vector{
            Computer::ModifierShift, Computer::ModifierCtrl, Computer::ModifierAlt, Computer::ModifierMeta,
            Computer::ModifierSuper, Computer::ModifierAltGr
        },
        modifier
    );

    std::vector<std::string> aliases;
    for (const auto &part : array(entries, place + "aliasArray")) {
      const auto alias = valueOf(entries, part + "alias").toString();
      if (std::ranges::find(aliases, alias) == aliases.end())
        aliases.push_back(alias);
    }
    if (!aliases.empty())
      set(Computer::Aliases, aliases);
  }
}

//! The settings of older versions under their names of now
void upgrade(Entries &entries)
{
  if (const std::string level(Settings::Log::Level); !LogLevel::isOption(valueOf(entries, level).toString()))
    entries[level] = "Info";

  for (const auto &[key, value] : Entries(entries)) {
    if (key.starts_with(kOldComputerGroup))
      entries[std::string(kComputerGroup) + key.substr(kOldComputerGroup.size())] = value;
  }
  for (const auto &[oldKey, newKey] : kNewNames) {
    const auto value = valueOf(entries, std::string(oldKey));
    if (newKey.empty() || !value.written())
      continue;
    const std::string key(newKey);
    if (newKey == Settings::Server::Protocol)
      setIfMissing(entries, key, networkProtocolToOption(static_cast<NetworkProtocol>(value.toInt())));
    else if (newKey == Settings::Server::ClipboardSize)
      setIfMissing(entries, key, value.toInt() / 1024);
    else
      setIfMissing(entries, key, value);
  }
  moveToComputers(entries);
}

//! Removes what this version has no use for
void clean(Entries &entries)
{
  std::erase_if(entries, [](const auto &entry) {
    const auto &[key, value] = entry;
    const auto group = std::string_view(key).substr(0, key.find('/'));
    return kNewNames.contains(key) || key.starts_with(kOldComputerGroup) ||
           (kGroups.contains(group) && std::ranges::find(kValidKeys, key) == kValidKeys.end()) ||
           (group != "internalConfig" && value == IniFile::kNothing);
  });
}

//! The settings file to start with
std::string initialFile()
{
  const auto *set = std::getenv("XDG_CONFIG_HOME");
  const bool isSet = set != nullptr && *set != '\0';
  const auto folder = isSet ? std::string(set) : homePath() + "/Library";
  importOrbitSettings(folder + "/Orbit", folder + "/" + kAppName);

  const auto inFolder = std::string("/") + kAppName + "/" + kAppName + ".conf";
  const auto forAllUsers = "/Library" + inFolder;
  if (!isSet && !fs::exists(folder + inFolder) && fs::exists(forAllUsers))
    return forAllUsers;
  return folder + inFolder;
}

Value computerDefault(std::string_view setting)
{
  const auto has = [&setting](std::string_view part) { return setting.find(part) != std::string_view::npos; };
  if (setting.starts_with("halfDuplex") || has("Left") || has("Right"))
    return false;
  if (setting == Computer::SwitchCornerSize)
    return 0;
  if (setting == Computer::ModifierAlt)
    return keyboardModifierToOption(KeyboardModifier::Alt);
  if (setting == Computer::ModifierAltGr)
    return keyboardModifierToOption(KeyboardModifier::AltGr);
  if (setting == Computer::ModifierCtrl)
    return keyboardModifierToOption(KeyboardModifier::Ctrl);
  if (setting == Computer::ModifierMeta)
    return keyboardModifierToOption(KeyboardModifier::Meta);
  if (setting == Computer::ModifierShift)
    return keyboardModifierToOption(KeyboardModifier::Shift);
  if (setting == Computer::ModifierSuper)
    return keyboardModifierToOption(KeyboardModifier::Super);
  return {};
}

} // namespace

//
// Settings::Value
//

Settings::Value::Value(const std::string &text) : m_written(IniFile::encode(text))
{
  // do nothing
}

Settings::Value::Value(const char *text) : Value(std::string(text))
{
  // do nothing
}

Settings::Value::Value(bool value) : m_written(value ? "true" : "false")
{
  // do nothing
}

Settings::Value::Value(int value) : m_written(std::to_string(value))
{
  // do nothing
}

Settings::Value::Value(double value)
{
  char text[32];
  const auto result = std::to_chars(std::begin(text), std::end(text), value);
  m_written = std::string(text, result.ptr);
}

Settings::Value::Value(const std::vector<std::string> &texts) : m_written(IniFile::encodeList(texts))
{
  // do nothing
}

Settings::Value Settings::Value::written(const std::string &text)
{
  Value value;
  value.m_written = text;
  return value;
}

std::vector<std::string> Settings::Value::toStringList() const
{
  return m_written ? IniFile::decode(*m_written) : std::vector<std::string>();
}

std::string Settings::Value::toString() const
{
  const auto texts = toStringList();
  return texts.size() == 1 ? texts.front() : "";
}

bool Settings::Value::toBool() const
{
  const auto text = toString();
  return !text.empty() && text != "0" && strcasecmp(text.c_str(), "false") != 0;
}

int Settings::Value::toInt() const
{
  const auto text = toString();
  int value = 0;
  const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
  return result.ptr == text.data() + text.size() ? value : 0;
}

double Settings::Value::toDouble() const
{
  const auto text = toString();
  char *end = nullptr;
  // the C locale: a program only gets the one of the user when it asks for it
  const double value = std::strtod(text.c_str(), &end);
  return end == text.c_str() + text.size() ? value : 0;
}

//
// Settings::Store
//

//! The settings in memory; its functions are for one thread at a time
class Settings::Store
{
public:
  Store()
  {
    open(initialFile());
    LOG_INFO("initial settings file: %s", m_file.c_str());
  }

  void open(const std::string &file)
  {
    m_file = fs::absolute(file).lexically_normal();
    m_entries.clear();
    change([](Entries &entries) {
      upgrade(entries);
      clean(entries);
      const std::string name(Core::ComputerName);
      if (valueOf(entries, name).toString().empty()) {
        utsname system{};
        uname(&system);
        entries[name] = IniFile::encode(cleanComputerName(system.nodename));
      }
    });
  }

  //! Has @p edit change what is in the file now
  template <typename Edit> void change(const Edit &edit)
  {
    // the app and the core take turns, or one undoes what the other just set.
    // The lock is on the folder: the file itself is replaced.
    const int folder = ::open(fs::path(m_file).parent_path().c_str(), O_RDONLY | O_CLOEXEC);
    const auto unlock = deskflow::finally([folder] { ::close(folder); });
    flock(folder, LOCK_EX);

    const auto before = IniFile::read(m_file);
    if (before)
      m_entries = *before;
    edit(m_entries);
    // a file that can't be read now keeps what is in it
    if (m_entries != before && (!before || !IniFile::write(m_file, m_entries)))
      LOG_WARN("settings not saved: %s", m_file.c_str());
  }

  std::mutex m_mutex;
  std::string m_file;
  Entries m_entries;
};

Settings::Store &Settings::store()
{
  static Store store;
  return store;
}

//
// Settings
//

std::string Settings::Computer::key(std::string_view computer, std::string_view setting)
{
  return std::string(kComputerGroup) + std::string(computer) + "/" + std::string(setting);
}

void Settings::setSettingsFile(const std::string &settingsFile)
{
  std::scoped_lock lock{store().m_mutex};
  store().open(settingsFile);
  LOG_INFO("settings file changed: %s", store().m_file.c_str());
}

void Settings::reload()
{
  std::scoped_lock lock{store().m_mutex};
  if (auto entries = IniFile::read(store().m_file))
    store().m_entries = std::move(*entries);
  else
    LOG_WARN("settings not read: %s", store().m_file.c_str());
}

Settings::Value Settings::value(std::string_view key)
{
  {
    std::scoped_lock lock{store().m_mutex};
    if (auto value = valueOf(store().m_entries, std::string(key)); value.written())
      return value;
  }
  return defaultValue(key);
}

void Settings::setValue(std::string_view key, const Value &value)
{
  const auto cleaned = key == Core::ComputerName && value.written() ? cleanComputerName(value.toString()) : value;
  std::scoped_lock lock{store().m_mutex};
  if (valueOf(store().m_entries, std::string(key)) == cleaned)
    return;
  store().change([&key, &cleaned](Entries &entries) {
    if (cleaned.written())
      entries[std::string(key)] = *cleaned.written();
    else
      entries.erase(std::string(key));
  });
}

void Settings::replaceGroup(std::string_view group, const std::map<std::string, Value> &values)
{
  const auto prefix = std::string(group) + "/";
  std::scoped_lock lock{store().m_mutex};
  store().change([&prefix, &values](Entries &entries) {
    std::erase_if(entries, [&prefix](const auto &entry) { return entry.first.starts_with(prefix); });
    for (const auto &[key, value] : values) {
      if (value.written())
        entries[prefix + key] = *value.written();
    }
  });
}

void Settings::clear()
{
  std::scoped_lock lock{store().m_mutex};
  store().change([](Entries &entries) { entries.clear(); });
}

Settings::Value Settings::defaultValue(std::string_view key)
{
  if (key.starts_with(kComputerGroup))
    return computerDefault(key.substr(key.find('/') + 1));

  if (key == Security::Certificate)
    return tlsDir() + "/" + kAppId + ".pem";

  if (key == Security::KeySize)
    return 2048;

  if (key == Log::File)
    return homePath() + "/" + kAppId + ".log";

  if (key == Log::Level)
    return "Info";

  if (key == Server::ExternalConfigFile)
    return settingsPath() + "/" + kAppId + "-server.conf";

  if (key == Core::Port)
    return 24800;

  // a client: a new install joins a server, making this computer the server is a choice
  if (key == Core::CoreMode)
    return 1;

  if (key == Client::YScrollScale || key == Client::XScrollScale)
    return 1.0;

  if (key == Server::Protocol)
    return networkProtocolToOption(NetworkProtocol::Barrier);

  if (key == Server::GridWidth)
    return kServerGridWidth;

  if (key == Server::GridHeight)
    return kServerGridHeight;

  if (key == Server::Heartbeat)
    return 5000;

  if (key == Server::SwitchDelay || key == Server::SwitchDoubleTap)
    return 250;

  if (key == Server::ClipboardSize)
    return 5; // 5 MiB

  // the other switches are off without a value too
  if (kOnByDefault.contains(key))
    return true;

  return {};
}

const std::vector<std::string_view> &Settings::validKeys()
{
  return kValidKeys;
}

std::vector<std::string> Settings::knownComputers()
{
  std::vector<std::string> computers;
  std::string lastGroup;
  std::scoped_lock lock{store().m_mutex};
  for (const auto &key : store().m_entries | std::views::keys) {
    const auto group = key.substr(0, key.find('/'));
    if (!key.starts_with(kComputerGroup) || group == lastGroup)
      continue;
    lastGroup = group;
    computers.push_back(valueOf(store().m_entries, group + "/name").toString());
  }
  return computers;
}

NetworkProtocol Settings::networkProtocol()
{
  return networkProtocolFromString(value(Server::Protocol).toString());
}

std::string Settings::settingsFile()
{
  std::scoped_lock lock{store().m_mutex};
  return store().m_file;
}

std::string Settings::settingsPath()
{
  return fs::path(settingsFile()).parent_path();
}

std::string Settings::serverConfigFile()
{
  const auto key = Server::ExternalConfigFile;
  return (value(Server::ExternalConfig).toBool() ? value(key) : defaultValue(key)).toString();
}

std::string Settings::tlsDir()
{
  return settingsPath() + "/tls";
}

std::string Settings::tlsTrustedServersDb()
{
  return tlsDir() + "/trusted-servers";
}

std::string Settings::tlsTrustedClientsDb()
{
  return tlsDir() + "/trusted-clients";
}
