/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "RemoteControlTests.h"

#include "gui/ActualControlRemoteControl.h"
#include "net/CodeProof.h"
#include "net/SecureUtils.h"

#include <QFile>
#include <QPointer>
#include <QSignalSpy>
#include <QSslCertificate>
#include <QSslKey>
#include <QSslServer>
#include <QSslSocket>
#include <QTcpServer>

using namespace actualcontrol::remote;

namespace {

Fingerprint fingerprintOf(const QString &path)
{
  return {QCryptographicHash::Sha256, QSslCertificate::fromPath(path).first().digest(QCryptographicHash::Sha256)};
}

//! A code that is not @p code
QString otherThan(const QString &code)
{
  return code == QStringLiteral("0000") ? QStringLiteral("0001") : QStringLiteral("0000");
}

//! The computer asked: it takes the request and does with it what the test says
struct Asked
{
  explicit Asked(const QString &certificate, std::function<void(Request *)> handle)
  {
    QObject::connect(&listener, &Listener::connectRequested, &listener, [this, handle](Request *request) {
      last = request;
      QObject::connect(request, &Request::codeAccepted, &listener, [this] { ++accepted; });
      handle(request);
    });
    QTcpServer free;
    if (free.listen(QHostAddress::LocalHost)) {
      const auto port = free.serverPort();
      free.close();
      listener.start(port, certificate);
    }
  }

  Listener listener;
  QPointer<Request> last;
  QString code;
  int accepted = 0;
};

//! The computer asking
struct Asking
{
  Asking(const Asked &other, const QString &certificate)
  {
    sender.sendConnect(
        QStringLiteral("127.0.0.1"), other.listener.port(), QStringLiteral("MacBook"), QStringLiteral("MacBook.local"),
        certificate
    );
  }

  Sender sender;
  QSignalSpy asked{&sender, &Sender::asked};
  QSignalSpy finished{&sender, &Sender::finished};
  QSignalSpy recognised{&sender, &Sender::recognised};
};

//! A computer that answers what the test says, whatever it is asked
struct Impostor
{
  Impostor(const QString &certificate, const QByteArray &answer)
  {
    QFile file(certificate);
    if (!file.open(QIODevice::ReadOnly))
      return;
    const auto pem = file.readAll();
    auto config = QSslConfiguration::defaultConfiguration();
    config.setLocalCertificate(QSslCertificate(pem));
    config.setPrivateKey(QSslKey(pem, QSsl::Rsa));
    config.setPeerVerifyMode(QSslSocket::VerifyNone);
    server.setSslConfiguration(config);
    QObject::connect(&server, &QSslServer::pendingConnectionAvailable, &server, [this, answer] {
      server.nextPendingConnection()->write(answer);
    });
    server.listen(QHostAddress::LocalHost);
  }

  QSslServer server;
};

} // namespace

Q_DECLARE_METATYPE(Ask)

void RemoteControlTests::initTestCase()
{
  m_here = m_folder.filePath(QStringLiteral("here.pem"));
  m_there = m_folder.filePath(QStringLiteral("there.pem"));
  deskflow::generatePemSelfSignedCert(m_here);
  deskflow::generatePemSelfSignedCert(m_there);
}

void RemoteControlTests::whatToAsk_data()
{
  QTest::addColumn<bool>("trusted");
  QTest::addColumn<bool>("shares");
  QTest::addColumn<bool>("usesOther");
  QTest::addColumn<Ask>("confirmed");
  QTest::addColumn<Ask>("ask");

  QTest::newRow("a stranger types the code") << false << false << false << Ask::Nothing << Ask::Code;
  QTest::newRow("a stranger can't confirm instead") << false << true << false << Ask::StopSharing << Ask::Code;
  QTest::newRow("a free computer just connects") << true << false << false << Ask::Nothing << Ask::Nothing;
  QTest::newRow("a server is asked for") << true << true << false << Ask::Nothing << Ask::StopSharing;
  QTest::newRow("a server, confirmed") << true << true << false << Ask::StopSharing << Ask::Nothing;
  QTest::newRow("a client in use is asked for") << true << false << true << Ask::Nothing << Ask::LeaveServer;
  QTest::newRow("a client in use, confirmed") << true << false << true << Ask::LeaveServer << Ask::Nothing;
  QTest::newRow("it became a server meanwhile") << true << true << false << Ask::LeaveServer << Ask::StopSharing;
}

void RemoteControlTests::whatToAsk()
{
  QFETCH(bool, trusted);
  QFETCH(bool, shares);
  QFETCH(bool, usesOther);
  QFETCH(Ask, confirmed);
  QTEST(nextAsk({trusted, shares, usesOther, confirmed}), "ask");
}

void RemoteControlTests::rightCode()
{
  QString code;
  Asked there(m_there, [&](Request *request) {
    code = request->askCode();
    connect(request, &Request::codeAccepted, request, [request] { request->reply(true); });
  });
  Asking here(there, m_here);

  QTRY_COMPARE(here.asked.size(), 1);
  QCOMPARE(here.asked.first().at(0).value<Ask>(), Ask::Code);
  QCOMPARE(there.last->server(), QStringLiteral("MacBook.local"));
  QCOMPARE(there.last->fingerprint(), fingerprintOf(m_here));
  QVERIFY(QRegularExpression(QStringLiteral("^[0-9]{4}$")).match(code).hasMatch());

  here.sender.sendCode(code);
  QTRY_COMPARE(here.finished.size(), 1);
  QVERIFY(here.finished.first().at(0).toBool());
  QCOMPARE(there.accepted, 1);
  QCOMPARE(here.recognised.size(), 1);
  QCOMPARE(here.recognised.first().at(0).value<Fingerprint>(), fingerprintOf(m_there));
}

void RemoteControlTests::codeAfterAWrongOne()
{
  QString code;
  Asked there(m_there, [&](Request *request) {
    code = request->askCode();
    connect(request, &Request::codeAccepted, request, [request] { request->reply(true); });
  });
  Asking here(there, m_here);

  QTRY_COMPARE(here.asked.size(), 1);
  QCOMPARE(here.asked.at(0).at(2).toInt(), 0);
  here.sender.sendCode(otherThan(code));
  QTRY_COMPARE(here.asked.size(), 2);
  QCOMPARE(here.asked.at(1).at(2).toInt(), 1);
  QCOMPARE(there.accepted, 0);

  here.sender.sendCode(code);
  QTRY_COMPARE(here.finished.size(), 1);
  QVERIFY(here.finished.first().at(0).toBool());
}

void RemoteControlTests::wrongCodes()
{
  QStringList codes;
  Asked there(m_there, [&](Request *request) { codes.append(request->askCode()); });
  Asking here(there, m_here);

  for (int i = 1; i <= Listener::kTries; ++i) {
    QTRY_COMPARE(here.asked.size(), i);
    here.sender.sendCode(otherThan(codes.first()));
  }
  QTRY_COMPARE(here.finished.size(), 1);
  QVERIFY(!here.finished.first().at(0).toBool());

  // asking again right away gives no new code to guess
  Asking again(there, m_here);
  QTRY_COMPARE(again.finished.size(), 1);
  QVERIFY(!again.finished.first().at(0).toBool());
  QCOMPARE(again.asked.size(), 0);
  QCOMPARE(codes.size(), 2);
  QVERIFY(codes.last().isEmpty());
  QCOMPARE(there.accepted, 0);
}

void RemoteControlTests::wrongCodesOverSeveralRequests()
{
  QString code;
  Asked there(m_there, [&](Request *request) { code = request->askCode(); });

  // each request gives up before its own last try
  for (int i = 1; i < Listener::kTries; ++i) {
    Asking here(there, m_here);
    QTRY_COMPARE(here.asked.size(), 1);
    here.sender.sendCode(otherThan(code));
    QTRY_COMPARE(here.asked.size(), 2);
    here.sender.cancel();
    QTRY_VERIFY(!there.last);
  }

  Asking last(there, m_here);
  QTRY_COMPARE(last.asked.size(), 1);
  last.sender.sendCode(otherThan(code));
  QTRY_COMPARE(last.finished.size(), 1);

  Asking again(there, m_here);
  QTRY_COMPARE(again.finished.size(), 1);
  QCOMPARE(again.asked.size(), 0);
  QVERIFY(code.isEmpty());
}

void RemoteControlTests::codePassedOnByAnotherComputer()
{
  // the user of "here" types the right code, but on a connection to a computer
  // in between, which passes everything on to the one that shows the code
  const auto digestOf = [](const QString &path) { return fingerprintOf(path).data; };
  const auto between = m_folder.filePath(QStringLiteral("between.pem"));
  deskflow::generatePemSelfSignedCert(between);
  const auto code = QStringLiteral("1234");

  using Side = CodeProof::Side;
  CodeProof here(Side::Asking, code, digestOf(m_here), digestOf(between));
  CodeProof there(Side::Asked, code, digestOf(between), digestOf(m_there));
  QVERIFY(here.setOtherShare(there.share()));
  QVERIFY(there.setOtherShare(here.share()));
  QVERIFY(!there.accepts(here.proof()));
  QVERIFY(!here.accepts(there.proof()));
}

void RemoteControlTests::okWithoutTheCode()
{
  // at once: it may connect, but it is not known
  Impostor atOnce(m_there, "{\"ok\":true}\n");
  Sender sender;
  QSignalSpy finished(&sender, &Sender::finished);
  QSignalSpy recognised(&sender, &Sender::recognised);
  const auto ask = [&](const Impostor &other) {
    sender.sendConnect(
        QStringLiteral("127.0.0.1"), other.server.serverPort(), QStringLiteral("MacBook"),
        QStringLiteral("MacBook.local"), m_here
    );
  };
  ask(atOnce);
  QTRY_COMPARE(finished.size(), 1);
  QCOMPARE(recognised.size(), 0);

  // after asking for a code, whatever was typed
  const CodeProof guess(CodeProof::Side::Asked, QStringLiteral("0000"), {}, {});
  Impostor afterACode(
      m_there, "{\"ask\":\"code\",\"share\":\"" + guess.share().toBase64() + "\"}\n"
  );
  QSignalSpy asked(&sender, &Sender::asked);
  ask(afterACode);
  QTRY_COMPARE(asked.size(), 1);
  sender.sendCode(QStringLiteral("1234"));
  afterACode.server.findChild<QSslSocket *>()->write("{\"ok\":true}\n");
  QTRY_COMPARE(finished.size(), 2);
  QVERIFY(!finished.last().at(0).toBool());
  QCOMPARE(recognised.size(), 0);
}

void RemoteControlTests::confirmingIsNotACode()
{
  int confirmed = 0;
  Asked there(m_there, [&](Request *request) {
    connect(request, &Request::confirmed, request, [&] { ++confirmed; });
    request->askCode();
  });
  Asking here(there, m_here);

  QTRY_COMPARE(here.asked.size(), 1);
  here.sender.confirm();
  QTRY_COMPARE(here.asked.size(), 2); // taken as a wrong code
  QCOMPARE(here.asked.at(1).at(2).toInt(), 1);
  QCOMPARE(there.accepted, 0);
  QCOMPARE(confirmed, 0);
}

void RemoteControlTests::confirming()
{
  Asked there(m_there, [](Request *request) {
    connect(request, &Request::confirmed, request, [request] {
      request->reply(request->confirmedAsk() == Ask::LeaveServer);
    });
    request->askToConfirm(Ask::LeaveServer, QStringLiteral("Werk"));
  });
  Asking here(there, m_here);

  QTRY_COMPARE(here.asked.size(), 1);
  QCOMPARE(here.asked.first().at(0).value<Ask>(), Ask::LeaveServer);
  QCOMPARE(here.asked.first().at(1).toString(), QStringLiteral("Werk"));
  QCOMPARE(here.finished.size(), 0);
  here.sender.confirm();
  QTRY_COMPARE(here.finished.size(), 1);
  QVERIFY(here.finished.first().at(0).toBool());
}

void RemoteControlTests::cancelling()
{
  Asked there(m_there, [](Request *request) { request->askCode(); });
  Asking here(there, m_here);

  QTRY_COMPARE(here.asked.size(), 1);
  QVERIFY(there.last);
  here.sender.cancel();
  QVERIFY(!here.sender.isBusy());
  // the request goes, and with it the code on that screen
  QTRY_VERIFY(!there.last);
  QCOMPARE(here.finished.size(), 0);

  // and the next one is not refused for it
  Asking again(there, m_here);
  QTRY_COMPARE(again.asked.size(), 1);
}

void RemoteControlTests::oneAtATime()
{
  Asked there(m_there, [](Request *request) { request->askCode(); });
  Asking first(there, m_here);
  QTRY_COMPARE(first.asked.size(), 1);

  Asking second(there, m_here);
  QTRY_COMPARE(second.finished.size(), 1);
  QVERIFY(!second.finished.first().at(0).toBool());
  QCOMPARE(second.asked.size(), 0);
  QCOMPARE(first.finished.size(), 0);
}

QTEST_MAIN(RemoteControlTests)
