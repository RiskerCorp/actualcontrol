/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

// Config: reading the sections of a configuration file

#include "server/config/Config.h"

#include "deskflow/OptionTypes.h"
#include "net/SocketException.h"
#include "server/core/Server.h"

#include <istream>

namespace deskflow::server {

//
// Config I/O
//

std::istream &operator>>(std::istream &s, Config &config)
{
  ConfigReadContext context(s);
  config.read(context);
  return s;
}

void Config::read(ConfigReadContext &context)
{
  Config tmp(m_events);
  const auto computers = Settings::knownComputers();
  for (const auto &computer : computers) {
    if (computer.isEmpty())
      continue;
    const auto computerName = computer.toStdString();

    if (!isValidComputerName(computerName)) {
      throw ServerConfigReadException(context, "invalid computer name \"%{1}\"", computerName);
    }

    // add the computer to the configuration
    if (!tmp.addComputer(computerName)) {
      throw ServerConfigReadException(context, "duplicate computer name \"%{1}\"", computerName);
    }
  }
  while (context.getStream()) {
    tmp.readSection(context);
  }
  *this = tmp;
}

void Config::readSection(ConfigReadContext &s)
{
  static const char s_section[] = "section:";
  static const char s_options[] = "options";
  static const char s_screens[] = "screens";
  static const char s_links[] = "links";
  static const char s_aliases[] = "aliases";

  std::string line;
  if (!s.readLine(line)) {
    // no more sections
    return;
  }

  // should be a section header
  if (line.find(s_section) != 0) {
    throw ServerConfigReadException(s, "found data outside section");
  }

  // get section name
  std::string::size_type i = line.find_first_not_of(" \t", sizeof(s_section) - 1);
  if (i == std::string::npos) {
    throw ServerConfigReadException(s, "section name is missing");
  }
  std::string name = line.substr(i);
  i = name.find_first_of(" \t");
  if (i != std::string::npos) {
    throw ServerConfigReadException(s, "unexpected data after section name");
  }

  // read section
  if (name == s_options) {
    readSectionOptions(s);
  } else if (name == s_screens) {
    readSectionScreens(s);
  } else if (name == s_aliases) {
    readSectionAliases(s);
  } else if (name == s_links) {
    readSectionLinks(s);
  } else {
    throw ServerConfigReadException(s, "unknown section name \"%{1}\"", name);
  }
}

void Config::readSectionOptions(ConfigReadContext &s)
{
  if (Settings::value(Settings::Server::EnableHeartbeat).toBool()) {
    addOption("", kOptionHeartbeat, Settings::value(Settings::Server::Heartbeat).toInt());
  }

  if (Settings::value(Settings::Server::EnableSwitchDelay).toBool()) {
    addOption("", kOptionComputerSwitchDelay, Settings::value(Settings::Server::SwitchDelay).toInt());
  }

  if (Settings::value(Settings::Server::EnableSwitchDoubleTap).toBool()) {
    addOption("", kOptionComputerSwitchTwoTap, Settings::value(Settings::Server::SwitchDoubleTap).toInt());
  }

  addOption(
      "", kOptionDefaultLockToComputerState, Settings::value(Settings::Server::DefaultLockToComputerState).toBool()
  );
  addOption("", kOptionDisableLockToComputer, Settings::value(Settings::Server::DisableLockToComputer).toBool());
  addOption("", kOptionRelativeMouseMoves, Settings::value(Settings::Server::RelativeMouseMoves).toBool());
  addOption("", kOptionTrackpadGestures, Settings::value(Settings::Server::TrackpadGestures).toBool());
  addOption("", kOptionTouchIdInMenuBar, Settings::value(Settings::Server::TouchIdInMenuBar).toBool());
  addOption("", kOptionWin32KeepForeground, Settings::value(Settings::Server::Win32KeepForeground).toBool());
  addOption("", kOptionClipboardSharing, Settings::value(Settings::Server::EnableClipboard).toBool());
  // Actual Control shares text only through the clipboard (files go by drag and drop),
  // so the limit is fixed at 5 MiB
  constexpr unsigned kClipboardLimitMiB = 5;
  addOption("", kOptionClipboardSharingSize, kClipboardLimitMiB * 1024);
  addOption("", kOptionFileDragDrop, Settings::value(Settings::Server::EnableFileDragDrop).toBool());

  if (const auto address = Settings::value(Settings::Core::Interface).toString(); !address.isEmpty()) {
    m_deskflowAddress = NetworkAddress(address.toStdString(), Settings::value(Settings::Core::Port).toInt());
  } else {
    m_deskflowAddress = NetworkAddress(Settings::value(Settings::Core::Port).toInt());
  }
  try {
    m_deskflowAddress.resolve();
  } catch (SocketAddressException &e) {
    throw ServerConfigReadException(s, std::string("invalid address argument ") + e.what());
  }

  std::string line;
  while (s.readLine(line)) {
    if (line == "end") {
      return;
    } else if (const auto l = QString::fromStdString(line).simplified();
               !l.startsWith(QStringLiteral("keystroke")) && !l.startsWith(QStringLiteral("mousepress"))) {
      continue;
    }

    // parse argument:  `nameAndArgs = [values][;[values]]'
    //   nameAndArgs  := <name>[(arg[,...])]
    //   values       := valueAndArgs[,valueAndArgs]...
    //   valueAndArgs := <value>[(arg[,...])]
    std::string::size_type i = 0;
    std::string name;
    std::string value;
    ConfigReadContext::ArgList nameArgs;
    ConfigReadContext::ArgList valueArgs;
    s.parseNameWithArgs("name", line, "=", i, name, nameArgs);
    ++i;
    s.parseNameWithArgs("value", line, ",;\n", i, value, valueArgs);

    // make filter rule
    InputFilter::Rule rule(parseCondition(s, name, nameArgs));

    // save first action (if any)
    if (!value.empty() || line[i] != ';') {
      parseAction(s, value, valueArgs, rule, true);
    }

    // get remaining activate actions
    while (i < line.length() && line[i] != ';') {
      ++i;
      s.parseNameWithArgs("value", line, ",;\n", i, value, valueArgs);
      parseAction(s, value, valueArgs, rule, true);
    }

    // get deactivate actions
    if (i < line.length() && line[i] == ';') {
      // allow trailing ';'
      i = line.find_first_not_of(" \t", i + 1);
      if (i == std::string::npos) {
        i = line.length();
      } else {
        --i;
      }

      // get actions
      while (i < line.length()) {
        ++i;
        s.parseNameWithArgs("value", line, ",\n", i, value, valueArgs);
        parseAction(s, value, valueArgs, rule, false);
      }
    }

    // add rule
    m_inputFilter.addFilterRule(rule);
  }
  throw ServerConfigReadException(s, "unexpected end of options section");
}

void Config::readSectionScreens(ConfigReadContext &s)
{
  qWarning(
  ) << "Your server config has a screen section. Screens have moved to the general config this section will not be "
       "parsed.";
  std::string line;
  std::string screen;
  while (s.readLine(line)) {
    // check for end of section
    if (line == "end") {
      return;
    }
  }
  throw ServerConfigReadException(s, "unexpected end of screens section");
}

void Config::readSectionLinks(ConfigReadContext &s)
{
  std::string line;
  std::string computer;
  while (s.readLine(line)) {
    // check for end of section
    if (line == "end") {
      return;
    }

    // see if it's the next computer
    if (line[line.size() - 1] == ':') {
      // strip :
      computer = line.substr(0, line.size() - 1);

      // verify we know about the computer
      if (!isComputer(computer)) {
        throw ServerConfigReadException(s, "unknown computer name \"%{1}\"", computer);
      }
      if (!isCanonicalName(computer)) {
        throw ServerConfigReadException(s, "cannot use computer name alias here");
      }
    } else if (computer.empty()) {
      throw ServerConfigReadException(s, "argument before first computer");
    } else {
      // parse argument:  `<name>[(<s0>,<e0>)]=<value>[(<s1>,<e1>)]'
      // the stuff in brackets is optional.  interval values must be
      // in the range [0,100] and start < end.  if not given the
      // interval is taken to be (0,100).
      std::string::size_type i = 0;
      std::string side;
      std::string dstComputer;
      std::string srcArgString;
      std::string dstArgString;
      ConfigReadContext::ArgList srcArgs;
      ConfigReadContext::ArgList dstArgs;
      s.parseNameWithArgs("link", line, "=", i, side, srcArgs);
      ++i;
      s.parseNameWithArgs("computer", line, "", i, dstComputer, dstArgs);
      Interval srcInterval(s.parseInterval(srcArgs));
      Interval dstInterval(s.parseInterval(dstArgs));

      // handle argument
      using enum Direction;
      Direction dir;
      if (side == "left") {
        dir = Left;
      } else if (side == "right") {
        dir = Right;
      } else if (side == "up") {
        dir = Top;
      } else if (side == "down") {
        dir = Bottom;
      } else {
        // unknown argument
        throw ServerConfigReadException(s, "unknown side \"%{1}\" in link", side);
      }
      if (!isComputer(dstComputer)) {
        throw ServerConfigReadException(s, "unknown computer name \"%{1}\"", dstComputer);
      }
      if (!connect(
              computer, dir, srcInterval.first, srcInterval.second, dstComputer, dstInterval.first, dstInterval.second
          )) {
        throw ServerConfigReadException(s, "overlapping range");
      }
    }
  }
  throw ServerConfigReadException(s, "unexpected end of links section");
}

void Config::readSectionAliases(ConfigReadContext &s)
{
  qWarning(
  ) << "Your server config has an alias section. Alias have moved to the general config this section will no be "
       "parsed.";
  std::string line;
  while (s.readLine(line)) {
    if (line == "end") {
      return;
    }
  }
  throw ServerConfigReadException(s, "unexpected end of aliases section");
}

} // namespace deskflow::server
