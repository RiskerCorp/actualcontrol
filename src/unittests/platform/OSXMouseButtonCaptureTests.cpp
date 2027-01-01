/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-02 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "platform/OSXMouseButtonCapture.h"

using deskflow::osx::MouseButtonCapture;

namespace {
bool pass(MouseButtonCapture &capture, CGEventType type, bool local, bool tagged = false, int button = 0)
{
  const auto event = CGEventCreate(nullptr);
  CGEventSetType(event, type);
  CGEventSetIntegerValueField(event, kCGMouseEventButtonNumber, button);
  CGEventSetIntegerValueField(event, kCGEventSourceUserData, tagged ? deskflow::osx::filedrag::kSyntheticEventTag : 0);
  const bool result = capture.passToSystem(type, event, local);
  CFRelease(event);
  return result;
}
} // namespace

TEST(releaseAfterLeaving)
{
  struct Case
  {
    const char *name;
    bool tagged;
  };
  const Case cases[] = {
      {"finder-drag", false},
      {"client-server-client-drag", true},
  };
  for (const auto &[caseName, tagged] : cases) {
    const test::Case named(caseName);
    MouseButtonCapture capture;
    // The server starts a native drag, then hands it to the client. The
    // physical release must be relayed AND reach the server's window system.
    CHECK(pass(capture, kCGEventLeftMouseDown, true, tagged));
    CHECK(!pass(capture, kCGEventLeftMouseDragged, false));
    CHECK(pass(capture, kCGEventLeftMouseUp, false));
    // The exception belongs to this press only; normal capture resumes.
    CHECK(!pass(capture, kCGEventMouseMoved, false));
    CHECK(!pass(capture, kCGEventLeftMouseUp, false));
    // A second trip must not inherit a held button from the first.
    CHECK(pass(capture, kCGEventLeftMouseDown, true, tagged));
    CHECK(pass(capture, kCGEventLeftMouseUp, false));
  }
}

TEST(remoteClickStaysCaptured)
{
  MouseButtonCapture capture;
  CHECK(!pass(capture, kCGEventLeftMouseDown, false));
  CHECK(!pass(capture, kCGEventLeftMouseUp, false));
  CHECK(pass(capture, kCGEventLeftMouseDown, true));
  CHECK(pass(capture, kCGEventLeftMouseUp, true));
  CHECK(!pass(capture, kCGEventLeftMouseUp, false));
}

TEST(releaseMatchesItsOwnButton)
{
  MouseButtonCapture capture;
  CHECK(pass(capture, kCGEventLeftMouseDown, true, true));
  CHECK(!pass(capture, kCGEventRightMouseUp, false, false, 1));
  CHECK(pass(capture, kCGEventLeftMouseUp, false));
  CHECK(!pass(capture, kCGEventOtherMouseUp, false, false, 32));
}

TEST(cancelKeyDoesNotForgetPress)
{
  MouseButtonCapture capture;
  CHECK(pass(capture, kCGEventLeftMouseDown, true, true));
  CHECK(pass(capture, kCGEventKeyDown, false, true));
  CHECK(pass(capture, kCGEventKeyUp, false, true));
  CHECK(pass(capture, kCGEventLeftMouseUp, false));
  CHECK(!pass(capture, kCGEventLeftMouseUp, false));
}
