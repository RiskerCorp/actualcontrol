/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2005 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

// InputFilter: what a rule does

#include "deskflow/keyboard/KeyMap.h"
#include "server/core/Server.h"
#include "server/hotkeys/InputFilter.h"

#include <cstdlib>

// -----------------------------------------------------------------------------
// Input Filter Action Classes
// -----------------------------------------------------------------------------

InputFilter::LockCursorToComputerAction::LockCursorToComputerAction(IEventQueue *events, Mode mode)
    : m_mode(mode),
      m_events(events)
{
  // do nothing
}

InputFilter::LockCursorToComputerAction::Mode InputFilter::LockCursorToComputerAction::getMode() const
{
  return m_mode;
}

InputFilter::Action *InputFilter::LockCursorToComputerAction::clone() const
{
  return new LockCursorToComputerAction(*this);
}

std::string InputFilter::LockCursorToComputerAction::format() const
{
  static const char *s_mode[] = {"off", "on", "toggle"};

  return deskflow::string::sprintf("lockCursorToScreen(%s)", s_mode[m_mode]);
}

void InputFilter::LockCursorToComputerAction::perform(const Event &event)
{
  static const Server::LockCursorToComputerInfo::State s_state[] = {
      Server::LockCursorToComputerInfo::kOff, Server::LockCursorToComputerInfo::kOn,
      Server::LockCursorToComputerInfo::kToggle
  };

  // send event
  auto *info = new Server::LockCursorToComputerInfo(s_state[m_mode]);
  m_events->addEvent(
      Event(EventTypes::ServerLockCursorToComputer, event.getTarget(), info, Event::EventFlags::DeliverImmediately)
  );
}

InputFilter::RestartServer::RestartServer(Mode mode) : m_mode(mode)
{
  // do nothing
}

InputFilter::RestartServer::Mode InputFilter::RestartServer::getMode() const
{
  return m_mode;
}

InputFilter::Action *InputFilter::RestartServer::clone() const
{
  return new RestartServer(*this);
}

std::string InputFilter::RestartServer::format() const
{
  static const char *s_mode[] = {"restart"};

  return deskflow::string::sprintf("restartServer(%s)", s_mode[m_mode]);
}

void InputFilter::RestartServer::perform(const Event &)
{
  // HACK Super hack we should gracefully exit
  exit(0);
}

InputFilter::SwitchToComputerAction::SwitchToComputerAction(IEventQueue *events, const std::string &computer)
    : m_computer(computer),
      m_events(events)
{
  // do nothing
}

std::string InputFilter::SwitchToComputerAction::getComputer() const
{
  return m_computer;
}

InputFilter::Action *InputFilter::SwitchToComputerAction::clone() const
{
  return new SwitchToComputerAction(*this);
}

std::string InputFilter::SwitchToComputerAction::format() const
{
  return deskflow::string::sprintf("switchToScreen(%s)", m_computer.c_str());
}

void InputFilter::SwitchToComputerAction::perform(const Event &event)
{
  // pick computer name.  if m_computer is empty then use the computer from
  // event if it has one.
  std::string computer = m_computer;
  if (computer.empty() && event.getType() == EventTypes::ServerConnected) {
    const auto *info = static_cast<Server::ComputerConnectedInfo *>(event.getData());
    computer = info->m_computer;
  }

  // send event
  auto *info = new Server::SwitchToComputerInfo(computer);
  m_events->addEvent(
      Event(EventTypes::ServerSwitchToComputer, event.getTarget(), info, Event::EventFlags::DeliverImmediately)
  );
}

InputFilter::SwitchInDirectionAction::SwitchInDirectionAction(IEventQueue *events, Direction direction)
    : m_direction(direction),
      m_events(events)
{
  // do nothing
}

Direction InputFilter::SwitchInDirectionAction::getDirection() const
{
  return m_direction;
}

InputFilter::Action *InputFilter::SwitchInDirectionAction::clone() const
{
  return new SwitchInDirectionAction(*this);
}

std::string InputFilter::SwitchInDirectionAction::format() const
{
  static const char *s_names[] = {"", "left", "right", "up", "down"};

  return deskflow::string::sprintf("switchInDirection(%s)", s_names[static_cast<int>(m_direction)]);
}

void InputFilter::SwitchInDirectionAction::perform(const Event &event)
{
  auto *info = new Server::SwitchInDirectionInfo(m_direction);
  m_events->addEvent(
      Event(EventTypes::ServerSwitchInDirection, event.getTarget(), info, Event::EventFlags::DeliverImmediately)
  );
}

InputFilter::SwitchToNextComputerAction::SwitchToNextComputerAction(IEventQueue *events) : m_events(events)
{
  // do nothing
}

InputFilter::Action *InputFilter::SwitchToNextComputerAction::clone() const
{
  return new SwitchToNextComputerAction(*this);
}

std::string InputFilter::SwitchToNextComputerAction::format() const
{
  return "switchToNextScreen()";
}

void InputFilter::SwitchToNextComputerAction::perform(const Event &event)
{
  m_events->addEvent(
      Event(EventTypes::ServerToggleComputer, event.getTarget(), nullptr, Event::EventFlags::DeliverImmediately)
  );
}

InputFilter::KeyboardBroadcastAction::KeyboardBroadcastAction(IEventQueue *events, Mode mode)
    : m_mode(mode),
      m_events(events)
{
  // do nothing
}

InputFilter::KeyboardBroadcastAction::KeyboardBroadcastAction(
    IEventQueue *events, Mode mode, const std::set<std::string> &computers
)
    : m_mode(mode),
      m_computers(IKeyState::KeyInfo::join(computers)),
      m_events(events)
{
  // do nothing
}

InputFilter::KeyboardBroadcastAction::Mode InputFilter::KeyboardBroadcastAction::getMode() const
{
  return m_mode;
}

std::set<std::string> InputFilter::KeyboardBroadcastAction::getComputers() const
{
  std::set<std::string> computers;
  IKeyState::KeyInfo::split(m_computers.c_str(), computers);
  return computers;
}

InputFilter::Action *InputFilter::KeyboardBroadcastAction::clone() const
{
  return new KeyboardBroadcastAction(*this);
}

std::string InputFilter::KeyboardBroadcastAction::format() const
{
  static const char *s_mode[] = {"off", "on", "toggle"};
  static const char *s_name = "keyboardBroadcast";

  if (m_computers.empty() || m_computers[0] == '*') {
    return deskflow::string::sprintf("%s(%s)", s_name, s_mode[m_mode]);
  } else {
    return deskflow::string::sprintf(
        "%s(%s,%.*s)", s_name, s_mode[m_mode], static_cast<int>(m_computers.size() >= 2 ? m_computers.size() - 2 : 0),
        m_computers.c_str() + 1
    );
  }
}

void InputFilter::KeyboardBroadcastAction::perform(const Event &event)
{
  static const Server::KeyboardBroadcastInfo::State s_state[] = {
      Server::KeyboardBroadcastInfo::kOff, Server::KeyboardBroadcastInfo::kOn, Server::KeyboardBroadcastInfo::kToggle
  };

  // send event
  auto *info = new Server::KeyboardBroadcastInfo(s_state[m_mode], m_computers);
  m_events->addEvent(
      Event(EventTypes::ServerKeyboardBroadcast, event.getTarget(), info, Event::EventFlags::DeliverImmediately)
  );
}

InputFilter::KeystrokeAction::KeystrokeAction(IEventQueue *events, IPlatformComputer::KeyInfo *info, bool press)
    : m_keyInfo(info),
      m_press(press),
      m_events(events)
{
  // do nothing
}

InputFilter::KeystrokeAction::~KeystrokeAction()
{
  free(m_keyInfo);
}

void InputFilter::KeystrokeAction::adoptInfo(IPlatformComputer::KeyInfo *info)
{
  free(m_keyInfo);
  m_keyInfo = info;
}

const IPlatformComputer::KeyInfo *InputFilter::KeystrokeAction::getInfo() const
{
  return m_keyInfo;
}

bool InputFilter::KeystrokeAction::isOnPress() const
{
  return m_press;
}

InputFilter::Action *InputFilter::KeystrokeAction::clone() const
{
  IKeyState::KeyInfo *info = IKeyState::KeyInfo::alloc(*m_keyInfo);
  return new KeystrokeAction(m_events, info, m_press);
}

std::string InputFilter::KeystrokeAction::format() const
{
  const char *type = formatName();

  if (m_keyInfo->m_computers[0] == '\0') {
    return deskflow::string::sprintf(
        "%s(%s)", type, deskflow::KeyMap::formatKey(m_keyInfo->m_key, m_keyInfo->m_mask).c_str()
    );
  } else if (m_keyInfo->m_computers[0] == '*') {
    return deskflow::string::sprintf(
        "%s(%s,*)", type, deskflow::KeyMap::formatKey(m_keyInfo->m_key, m_keyInfo->m_mask).c_str()
    );
  } else {
    return deskflow::string::sprintf(
        "%s(%s,%s)", type, deskflow::KeyMap::formatKey(m_keyInfo->m_key, m_keyInfo->m_mask).c_str(),
        m_keyInfo->m_computers.c_str()
    );
  }
}

void InputFilter::KeystrokeAction::perform(const Event &event)
{
  using enum EventTypes;
  using Flags = Event::EventFlags;

  EventTypes type = m_press ? KeyStateKeyDown : KeyStateKeyUp;

  m_events->addEvent(Event(PrimaryComputerFakeInputBegin, event.getTarget(), nullptr, Flags::DeliverImmediately));
  m_events->addEvent(Event(type, event.getTarget(), m_keyInfo, Flags::DeliverImmediately | Flags::DontFreeData));
  m_events->addEvent(Event(PrimaryComputerFakeInputEnd, event.getTarget(), nullptr, Flags::DeliverImmediately));
}

const char *InputFilter::KeystrokeAction::formatName() const
{
  return (m_press ? "keyDown" : "keyUp");
}

InputFilter::MouseButtonAction::MouseButtonAction(
    IEventQueue *events, const IPlatformComputer::ButtonInfo &info, bool press
)
    : m_buttonInfo(info),
      m_press(press),
      m_events(events)
{
  // do nothing
}

const IPlatformComputer::ButtonInfo &InputFilter::MouseButtonAction::getInfo() const
{
  return m_buttonInfo;
}

bool InputFilter::MouseButtonAction::isOnPress() const
{
  return m_press;
}

InputFilter::Action *InputFilter::MouseButtonAction::clone() const
{
  return new MouseButtonAction(m_events, m_buttonInfo, m_press);
}

std::string InputFilter::MouseButtonAction::format() const
{
  const char *type = formatName();

  std::string key = deskflow::KeyMap::formatKey(kKeyNone, m_buttonInfo.m_mask);
  return deskflow::string::sprintf("%s(%s%s%d)", type, key.c_str(), key.empty() ? "" : "+", m_buttonInfo.m_button);
}

void InputFilter::MouseButtonAction::perform(const Event &event)

{
  // send modifiers
  using enum EventTypes;
  IPlatformComputer::KeyInfo *modifierInfo = nullptr;
  if (m_buttonInfo.m_mask != 0) {
    KeyID key = m_press ? kKeySetModifiers : kKeyClearModifiers;
    modifierInfo = IKeyState::KeyInfo::alloc(key, m_buttonInfo.m_mask, 0, 1);
    m_events->addEvent(Event(KeyStateKeyDown, event.getTarget(), modifierInfo, Event::EventFlags::DeliverImmediately));
  }

  // send button
  EventTypes type = m_press ? PrimaryComputerButtonDown : PrimaryComputerButtonUp;
  m_events->addEvent(Event(
      type, event.getTarget(), &m_buttonInfo, Event::EventFlags::DeliverImmediately | Event::EventFlags::DontFreeData
  ));
}

const char *InputFilter::MouseButtonAction::formatName() const
{
  return (m_press ? "mouseDown" : "mouseUp");
}
