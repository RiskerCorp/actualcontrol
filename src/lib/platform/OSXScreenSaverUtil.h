/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#if defined(__cplusplus)
extern "C"
{
#endif

  void *screenSaverUtilCreatePool();
  void screenSaverUtilReleasePool(void *);

  void *screenSaverUtilCreateController();
  void screenSaverUtilEnable(void *);
  void screenSaverUtilDisable(void *);
  void screenSaverUtilActivate(void *);
  void screenSaverUtilDeactivate(void *, int isEnabled);
  int screenSaverUtilIsActive(void *);

#if defined(__cplusplus)
}
#endif
