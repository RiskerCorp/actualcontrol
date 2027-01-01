/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "base/Log.h"

#include "platform/OSXTrackpadGesture.h"

namespace {

Log s_log;

} // namespace

using namespace deskflow::osx::gesture;

namespace {

CGEventRef scroll(bool continuous, int64_t phase, int64_t momentum)
{
  CGEventRef event = CGEventCreateScrollWheelEvent(nullptr, kCGScrollEventUnitPixel, 2, -12, 30);
  CGEventSetIntegerValueField(event, kCGScrollWheelEventIsContinuous, continuous ? 1 : 0);
  CGEventSetIntegerValueField(event, kCGScrollWheelEventScrollPhase, phase);
  CGEventSetIntegerValueField(event, kCGScrollWheelEventMomentumPhase, momentum);
  return event;
}

CGEventRef parse(const std::string &bytes)
{
  CFDataRef data = CFDataCreate(
      kCFAllocatorDefault, reinterpret_cast<const UInt8 *>(bytes.data()), static_cast<CFIndex>(bytes.size())
  );
  CGEventRef event = CGEventCreateFromData(kCFAllocatorDefault, data);
  CFRelease(data);
  return event;
}

} // namespace

TEST(trackpadScrollsAreForwarded)
{
  struct Case
  {
    const char *name;
    bool continuous;
    int phase;
    int momentum;
    bool forwarded;
  };
  const Case cases[] = {
      {"trackpad scroll began", true, int(kCGScrollPhaseBegan), 0, true},
      {"trackpad may begin", true, int(kCGScrollPhaseMayBegin), 0, true},
      {"momentum", true, 0, int(kCGMomentumScrollPhaseContinue), true},
      {"smooth mouse wheel, no phases", true, 0, 0, false},
      {"mouse wheel notch", false, 0, 0, false},
  };
  for (const auto &[caseName, continuous, phase, momentum, forwarded] : cases) {
    const test::Case named(caseName);
    CGEventRef event = scroll(continuous, phase, momentum);
    CHECK_EQUAL(takeScroll(event).has_value(), forwarded);
    CFRelease(event);
  }
}

TEST(forwardedScrollKeepsItsPhases)
{
  CGEventRef event = scroll(true, kCGScrollPhaseChanged, 0);
  const auto bytes = takeScroll(event);
  CFRelease(event);
  CHECK(bytes.has_value());

  CGEventRef received = parse(*bytes);
  CHECK(received != nullptr);
  CHECK_EQUAL(CGEventGetType(received), kCGEventScrollWheel);
  CHECK_EQUAL(CGEventGetIntegerValueField(received, kCGScrollWheelEventScrollPhase), int64_t(kCGScrollPhaseChanged));
  CHECK_EQUAL(CGEventGetIntegerValueField(received, kCGScrollWheelEventIsContinuous), int64_t(1));
  CHECK_EQUAL(CGEventGetIntegerValueField(received, kCGScrollWheelEventPointDeltaAxis1), int64_t(-12));
  CHECK_EQUAL(CGEventGetIntegerValueField(received, kCGScrollWheelEventPointDeltaAxis2), int64_t(30));
  CFRelease(received);
}

TEST(scaleScrollScalesEachAxis)
{
  CGEventRef event = scroll(true, kCGScrollPhaseChanged, 0);
  const auto y = CGEventGetIntegerValueField(event, kCGScrollWheelEventPointDeltaAxis1);
  const auto x = CGEventGetIntegerValueField(event, kCGScrollWheelEventPointDeltaAxis2);
  const auto fixedY = CGEventGetDoubleValueField(event, kCGScrollWheelEventFixedPtDeltaAxis1);
  const auto lineY = CGEventGetIntegerValueField(event, kCGScrollWheelEventDeltaAxis1);

  scaleScroll(event, 1, 1);
  CHECK_EQUAL(CGEventGetIntegerValueField(event, kCGScrollWheelEventPointDeltaAxis1), y);

  // doubled horizontal, tripled vertical
  scaleScroll(event, 2, 3);
  CHECK_EQUAL(CGEventGetIntegerValueField(event, kCGScrollWheelEventPointDeltaAxis1), 3 * y);
  CHECK_EQUAL(CGEventGetIntegerValueField(event, kCGScrollWheelEventPointDeltaAxis2), 2 * x);
  CHECK_EQUAL(CGEventGetDoubleValueField(event, kCGScrollWheelEventFixedPtDeltaAxis1), 3 * fixedY);
  CHECK_EQUAL(CGEventGetIntegerValueField(event, kCGScrollWheelEventDeltaAxis1), 3 * lineY);
  // the phase is what makes it a trackpad scroll; it stays
  CHECK_EQUAL(CGEventGetIntegerValueField(event, kCGScrollWheelEventScrollPhase), int64_t(kCGScrollPhaseChanged));
  CFRelease(event);
}

TEST(gesturesAreSelected)
{
  struct Case
  {
    const char *name;
    int eventType;
    int hidType;
    bool forwarded;
  };
  const Case cases[] = {
      {"touch frame", kEventTypeGesture, 0, false},
      {"rotation", kEventTypeGesture, 5, true},
      {"pinch", kEventTypeGesture, 8, true},
      {"smart zoom (two-finger double-tap)", kEventTypeGesture, 22, true},
      {"force touch pressure", kEventTypeGesture, 32, false},
      {"notification center edge swipe", kEventTypeFluidTouchGesture, 27, true},
      {"other fluid event", kEventTypeFluidTouchGesture, 0, false},
  };
  for (const auto &[caseName, eventType, hidType, forwarded] : cases) {
    const test::Case named(caseName);
    // a gesture event as the trackpad driver makes it: a gesture event type
    // with the IOHID event type of the gesture in field 110
    CGEventRef event = CGEventCreate(nullptr);
    CGEventSetType(event, static_cast<CGEventType>(eventType));
    CGEventSetIntegerValueField(event, static_cast<CGEventField>(110), hidType);
    CHECK_EQUAL(int(CGEventGetType(event)), eventType);
    CHECK(isGestureEventType(CGEventGetType(event)));

    Forwarder forwarder;
    const auto taken = forwarder.take(CGEventGetType(event), event);
    CFRelease(event);
    CHECK_EQUAL(taken.size(), forwarded ? size_t(1) : size_t(0));
    if (!forwarded) {
      return;
    }

    // what the secondary reads back is the same gesture
    CGEventRef received = parse(taken.front());
    CHECK(received != nullptr);
    CHECK_EQUAL(int(CGEventGetType(received)), eventType);
    CHECK_EQUAL(CGEventGetIntegerValueField(received, static_cast<CGEventField>(110)), int64_t(hidType));
    CFRelease(received);
  }
}
