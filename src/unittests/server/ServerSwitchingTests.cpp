/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2014 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "arch/Arch.h"
#include "base/Log.h"

#include "ServerFixture.h"

// When the cursor goes to another computer, and where it arrives

namespace {

Arch s_arch;
Log s_log;

} // namespace

namespace {

struct Point
{
  int x;
  int y;
};

} // namespace

SETUP()
{

  s_arch.init();
  static TestAppUtil util;
}

TEST(cursor_crossesEdge_arrivesOpposite)
{
  // The client is 1600x1000 and the server 1000x800: halfway stays halfway.
  // Back on the server the cursor stays off the edge, or it would switch again.
  struct Case
  {
    const char *name;
    Direction side;
    Point edge;
    Point outwards;
    const char *onClient;
    const char *backOnServer;
  };
  const Case cases[] = {
      {"left", Direction::Left, {0, 400}, {-1, 0}, "enter 1599,500", "1,400"},
      {"right", Direction::Right, {999, 400}, {1, 0}, "enter 0,500", "998,400"},
      {"top", Direction::Top, {250, 0}, {0, -1}, "enter 400,999", "250,1"},
      {"bottom", Direction::Bottom, {250, 799}, {0, 1}, "enter 400,0", "250,798"},
  };
  for (const auto &[caseName, side, edge, outwards, onClient, backOnServer] : cases) {
    const test::Case named(caseName);
    TestServer server([side](Config &config) { placeClient(config, side, "client"); });
    auto &client = server.connect();

    server.moveTo(edge.x - outwards.x, edge.y - outwards.y);
    CHECK_EQUAL(client.takeLog(), "");
    server.moveTo(edge.x, edge.y);
    CHECK_EQUAL(client.takeLog(), onClient);

    server.moveBy(-outwards.x, -outwards.y);
    CHECK_EQUAL(client.takeLog(), "leave");
    CHECK_EQUAL(server.cursor(), backOnServer);
  }
}

TEST(cursor_sharedEdge_entersClientAtThatHeight)
{
  TestServer server([](Config &config) {
    config.addComputer("upper");
    config.addComputer("lower");
    config.connect("server", Direction::Right, 0.0f, 0.5f, "upper", 0.0f, 1.0f);
    config.connect("server", Direction::Right, 0.5f, 1.0f, "lower", 0.0f, 1.0f);
    config.connect("lower", Direction::Left, 0.0f, 1.0f, "server", 0.5f, 1.0f);
  });
  auto &upper = server.connect("upper");
  auto &lower = server.connect("lower");

  server.moveTo(999, 600);
  CHECK_EQUAL(upper.takeLog(), "");
  CHECK_EQUAL(lower.takeLog(), "enter 0,501");

  server.moveBy(-1, 0);
  CHECK_EQUAL(server.cursor(), "998,600");
  server.moveTo(999, 200);
  CHECK_EQUAL(upper.takeLog(), "enter 0,501");
}

TEST(cursor_clientInBetweenIsOff_skipsIt)
{
  TestServer server([](Config &config) {
    config.addComputer("off");
    config.addComputer("client");
    config.connect("server", Direction::Right, 0.0f, 1.0f, "off", 0.0f, 1.0f);
    config.connect("off", Direction::Right, 0.0f, 1.0f, "client", 0.0f, 1.0f);
  });
  auto &client = server.connect();

  server.moveTo(999, 400);

  CHECK_EQUAL(client.takeLog(), "enter 0,500");
}

TEST(cursor_onClient_stopsAtOuterEdges)
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(999, 400);
  CHECK_EQUAL(client.takeLog(), "enter 0,500");

  server.moveBy(5000, 5000);
  CHECK_EQUAL(client.takeLog(), "move 1599,999");

  // else it takes a long way back before the cursor moves again
  server.moveBy(-10, -10);
  CHECK_EQUAL(client.takeLog(), "move 1589,989");
}

TEST(cursor_lockedToServer_staysUntilUnlocked)
{
  TestServer server;
  auto &client = server.connect();

  server.lockCursor(true);
  CHECK_EQUAL(server.platform().m_activeSides, 0u);
  server.moveTo(999, 400);
  CHECK_EQUAL(client.takeLog(), "");

  server.lockCursor(false);
  CHECK_EQUAL(server.platform().m_activeSides, static_cast<uint32_t>(DirectionMask::RightMask));
  server.moveTo(999, 400);
  CHECK_EQUAL(client.takeLog(), "enter 0,500");
}

TEST(cursor_mouseButtonHeld_staysOnServer)
{
  TestServer server;
  auto &client = server.connect();

  // dragging a window or selecting text
  server.platform().m_buttonDown = true;
  server.moveTo(999, 400);
  CHECK_EQUAL(client.takeLog(), "");

  server.platform().m_buttonDown = false;
  server.moveTo(999, 400);
  CHECK_EQUAL(client.takeLog(), "enter 0,500");
}

TEST(cursor_inDeadCorner_staysOnServer)
{
  // the configuration takes these from the settings of the computer
  Settings::setValue(Settings::Computer::key("server", Settings::Computer::SwitchCornerTopRight), true);
  Settings::setValue(Settings::Computer::key("server", Settings::Computer::SwitchCornerSize), 50);
  const auto cleanup = deskflow::finally([] {
    Settings::setValue(Settings::Computer::key("server", Settings::Computer::SwitchCornerTopRight), false);
    Settings::setValue(Settings::Computer::key("server", Settings::Computer::SwitchCornerSize), 0);
  });
  TestServer server;
  auto &client = server.connect();

  server.moveTo(999, 49);
  CHECK_EQUAL(client.takeLog(), "");

  // the other corner is not a dead one
  server.moveTo(999, 799);
  CHECK_EQUAL(client.takeLog(), "enter 0,999");
}

TEST(cursor_inDeadCornerOfOneDisplay_staysOnServer)
{
  Settings::setValue(Settings::Computer::key("server", Settings::Computer::SwitchCornerBottomRight), true);
  Settings::setValue(Settings::Computer::key("server", Settings::Computer::SwitchCornerSize), 50);
  const auto cleanup = deskflow::finally([] {
    Settings::setValue(Settings::Computer::key("server", Settings::Computer::SwitchCornerBottomRight), false);
    Settings::setValue(Settings::Computer::key("server", Settings::Computer::SwitchCornerSize), 0);
  });
  TestServer server;
  auto &client = server.connect();

  // the display on the right ends higher than the one on the left
  server.platform().m_displays = {{0, 0, 500, 800}, {500, 0, 500, 600}};
  server.moveTo(999, 599);
  CHECK_EQUAL(client.takeLog(), "");
  server.moveTo(999, 550);
  CHECK_EQUAL(client.takeLog(), "");
  server.moveTo(999, 549);
  CHECK_EQUAL(client.takeLog(), "enter 0,686");
  server.moveBy(-1, 0);
  CHECK_EQUAL(client.takeLog(), "leave");

  // where the edge goes on along the next display is no corner
  server.platform().m_displays = {{0, 0, 1000, 400}, {0, 400, 1000, 400}};
  server.moveTo(999, 399);
  CHECK_EQUAL(client.takeLog(), "enter 0,499");
}

TEST(cursor_lockedOnClientWithRelativeMoves_sendsRawMotion)
{
  TestServer server([](Config &config) {
    placeClientOnRight(config);
    config.addOption("", kOptionRelativeMouseMoves, 1);
  });
  auto &client = server.connect();
  server.moveTo(999, 400);
  server.lockCursor(true);
  client.takeLog();

  // a game holds the cursor there: past the edge is motion too
  server.moveBy(-5000, 7);
  CHECK_EQUAL(client.takeLog(), "move by -5000,7");

  // the server lost track of the cursor meanwhile, so it puts it somewhere
  server.lockCursor(false);
  CHECK_EQUAL(client.takeLog(), "move 800,500");
}

TEST(doubleTap_secondTapInTime_entersClient)
{
  TestServer server([](Config &config) {
    placeClientOnRight(config);
    config.addOption("", kOptionComputerSwitchTwoTap, 60000);
  });
  auto &client = server.connect();

  server.moveTo(999, 400);
  server.moveTo(999, 401); // still the first tap
  CHECK_EQUAL(client.takeLog(), "");

  server.moveTo(900, 400);
  server.moveTo(800, 400);
  server.moveTo(999, 400);
  CHECK_EQUAL(client.takeLog(), "enter 0,500");
}

TEST(doubleTap_secondTapTooLate_staysOnServer)
{
  TestServer server([](Config &config) {
    placeClientOnRight(config);
    config.addOption("", kOptionComputerSwitchTwoTap, 1);
  });
  auto &client = server.connect();

  server.moveTo(999, 400);
  test::wait(std::chrono::milliseconds(5));
  server.moveTo(900, 400);
  server.moveTo(800, 400);
  server.moveTo(999, 400);

  CHECK_EQUAL(client.takeLog(), "");
}

TEST(switchDelay_clientStays_entersClient)
{
  TestServer server(withSwitchDelay);
  auto &client = server.connect();
  server.moveTo(999, 400);
  CHECK(server.isWaitingToSwitch());
  CHECK_EQUAL(client.takeLog(), "");

  server.endSwitchDelay();

  CHECK_EQUAL(client.takeLog(), "enter 0,500");
}

TEST(switchDelay_clientDisconnects_staysOnServer)
{
  TestServer server(withSwitchDelay);
  auto &client = server.connect();
  server.moveTo(999, 400);
  CHECK(server.isWaitingToSwitch());

  server.disconnect(client);

  // else the switch goes on with the deleted client
  CHECK(!server.isWaitingToSwitch());
  CHECK_EQUAL(client.takeLog(), "");
}

TEST(switchDelay_cursorLeavesServerEdge_staysOnServer)
{
  TestServer server(withSwitchDelay);
  server.connect();
  server.moveTo(999, 400);
  CHECK(server.isWaitingToSwitch());

  server.moveTo(990, 400);

  CHECK(!server.isWaitingToSwitch());
}

TEST(switchDelay_onClient_waitsWhileAtEdge)
{
  struct Case
  {
    const char *name;
    Direction side;
    Point edge;
    Point outwards;
  };
  const Case cases[] = {
      {"left", Direction::Left, {0, 400}, {-1, 0}},
      {"right", Direction::Right, {999, 400}, {1, 0}},
      {"top", Direction::Top, {250, 0}, {0, -1}},
      {"bottom", Direction::Bottom, {250, 799}, {0, 1}},
  };
  for (const auto &[caseName, side, edge, outwards] : cases) {
    const test::Case named(caseName);
    TestServer server([side](Config &config) {
      placeClient(config, side, "client");
      config.addOption("", kOptionComputerSwitchDelay, 250);
    });
    auto &client = server.connect();
    server.moveTo(edge.x, edge.y);
    server.endSwitchDelay();
    CHECK(client.takeLog().starts_with("enter"));

    // to the edge the server is behind, and a little along it
    server.moveBy(-outwards.x, -outwards.y);
    CHECK(server.isWaitingToSwitch());
    server.moveBy(outwards.y, outwards.x);
    CHECK(server.isWaitingToSwitch());

    // away from the edge again
    server.moveBy(10 * outwards.x, 10 * outwards.y);
    CHECK(!server.isWaitingToSwitch());

    server.moveBy(-11 * outwards.x, -11 * outwards.y);
    server.endSwitchDelay();
    CHECK(client.takeLog().ends_with("leave"));
  }
}

TEST(switchDelay_cursorLockedMeanwhile_staysOnServer)
{
  TestServer server(withSwitchDelay);
  auto &client = server.connect();
  server.moveTo(999, 400);

  server.lockCursor(true);
  server.endSwitchDelay();

  CHECK_EQUAL(client.takeLog(), "");
}

TEST(hotkey_switchesBack_toLastPosition)
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(300, 200);

  server.switchTo("client");
  CHECK_EQUAL(client.takeLog(), "enter 800,500");
  server.moveBy(5, 6);

  server.switchTo("server");
  CHECK_EQUAL(server.cursor(), "300,200");
  client.takeLog();

  server.switchTo("client");
  CHECK_EQUAL(client.takeLog(), "enter 805,506");
}
