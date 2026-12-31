/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2004 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <Carbon/Carbon.h>

// Note that some virtual keys codes appear more than once.  The
// first instance of a virtual key code maps to the KeyID that we
// want to generate for that code.  The others are for mapping
// different KeyIDs to a single key code.
static const uint32_t s_shiftVK = kVK_Shift;
static const uint32_t s_controlVK = kVK_Control;
static const uint32_t s_altVK = kVK_Option;
static const uint32_t s_superVK = kVK_Command;
static const uint32_t s_capsLockVK = kVK_CapsLock;
static const uint32_t s_shiftRightVK = kVK_RightShift;
static const uint32_t s_controlRightVK = kVK_RightControl;
static const uint32_t s_altRightVK = kVK_RightOption;
static const uint32_t s_superRightVK = kVK_RightCommand;
static const uint32_t s_numLockVK = kVK_ANSI_KeypadClear; // 71

static const uint32_t s_brightnessUp = 144;
static const uint32_t s_brightnessDown = 145;
static const uint32_t s_missionControlVK = 160;
static const uint32_t s_launchpadVK = 131;
// the top row of Apple keyboards since 2021 (F4, F5, F6)
static const uint32_t s_spotlightVK = 177;
static const uint32_t s_dictationVK = 176;
static const uint32_t s_doNotDisturbVK = 178;

static const uint32_t s_osxNumLock = 1 << 16;
