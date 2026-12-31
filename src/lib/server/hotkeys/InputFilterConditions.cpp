/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2005 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

// InputFilter: what starts a rule

#include "deskflow/keyboard/KeyMap.h"
#include "server/PrimaryClient.h"
#include "server/core/Server.h"
#include "server/hotkeys/InputFilter.h"

#include <cstdlib>

// -----------------------------------------------------------------------------
// Input Filter Condition Classes
// -----------------------------------------------------------------------------

void InputFilter::Condition::enablePrimary(PrimaryClient *)
{
  // do nothing
}

void InputFilter::Condition::disablePrimary(PrimaryClient *)
{
  // do nothing
}

InputFilter::KeystrokeCondition::KeystrokeCondition(IEventQueue *events, IPlatformComputer::KeyInfo *info)
    : m_key(info->m_key),
      m_mask(info->m_mask),
      m_events(events)
{
  free(info);
}

InputFilter::KeystrokeCondition::KeystrokeCondition(IEventQueue *events, KeyID key, KeyModifierMask mask)
    : m_key(key),
      m_mask(mask),
      m_events(events)
{
  // do nothing
}

KeyID InputFilter::KeystrokeCondition::getKey() const
{
  return m_key;
}

KeyModifierMask InputFilter::KeystrokeCondition::getMask() const
{
  return m_mask;
}

InputFilter::Condition *InputFilter::KeystrokeCondition::clone() const
{
  return new KeystrokeCondition(m_events, m_key, m_mask);
}

std::string InputFilter::KeystrokeCondition::format() const
{
  return deskflow::string::sprintf("keystroke(%s)", deskflow::KeyMap::formatKey(m_key, m_mask).c_str());
}

InputFilter::FilterStatus InputFilter::KeystrokeCondition::match(const Event &event)
{
  using enum FilterStatus;
  FilterStatus status;

  // check for hotkey events
  if (EventTypes type = event.getType(); type == EventTypes::PrimaryComputerHotkeyDown) {
    status = Activate;
  } else if (type == EventTypes::PrimaryComputerHotkeyUp) {
    status = Deactivate;
  } else {
    return NoMatch;
  }

  // check if it's our hotkey
  if (const auto *kinfo = static_cast<IPlatformComputer::HotKeyInfo *>(event.getData()); kinfo->m_id != m_id) {
    return NoMatch;
  }

  return status;
}

void InputFilter::KeystrokeCondition::enablePrimary(PrimaryClient *primary)
{
  m_id = primary->registerHotKey(m_key, m_mask);
}

void InputFilter::KeystrokeCondition::disablePrimary(PrimaryClient *primary)
{
  primary->unregisterHotKey(m_id);
  m_id = 0;
}

InputFilter::MouseButtonCondition::MouseButtonCondition(IEventQueue *events, const IPlatformComputer::ButtonInfo &info)
    : m_button(info.m_button),
      m_mask(info.m_mask),
      m_events(events)
{
  // do nothing
}

InputFilter::MouseButtonCondition::MouseButtonCondition(IEventQueue *events, ButtonID button, KeyModifierMask mask)
    : m_button(button),
      m_mask(mask),
      m_events(events)
{
  // do nothing
}

ButtonID InputFilter::MouseButtonCondition::getButton() const
{
  return m_button;
}

KeyModifierMask InputFilter::MouseButtonCondition::getMask() const
{
  return m_mask;
}

InputFilter::Condition *InputFilter::MouseButtonCondition::clone() const
{
  return new MouseButtonCondition(m_events, m_button, m_mask);
}

std::string InputFilter::MouseButtonCondition::format() const
{
  std::string key = deskflow::KeyMap::formatKey(kKeyNone, m_mask);
  if (!key.empty()) {
    key += "+";
  }
  return deskflow::string::sprintf("mousebutton(%s%d)", key.c_str(), m_button);
}

InputFilter::FilterStatus InputFilter::MouseButtonCondition::match(const Event &event)
{
  static const KeyModifierMask s_ignoreMask =
      KeyModifierAltGr | KeyModifierCapsLock | KeyModifierNumLock | KeyModifierScrollLock;

  FilterStatus status;

  using enum FilterStatus;
  // check for hotkey events
  if (EventTypes type = event.getType(); type == EventTypes::PrimaryComputerButtonDown) {
    status = Activate;
  } else if (type == EventTypes::PrimaryComputerButtonUp) {
    status = Deactivate;
  } else {
    return NoMatch;
  }

  // check if it's the right button and modifiers.  ignore modifiers
  // that cannot be combined with a mouse button.
  if (const auto *minfo = static_cast<IPlatformComputer::ButtonInfo *>(event.getData());
      minfo->m_button != m_button || (minfo->m_mask & ~s_ignoreMask) != m_mask) {
    return NoMatch;
  }

  return status;
}

InputFilter::ComputerConnectedCondition::ComputerConnectedCondition(IEventQueue *events, const std::string &computer)
    : m_computer(computer),
      m_events(events)
{
  // do nothing
}

InputFilter::Condition *InputFilter::ComputerConnectedCondition::clone() const
{
  return new ComputerConnectedCondition(m_events, m_computer);
}

std::string InputFilter::ComputerConnectedCondition::format() const
{
  return deskflow::string::sprintf("connect(%s)", m_computer.c_str());
}

InputFilter::FilterStatus InputFilter::ComputerConnectedCondition::match(const Event &event)
{
  if (event.getType() == EventTypes::ServerConnected) {
    const auto *info = static_cast<Server::ComputerConnectedInfo *>(event.getData());
    if (m_computer == info->m_computer || m_computer.empty()) {
      return FilterStatus::Activate;
    }
  }

  return FilterStatus::NoMatch;
}
