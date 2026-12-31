/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2014 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "ServerSwitchingTests.h"

#include "ServerFixture.h"

void ServerSwitchingTests::initTestCase()
{

  m_arch.init();
  static TestAppUtil util;
  new deskflow::core::ipc::CoreIpcServer(this); // not listening
}

void ServerSwitchingTests::cursor_crossesEdge_arrivesOpposite_data()
{
  QTest::addColumn<Direction>("side");
  QTest::addColumn<QPoint>("edge");
  QTest::addColumn<QPoint>("outwards");
  QTest::addColumn<QString>("onClient");
  QTest::addColumn<QString>("backOnServer");

  // The client is 1600x1000 and the server 1000x800: halfway stays halfway.
  // Back on the server the cursor stays off the edge, or it would switch again.
  QTest::newRow("left") << Direction::Left << QPoint(0, 400) << QPoint(-1, 0) << "enter 1599,500" << "1,400";
  QTest::newRow("right") << Direction::Right << QPoint(999, 400) << QPoint(1, 0) << "enter 0,500" << "998,400";
  QTest::newRow("top") << Direction::Top << QPoint(250, 0) << QPoint(0, -1) << "enter 400,999" << "250,1";
  QTest::newRow("bottom") << Direction::Bottom << QPoint(250, 799) << QPoint(0, 1) << "enter 400,0" << "250,798";
}

void ServerSwitchingTests::cursor_crossesEdge_arrivesOpposite()
{
  QFETCH(Direction, side);
  QFETCH(QPoint, edge);
  QFETCH(QPoint, outwards);
  QFETCH(QString, onClient);
  QFETCH(QString, backOnServer);

  TestServer server([side](Config &config) { placeClient(config, side, "client"); });
  auto &client = server.connect();

  server.moveTo(edge.x() - outwards.x(), edge.y() - outwards.y());
  QCOMPARE(client.takeLog(), "");
  server.moveTo(edge.x(), edge.y());
  QCOMPARE(client.takeLog(), onClient);

  server.moveBy(-outwards.x(), -outwards.y());
  QCOMPARE(client.takeLog(), "leave");
  QCOMPARE(server.cursor(), backOnServer);
}

void ServerSwitchingTests::cursor_sharedEdge_entersClientAtThatHeight()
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
  QCOMPARE(upper.takeLog(), "");
  QCOMPARE(lower.takeLog(), "enter 0,501");

  server.moveBy(-1, 0);
  QCOMPARE(server.cursor(), "998,600");
  server.moveTo(999, 200);
  QCOMPARE(upper.takeLog(), "enter 0,501");
}

void ServerSwitchingTests::cursor_clientInBetweenIsOff_skipsIt()
{
  TestServer server([](Config &config) {
    config.addComputer("off");
    config.addComputer("client");
    config.connect("server", Direction::Right, 0.0f, 1.0f, "off", 0.0f, 1.0f);
    config.connect("off", Direction::Right, 0.0f, 1.0f, "client", 0.0f, 1.0f);
  });
  auto &client = server.connect();

  server.moveTo(999, 400);

  QCOMPARE(client.takeLog(), "enter 0,500");
}

void ServerSwitchingTests::cursor_onClient_stopsAtOuterEdges()
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(999, 400);
  QCOMPARE(client.takeLog(), "enter 0,500");

  server.moveBy(5000, 5000);
  QCOMPARE(client.takeLog(), "move 1599,999");

  // else it takes a long way back before the cursor moves again
  server.moveBy(-10, -10);
  QCOMPARE(client.takeLog(), "move 1589,989");
}

void ServerSwitchingTests::cursor_lockedToServer_staysUntilUnlocked()
{
  TestServer server;
  auto &client = server.connect();

  server.lockCursor(true);
  QCOMPARE(server.platform().m_activeSides, 0u);
  server.moveTo(999, 400);
  QCOMPARE(client.takeLog(), "");

  server.lockCursor(false);
  QCOMPARE(server.platform().m_activeSides, static_cast<uint32_t>(DirectionMask::RightMask));
  server.moveTo(999, 400);
  QCOMPARE(client.takeLog(), "enter 0,500");
}

void ServerSwitchingTests::cursor_mouseButtonHeld_staysOnServer()
{
  TestServer server;
  auto &client = server.connect();

  // dragging a window or selecting text
  server.platform().m_buttonDown = true;
  server.moveTo(999, 400);
  QCOMPARE(client.takeLog(), "");

  server.platform().m_buttonDown = false;
  server.moveTo(999, 400);
  QCOMPARE(client.takeLog(), "enter 0,500");
}

void ServerSwitchingTests::cursor_inDeadCorner_staysOnServer()
{
  // the configuration takes these from the settings of the computer
  Settings::setValue(Settings::Computer::SwitchCornerTopRight.arg("server"), true);
  Settings::setValue(Settings::Computer::SwitchCornerSize.arg("server"), 50);
  const auto cleanup = qScopeGuard([] {
    Settings::setValue(Settings::Computer::SwitchCornerTopRight.arg("server"), false);
    Settings::setValue(Settings::Computer::SwitchCornerSize.arg("server"), 0);
  });
  TestServer server;
  auto &client = server.connect();

  server.moveTo(999, 49);
  QCOMPARE(client.takeLog(), "");

  // the other corner is not a dead one
  server.moveTo(999, 799);
  QCOMPARE(client.takeLog(), "enter 0,999");
}

void ServerSwitchingTests::cursor_inDeadCornerOfOneDisplay_staysOnServer()
{
  Settings::setValue(Settings::Computer::SwitchCornerBottomRight.arg("server"), true);
  Settings::setValue(Settings::Computer::SwitchCornerSize.arg("server"), 50);
  const auto cleanup = qScopeGuard([] {
    Settings::setValue(Settings::Computer::SwitchCornerBottomRight.arg("server"), false);
    Settings::setValue(Settings::Computer::SwitchCornerSize.arg("server"), 0);
  });
  TestServer server;
  auto &client = server.connect();

  // the display on the right ends higher than the one on the left
  server.platform().m_displays = {QRect(0, 0, 500, 800), QRect(500, 0, 500, 600)};
  server.moveTo(999, 599);
  QCOMPARE(client.takeLog(), "");
  server.moveTo(999, 550);
  QCOMPARE(client.takeLog(), "");
  server.moveTo(999, 549);
  QCOMPARE(client.takeLog(), "enter 0,686");
  server.moveBy(-1, 0);
  QCOMPARE(client.takeLog(), "leave");

  // where the edge goes on along the next display is no corner
  server.platform().m_displays = {QRect(0, 0, 1000, 400), QRect(0, 400, 1000, 400)};
  server.moveTo(999, 399);
  QCOMPARE(client.takeLog(), "enter 0,499");
}

void ServerSwitchingTests::cursor_lockedOnClientWithRelativeMoves_sendsRawMotion()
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
  QCOMPARE(client.takeLog(), "move by -5000,7");

  // the server lost track of the cursor meanwhile, so it puts it somewhere
  server.lockCursor(false);
  QCOMPARE(client.takeLog(), "move 800,500");
}

void ServerSwitchingTests::doubleTap_secondTapInTime_entersClient()
{
  TestServer server([](Config &config) {
    placeClientOnRight(config);
    config.addOption("", kOptionComputerSwitchTwoTap, 60000);
  });
  auto &client = server.connect();

  server.moveTo(999, 400);
  server.moveTo(999, 401); // still the first tap
  QCOMPARE(client.takeLog(), "");

  server.moveTo(900, 400);
  server.moveTo(800, 400);
  server.moveTo(999, 400);
  QCOMPARE(client.takeLog(), "enter 0,500");
}

void ServerSwitchingTests::doubleTap_secondTapTooLate_staysOnServer()
{
  TestServer server([](Config &config) {
    placeClientOnRight(config);
    config.addOption("", kOptionComputerSwitchTwoTap, 1);
  });
  auto &client = server.connect();

  server.moveTo(999, 400);
  QTest::qSleep(5);
  server.moveTo(900, 400);
  server.moveTo(800, 400);
  server.moveTo(999, 400);

  QCOMPARE(client.takeLog(), "");
}

void ServerSwitchingTests::switchDelay_clientStays_entersClient()
{
  TestServer server(withSwitchDelay);
  auto &client = server.connect();
  server.moveTo(999, 400);
  QVERIFY(server.isWaitingToSwitch());
  QCOMPARE(client.takeLog(), "");

  server.endSwitchDelay();

  QCOMPARE(client.takeLog(), "enter 0,500");
}

void ServerSwitchingTests::switchDelay_clientDisconnects_staysOnServer()
{
  TestServer server(withSwitchDelay);
  auto &client = server.connect();
  server.moveTo(999, 400);
  QVERIFY(server.isWaitingToSwitch());

  server.disconnect(client);

  // else the switch goes on with the deleted client
  QVERIFY(!server.isWaitingToSwitch());
  QCOMPARE(client.takeLog(), "");
}

void ServerSwitchingTests::switchDelay_cursorLeavesServerEdge_staysOnServer()
{
  TestServer server(withSwitchDelay);
  server.connect();
  server.moveTo(999, 400);
  QVERIFY(server.isWaitingToSwitch());

  server.moveTo(990, 400);

  QVERIFY(!server.isWaitingToSwitch());
}

void ServerSwitchingTests::switchDelay_onClient_waitsWhileAtEdge_data()
{
  QTest::addColumn<Direction>("side");
  QTest::addColumn<QPoint>("edge");
  QTest::addColumn<QPoint>("outwards");

  QTest::newRow("left") << Direction::Left << QPoint(0, 400) << QPoint(-1, 0);
  QTest::newRow("right") << Direction::Right << QPoint(999, 400) << QPoint(1, 0);
  QTest::newRow("top") << Direction::Top << QPoint(250, 0) << QPoint(0, -1);
  QTest::newRow("bottom") << Direction::Bottom << QPoint(250, 799) << QPoint(0, 1);
}

void ServerSwitchingTests::switchDelay_onClient_waitsWhileAtEdge()
{
  QFETCH(Direction, side);
  QFETCH(QPoint, edge);
  QFETCH(QPoint, outwards);

  TestServer server([side](Config &config) {
    placeClient(config, side, "client");
    config.addOption("", kOptionComputerSwitchDelay, 250);
  });
  auto &client = server.connect();
  server.moveTo(edge.x(), edge.y());
  server.endSwitchDelay();
  QVERIFY(client.takeLog().startsWith("enter"));

  // to the edge the server is behind, and a little along it
  server.moveBy(-outwards.x(), -outwards.y());
  QVERIFY(server.isWaitingToSwitch());
  server.moveBy(outwards.y(), outwards.x());
  QVERIFY(server.isWaitingToSwitch());

  // away from the edge again
  server.moveBy(10 * outwards.x(), 10 * outwards.y());
  QVERIFY(!server.isWaitingToSwitch());

  server.moveBy(-11 * outwards.x(), -11 * outwards.y());
  server.endSwitchDelay();
  QVERIFY(client.takeLog().endsWith("leave"));
}

void ServerSwitchingTests::switchDelay_cursorLockedMeanwhile_staysOnServer()
{
  TestServer server(withSwitchDelay);
  auto &client = server.connect();
  server.moveTo(999, 400);

  server.lockCursor(true);
  server.endSwitchDelay();

  QCOMPARE(client.takeLog(), "");
}

void ServerSwitchingTests::hotkey_switchesBack_toLastPosition()
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(300, 200);

  server.switchTo("client");
  QCOMPARE(client.takeLog(), "enter 800,500");
  server.moveBy(5, 6);

  server.switchTo("server");
  QCOMPARE(server.cursor(), "300,200");
  client.takeLog();

  server.switchTo("client");
  QCOMPARE(client.takeLog(), "enter 805,506");
}

QTEST_MAIN(ServerSwitchingTests)
