/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

// Config: reading hotkeys, their conditions and actions

#include "server/config/Config.h"

#include "deskflow/KeyTypes.h"

namespace deskflow::server {

InputFilter::Condition *
Config::parseCondition(const ConfigReadContext &s, const std::string &name, const std::vector<std::string> &args)
{
  if (name == "keystroke") {
    if (args.size() != 1) {
      throw ServerConfigReadException(s, "syntax for condition: keystroke(modifiers+key)");
    }

    IPlatformComputer::KeyInfo *keyInfo = s.parseKeystroke(args[0]);

    return new InputFilter::KeystrokeCondition(m_events, keyInfo);
  }

  if (name == "mousebutton") {
    if (args.size() != 1) {
      throw ServerConfigReadException(s, "syntax for condition: mousebutton(modifiers+button)");
    }

    auto mouseInfo = s.parseMouse(args[0]);

    return new InputFilter::MouseButtonCondition(m_events, mouseInfo);
  }

  if (name == "connect") {
    if (args.size() != 1) {
      throw ServerConfigReadException(s, "syntax for condition: connect([computer])");
    }

    std::string computer = args[0];
    if (isComputer(computer)) {
      computer = getCanonicalName(computer);
    } else if (!computer.empty()) {
      throw ServerConfigReadException(s, "unknown computer name \"%{1}\" in connect", computer);
    }

    return new InputFilter::ComputerConnectedCondition(m_events, computer);
  }

  throw ServerConfigReadException(s, "unknown argument \"%{1}\"", name);
}

void Config::parseAction(
    ConfigReadContext &s, const std::string &name, const std::vector<std::string> &args, InputFilter::Rule &rule,
    bool activate
)
{
  InputFilter::Action *action;

  if (name == "keystroke" || name == "keyDown" || name == "keyUp") {
    if (args.size() < 1 || args.size() > 2) {
      throw ServerConfigReadException(s, "syntax for action: keystroke(modifiers+key[,computers])");
    }

    IPlatformComputer::KeyInfo *keyInfo;
    if (args.size() == 1) {
      keyInfo = s.parseKeystroke(args[0]);
    } else {
      std::set<std::string> computers;
      parseComputers(s, args[1], computers);
      keyInfo = s.parseKeystroke(args[0], computers);
    }

    if (name == "keystroke") {
      IPlatformComputer::KeyInfo *keyInfo2 = IKeyState::KeyInfo::alloc(*keyInfo);
      action = new InputFilter::KeystrokeAction(m_events, keyInfo2, true);
      rule.adoptAction(action, true);
      action = new InputFilter::KeystrokeAction(m_events, keyInfo, false);
      activate = false;
    } else if (name == "keyDown") {
      action = new InputFilter::KeystrokeAction(m_events, keyInfo, true);
    } else {
      action = new InputFilter::KeystrokeAction(m_events, keyInfo, false);
    }
  }

  else if (name == "mousebutton" || name == "mouseDown" || name == "mouseUp") {
    if (args.size() != 1) {
      throw ServerConfigReadException(s, "syntax for action: mousebutton(modifiers+button)");
    }

    auto mouseInfo = s.parseMouse(args[0]);

    if (name == "mousebutton") {
      action = new InputFilter::MouseButtonAction(m_events, mouseInfo, true);
      rule.adoptAction(action, true);
      action = new InputFilter::MouseButtonAction(m_events, mouseInfo, false);
      activate = false;
    } else if (name == "mouseDown") {
      action = new InputFilter::MouseButtonAction(m_events, mouseInfo, true);
    } else {
      action = new InputFilter::MouseButtonAction(m_events, mouseInfo, false);
    }
  }

  /* XXX -- not supported
          else if (name == "modifier") {
                  if (args.size() != 1) {
                          throw ServerConfigReadException(s, "syntax for action:
     modifier(modifiers)");
                  }

                  KeyModifierMask mask = s.parseModifier(args[0]);

                  action = new InputFilter::ModifierAction(mask, ~mask);
          }
  */

  else if (name == "switchToScreen") {
    if (args.size() != 1) {
      throw ServerConfigReadException(s, "syntax for action: switchToScreen(name)");
    }

    std::string computer = args[0];
    if (isComputer(computer)) {
      computer = getCanonicalName(computer);
    } else if (!computer.empty()) {
      throw ServerConfigReadException(s, "unknown computer name in switchToScreen");
    }

    action = new InputFilter::SwitchToComputerAction(m_events, computer);
  }

  else if (name == "switchInDirection") {
    if (args.size() != 1) {
      throw ServerConfigReadException(s, "syntax for action: switchInDirection(<left|right|up|down>)");
    }

    Direction direction;
    using enum Direction;
    if (args[0] == "left") {
      direction = Left;
    } else if (args[0] == "right") {
      direction = Right;
    } else if (args[0] == "up") {
      direction = Top;
    } else if (args[0] == "down") {
      direction = Bottom;
    } else {
      throw ServerConfigReadException(s, "unknown direction \"%{1}\" in switchToScreen", args[0]);
    }

    action = new InputFilter::SwitchInDirectionAction(m_events, direction);
  }

  else if (name == "switchToNextScreen") {
    if (!args.empty()) {
      throw ServerConfigReadException(s, "syntax for action: switchToNextScreen");
    }

    action = new InputFilter::SwitchToNextComputerAction(m_events);
  }

  else if (name == "lockCursorToScreen") {
    if (args.size() > 1) {
      throw ServerConfigReadException(s, "syntax for action: lockCursorToScreen([{off|on|toggle}])");
    }

    InputFilter::LockCursorToComputerAction::Mode mode = InputFilter::LockCursorToComputerAction::kToggle;
    if (args.size() == 1) {
      if (args[0] == "off") {
        mode = InputFilter::LockCursorToComputerAction::kOff;
      } else if (args[0] == "on") {
        mode = InputFilter::LockCursorToComputerAction::kOn;
      } else if (args[0] == "toggle") {
        mode = InputFilter::LockCursorToComputerAction::kToggle;
      } else {
        throw ServerConfigReadException(s, "syntax for action: lockCursorToScreen([{off|on|toggle}])");
      }
    }

    if (mode != InputFilter::LockCursorToComputerAction::kOff) {
      m_hasLockToComputerAction = true;
    }

    action = new InputFilter::LockCursorToComputerAction(m_events, mode);
  }

  else if (name == "restartServer") {
    if (args.size() > 1) {
      throw ServerConfigReadException(s, "syntax for action: restartServer([{{restart}}])");
    }

    InputFilter::RestartServer::Mode mode = InputFilter::RestartServer::restart;

    if (args.size() == 1) {
      if (args[0] == "restart") {
        mode = InputFilter::RestartServer::restart;
      } else {
        throw ServerConfigReadException(s, "syntax for action: restartServer([{restart}])");
      }
    }

    action = new InputFilter::RestartServer(mode);
  }

  else if (name == "keyboardBroadcast") {
    if (args.size() > 2) {
      throw ServerConfigReadException(s, "syntax for action: keyboardBroadcast([{off|on|toggle}[,computers]])");
    }

    InputFilter::KeyboardBroadcastAction::Mode mode = InputFilter::KeyboardBroadcastAction::kToggle;
    if (args.size() >= 1) {
      if (args[0] == "off") {
        mode = InputFilter::KeyboardBroadcastAction::kOff;
      } else if (args[0] == "on") {
        mode = InputFilter::KeyboardBroadcastAction::kOn;
      } else if (args[0] == "toggle") {
        mode = InputFilter::KeyboardBroadcastAction::kToggle;
      } else {
        throw ServerConfigReadException(
            s, "syntax for action: "
               "keyboardBroadcast([{off|on|toggle}[,computers]])"
        );
      }
    }

    std::set<std::string> computers;
    if (args.size() >= 2) {
      parseComputers(s, args[1], computers);
    }

    action = new InputFilter::KeyboardBroadcastAction(m_events, mode, computers);
  }

  else {
    throw ServerConfigReadException(s, "unknown action argument \"%{1}\"", name);
  }

  rule.adoptAction(action, activate);
}

void Config::parseComputers(
    const ConfigReadContext &c, const std::string_view &s, std::set<std::string> &computers
) const
{
  computers.clear();

  std::string::size_type i = 0;
  while (i < s.size()) {
    // find end of next computer name
    std::string::size_type j = s.find(':', i);
    if (j == std::string::npos) {
      j = s.size();
    }

    // extract name
    std::string rawName;
    i = s.find_first_not_of(" \t", i);
    if (i < j) {
      rawName = s.substr(i, s.find_last_not_of(" \t", j - 1) - i + 1);
    }

    // add name
    if (rawName == "*") {
      computers.insert("*");
    } else if (!rawName.empty()) {
      std::string name = getCanonicalName(rawName);
      if (name.empty()) {
        throw ServerConfigReadException(c, "unknown computer name \"%{1}\"", rawName);
      }
      computers.insert(name);
    }

    // next
    i = j + 1;
  }
}

} // namespace deskflow::server
