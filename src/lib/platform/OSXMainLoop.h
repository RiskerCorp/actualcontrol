/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2027 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

//! Handles what macOS sends to the main thread, until stopMainLoop()
void runMainLoop();
//! Any thread; what was sent to the main thread before it is still done
void stopMainLoop();
