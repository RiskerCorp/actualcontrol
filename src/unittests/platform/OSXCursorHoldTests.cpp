/*
 * Actual Control -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "platform/OSXCursorHold.h"

using deskflow::osx::CursorHold;

namespace {
const CGPoint kHome = CGPointMake(720, 450);
}

TEST(ownJumpIsNoMotion)
{
  CursorHold hold;
  // leaving: from the edge of the screen to the middle
  hold.placedAt(CGPointMake(0, 300));
  hold.placedAt(hold.nextPlace(kHome));
  int32_t x = 0;
  int32_t y = 0;
  for (int i = 0; i < 100; ++i) {
    const CGPoint from = hold.nextPlace(kHome);
    hold.placedAt(from);
    const auto motion = hold.movedTo(CGPointMake(from.x - 5, from.y + 2));
    x += motion.m_dx;
    y += motion.m_dy;
  }
  CHECK_EQUAL(x, -500);
  CHECK_EQUAL(y, 200);
}

TEST(moveBeforeTheMarker)
{
  // a fast mouse moves again before the cursor is put back
  CursorHold hold;
  hold.placedAt(kHome);
  CHECK_EQUAL(hold.movedTo(CGPointMake(kHome.x + 4, kHome.y)).m_dx, 4);
  CHECK_EQUAL(hold.movedTo(CGPointMake(kHome.x + 9, kHome.y)).m_dx, 5);
  hold.placedAt(kHome);
  CHECK_EQUAL(hold.movedTo(CGPointMake(kHome.x + 6, kHome.y)).m_dx, 6);
}

TEST(slowMotionAddsUp)
{
  CursorHold hold;
  int32_t x = 0;
  int32_t y = 0;
  for (int i = 0; i < 40; ++i) {
    hold.placedAt(kHome);
    const auto motion = hold.movedTo(CGPointMake(kHome.x + 0.25, kHome.y - 0.25));
    x += motion.m_dx;
    y += motion.m_dy;
  }
  CHECK_EQUAL(x, 10);
  CHECK_EQUAL(y, -10);
}

TEST(neverTheSamePlaceTwice)
{
  // macOS ignores a jump to where it thinks the cursor already is
  CursorHold hold;
  CGPoint last = hold.nextPlace(kHome);
  for (int i = 0; i < 4; ++i) {
    const CGPoint next = hold.nextPlace(kHome);
    CHECK(!CGPointEqualToPoint(last, next));
    CHECK(std::abs(next.x - kHome.x) <= 1);
    last = next;
  }
}
