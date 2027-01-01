/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "arch/Arch.h"

TEST(time_preservesFractionalSeconds)
{
  const double t1 = Arch::time();
  test::wait(std::chrono::milliseconds(20));
  const double t2 = Arch::time();
  const double elapsed = t2 - t1;

  // The old implementation could only advance in whole seconds.
  CHECK(elapsed > 0.0);
  CHECK(elapsed < 1.0);
}
