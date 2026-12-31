/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "ClientTests.h"

#include "ClientFixture.h"

void ClientTests::initTestCase()
{
  // a password only goes to a client connected over TLS
  Settings::setValue(Settings::Security::TlsEnabled, true);

  m_arch.init();
  static TestAppUtil util;
  new deskflow::core::ipc::CoreIpcServer(this); // not listening
}

void ClientTests::mouse_manyMovesAtOnce_endsAtLast()
{
  TestClient client;
  client.connectFully();
  client.enter();
  QCOMPARE(client.platform().m_cursor, std::make_pair(10, 20));

  const std::string move(kMsgDMouseMove, 4);
  client.receiveTogether({
      move + bigEndian16(100) + bigEndian16(200),
      move + bigEndian16(110) + bigEndian16(210),
      move + bigEndian16(120) + bigEndian16(220),
  });

  QCOMPARE(client.platform().m_cursor, std::make_pair(120, 220));
}

void ClientTests::mouse_afterResolutionChange_waitsForServer()
{
  TestClient client;
  client.connectFully();
  client.enter();
  client.takeSent(kMsgDInfo);

  client.dispatch(EventTypes::ComputerShapeChanged);
  QCOMPARE(client.takeSent(kMsgDInfo).size(), size_t{1});

  // sent before the server knew the new resolution
  client.receive(kMsgDMouseMove, bigEndian16(100) + bigEndian16(200));
  QCOMPARE(client.platform().m_cursor, std::make_pair(10, 20));

  client.receive(kMsgCInfoAck);
  client.receive(kMsgDMouseMove, bigEndian16(110) + bigEndian16(210));
  QCOMPARE(client.platform().m_cursor, std::make_pair(110, 210));
}

void ClientTests::clipboard_copiedHere_isSentOnceOnLeaving()
{
  TestClient client;
  client.connectFully();
  client.enter();

  client.copy("copied");
  // the server hears of it at once, but gets the text when it needs it
  QCOMPARE(client.takeSent(kMsgCClipboard).size(), size_t{1});
  client.m_events.dispatchAdded();
  QCOMPARE(client.takeSentClipboard(), "");

  client.leave();
  QCOMPARE(client.takeSentClipboard(), "copied");

  client.enter();
  client.leave();
  QCOMPARE(client.takeSentClipboard(), "");
}

void ClientTests::clipboard_copiedHereWhileAway_isSentAtOnce()
{
  TestClient client;
  client.connectFully();

  // by the client's own keyboard
  client.copy("copied");
  client.m_events.dispatchAdded();

  QCOMPARE(client.takeSentClipboard(), "copied");
}

void ClientTests::clipboard_fromServer_isNotSentBack()
{
  TestClient client;
  client.connectFully();
  client.enter();
  client.copy("older");

  const auto clipboard = std::string(1, '\0') + bigEndian(8);
  client.receive(kMsgCClipboard, clipboard);
  Clipboard copied;
  copied.open(0);
  copied.add(IClipboard::Format::Text, "from the server");
  copied.close();
  const auto data = copied.marshall();
  const auto half = data.size() / 2;
  client.receive(kMsgDClipboard, clipboard + '\1' + text(std::to_string(data.size())));
  client.receive(kMsgDClipboard, clipboard + '\2' + text(data.substr(0, half)));
  client.receive(kMsgDClipboard, clipboard + '\2' + text(data.substr(half)));
  client.receive(kMsgDClipboard, clipboard + '\3' + text(""));
  QCOMPARE(client.platform().m_clipboardText, "from the server");

  client.leave();
  QCOMPARE(client.takeSentClipboard(), "");
}

void ClientTests::clipboard_overLimitOfServer_isNotSent()
{
  TestClient client;
  client.connectFully();
  // a list of four numbers: two options and their values
  client.receive(
      kMsgDSetOptions, bigEndian(4) + bigEndian(kOptionClipboardSharing) + bigEndian(1) +
                           bigEndian(kOptionClipboardSharingSize) + bigEndian(2)
  );

  client.copy(std::string(3000, 'x'));
  client.m_events.dispatchAdded();
  QCOMPARE(client.takeSentClipboard(), "");

  client.copy(std::string(1000, 'x'));
  client.m_events.dispatchAdded();
  QCOMPARE(client.takeSentClipboard().size(), size_t{1000});
}

QTEST_MAIN(ClientTests)
