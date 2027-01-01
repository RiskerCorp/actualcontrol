/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "KeyModifierID.h"

#include <array>
#include <cstdint>
#include <string>
#include <strings.h>

enum class KeyboardModifier : int8_t
{
  DefaultMod = -1,
  Shift,
  Ctrl,
  Alt,
  Meta,
  Super,
  AltGr,
  None
};

//! Their names in the settings, in the order of KeyboardModifier
inline constexpr std::array kModifierOptions{"shift", "ctrl", "alt", "meta", "super", "altgr", "none"};

inline std::string valueToKeyboardModifierOption(int modifier)
{
  return modifier < 0 || modifier >= static_cast<int>(kModifierOptions.size()) ? "" : kModifierOptions[modifier];
}

inline std::string keyboardModifierToOption(KeyboardModifier modifier)
{
  return valueToKeyboardModifierOption(static_cast<int>(modifier));
}

inline KeyboardModifier keyboardModifierFromString(const std::string &modifier)
{
  for (size_t i = 0; i < kModifierOptions.size(); ++i) {
    if (strcasecmp(modifier.c_str(), kModifierOptions[i]) == 0)
      return static_cast<KeyboardModifier>(i);
  }
  return KeyboardModifier::DefaultMod;
}

//! A KeyModifierID, or -1
inline int32_t modifierIDValueFromString(const std::string &modifier)
{
  switch (keyboardModifierFromString(modifier)) {
    using enum KeyboardModifier;
  case Shift:
    return static_cast<int32_t>(kKeyModifierIDShift);
  case Ctrl:
    return static_cast<int32_t>(kKeyModifierIDControl);
  case Alt:
    return static_cast<int32_t>(kKeyModifierIDAlt);
  case AltGr:
    return static_cast<int32_t>(kKeyModifierIDAltGr);
  case Meta:
    return static_cast<int32_t>(kKeyModifierIDMeta);
  case Super:
    return static_cast<int32_t>(kKeyModifierIDSuper);
  case None:
    return static_cast<int32_t>(kKeyModifierIDNull);
  default:
    return -1;
  }
}
