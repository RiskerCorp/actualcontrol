/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <string>

//! Takes over the settings of Orbit, the name of this app until December 2026
/*!
Copies the folder @p orbitDir to @p newDir and gives the files their new names:
the settings, the arrangement of the computers, the certificate and the trusted
computers. Orbit's own folder stays as it is. Does nothing if @p newDir exists.

@return whether the settings were taken over
*/
bool importOrbitSettings(const std::string &orbitDir, const std::string &newDir);
