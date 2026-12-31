/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-04 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "ActualControlRemoteControl.h"

#include <QDebug>
#include <QFile>
#include <QHostInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslServer>
#include <QSslSocket>
#include <QTimer>

#include <algorithm>
#include <iterator>
#include <utility>

#ifdef Q_OS_MACOS
#include <SystemConfiguration/SystemConfiguration.h>
#endif

namespace actualcontrol::remote {

namespace {

constexpr auto kConnect = "connect";
constexpr qint64 kMaxLine = 4096;
constexpr int kRequestTimeout = 15 * 1000;
// how long the user has to type the code, or to confirm
constexpr int kAskTimeout = 120 * 1000;
constexpr int kNoCodeTime = 60 * 1000;

constexpr std::pair<Ask, const char *> kAskNames[] = {
    {Ask::Code, "code"},
    {Ask::LeaveServer, "leaveServer"},
    {Ask::StopSharing, "stopSharing"},
};

//! This computer's certificate and key, for both ends
bool loadIdentity(const QString &path, QSslConfiguration &config)
{
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    qWarning().noquote() << "remote control: cannot read the certificate" << path;
    return false;
  }
  const auto pem = file.readAll();
  const auto certificates = QSslCertificate::fromData(pem, QSsl::Pem);
  QSslKey key(pem, QSsl::Rsa, QSsl::Pem);
  if (key.isNull())
    key = QSslKey(pem, QSsl::Ec, QSsl::Pem);
  if (certificates.isEmpty() || key.isNull()) {
    qWarning().noquote() << "remote control: no certificate and key in" << path;
    return false;
  }
  config.setLocalCertificate(certificates.first());
  config.setPrivateKey(key);
  config.setProtocol(QSsl::TlsV1_2OrLater);
  return true;
}

QByteArray jsonLine(const QJsonObject &object)
{
  return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}

QString encoded(const QByteArray &bytes)
{
  return QString::fromLatin1(bytes.toBase64());
}

QByteArray decoded(const QJsonObject &object, const QString &key)
{
  return QByteArray::fromBase64(object.value(key).toString().toLatin1());
}

QByteArray digest(const QSslCertificate &certificate)
{
  return certificate.digest(QCryptographicHash::Sha256);
}

QString peerHost(const QSslSocket *socket)
{
  const auto address = socket->peerAddress();
  bool isIpv4 = false;
  const auto ipv4 = address.toIPv4Address(&isIpv4);
  return isIpv4 ? QHostAddress(ipv4).toString() : address.toString();
}

} // namespace

quint16 controlPort(quint16 serverPort)
{
  return serverPort == 0xFFFF ? 0 : static_cast<quint16>(serverPort + 1);
}

QString localHostName()
{
#ifdef Q_OS_MACOS
  // the Bonjour name (System Settings > Sharing), not the BSD host name,
  // which other Macs may not resolve
  if (const auto name = SCDynamicStoreCopyLocalHostName(nullptr)) {
    const auto text = QString::fromCFString(name);
    CFRelease(name);
    if (!text.isEmpty())
      return text + QStringLiteral(".local");
  }
#endif
  return QHostInfo::localHostName();
}

Ask nextAsk(const Standing &standing)
{
  // first who asks: a stranger learns nothing about this computer
  if (!standing.isTrusted)
    return Ask::Code;
  auto ask = Ask::Nothing;
  if (standing.sharesItsOwn)
    ask = Ask::StopSharing;
  else if (standing.usesOtherServer)
    ask = Ask::LeaveServer;
  return ask == standing.confirmed ? Ask::Nothing : ask;
}

//
// Request
//

Request::Request(
    Listener *listener, QSslSocket *socket, const QString &name, const QString &server, const Fingerprint &fingerprint
)
    : QObject(socket),
      m_listener(listener),
      m_socket(socket),
      m_name(name),
      m_server(server),
      m_fingerprint(fingerprint),
      m_code(QStringLiteral("%1").arg(QRandomGenerator::system()->bounded(10000), 4, 10, QLatin1Char('0')))
{
}

QString Request::askCode()
{
  if (m_replied || !m_listener)
    return {};
  if (!m_listener->m_noCodeUntil.hasExpired()) {
    reply(false, tr("Too many wrong codes. Try again in a minute."));
    return {};
  }
  send(Ask::Code, {});
  return m_replied ? QString() : m_code;
}

void Request::askToConfirm(Ask ask, const QString &server)
{
  if (!m_replied && m_listener)
    send(ask, server);
}

void Request::send(Ask ask, const QString &server)
{
  auto &asking = m_listener->m_asking;
  if (asking && asking != this) {
    reply(false, tr("It is busy with another Mac"));
    return;
  }
  if (!asking) {
    asking = this;
    QTimer::singleShot(kAskTimeout, this, [this] { reply(false, tr("It took too long. Try again.")); });
  }
  m_asked = ask;

  const auto *name = std::find_if(std::begin(kAskNames), std::end(kAskNames), [&](const auto &n) { return n.first == ask; });
  QJsonObject question{{QStringLiteral("ask"), QLatin1String(name->second)}};
  if (ask == Ask::Code && m_socket) {
    m_proof = std::make_unique<CodeProof>(
        CodeProof::Side::Asked, m_code, m_fingerprint.data, digest(m_socket->localCertificate())
    );
    question[QStringLiteral("wrong")] = m_wrongCodes;
    question[QStringLiteral("share")] = encoded(m_proof->share());
  }
  if (!server.isEmpty())
    question[QStringLiteral("server")] = server;
  if (m_socket)
    m_socket->write(jsonLine(question));
}

void Request::handleLine(const QByteArray &line)
{
  const auto asked = m_asked;
  if (m_replied || asked == Ask::Nothing || !m_listener || !m_socket)
    return; // nothing was asked
  m_asked = Ask::Nothing;

  const auto answer = QJsonDocument::fromJson(line).object();
  if (asked == Ask::Code) {
    if (m_proof->setOtherShare(decoded(answer, QStringLiteral("share"))) &&
        m_proof->accepts(decoded(answer, QStringLiteral("proof")))) {
      m_listener->m_wrongCodes = 0;
      m_socket->write(jsonLine({{QStringLiteral("proof"), encoded(m_proof->proof())}}));
      Q_EMIT codeAccepted();
      return;
    }
    ++m_wrongCodes;
    // of all requests: a new connection gives no new tries
    if (++m_listener->m_wrongCodes >= Listener::kTries) {
      m_listener->m_wrongCodes = 0;
      m_listener->m_noCodeUntil.setRemainingTime(kNoCodeTime);
      reply(false, tr("Too many wrong codes. Try again in a minute."));
    } else {
      send(Ask::Code, {});
    }
    return;
  }
  if (!answer.value(QStringLiteral("confirm")).toBool()) {
    reply(false, tr("Not confirmed"));
    return;
  }
  m_confirmed = asked;
  Q_EMIT confirmed();
}

void Request::reply(bool ok, const QString &error)
{
  if (m_replied)
    return;
  m_replied = true;
  if (m_listener && m_listener->m_asking == this)
    m_listener->m_asking.clear();
  if (m_socket) {
    QJsonObject answer{{QStringLiteral("ok"), ok}};
    if (!ok)
      answer[QStringLiteral("error")] = error;
    m_socket->write(jsonLine(answer));
    m_socket->disconnectFromHost();
  }
}

//
// Listener
//

Listener::Listener(QObject *parent) : QObject(parent)
{
}

Listener::~Listener() = default;

bool Listener::start(quint16 port, const QString &certificatePath)
{
  stop();
  if (port == 0)
    return false;

  auto config = QSslConfiguration::defaultConfiguration();
  if (!loadIdentity(certificatePath, config))
    return false;
  // the certificate of who asks is checked against the trusted servers,
  // not against certificate authorities
  config.setPeerVerifyMode(QSslSocket::QueryPeer);

  m_server = new QSslServer(this);
  m_server->setSslConfiguration(config);
  m_server->setHandshakeTimeout(kRequestTimeout);
  connect(m_server, &QSslServer::sslErrors, this, [](QSslSocket *socket, const QList<QSslError> &) {
    socket->ignoreSslErrors();
  });
  connect(m_server, &QSslServer::errorOccurred, this, [](QSslSocket *, QAbstractSocket::SocketError error) {
    qDebug() << "remote control: a connection failed," << error;
  });
  connect(m_server, &QSslServer::pendingConnectionAvailable, this, [this] {
    while (m_server && m_server->hasPendingConnections()) {
      if (auto *socket = qobject_cast<QSslSocket *>(m_server->nextPendingConnection()))
        handleConnection(socket);
    }
  });

  if (!m_server->listen(QHostAddress::Any, port)) {
    qWarning().noquote() << "remote control: cannot listen on port" << port << m_server->errorString();
    stop();
    return false;
  }
  qInfo().noquote() << "remote control: listening on port" << port;
  return true;
}

void Listener::stop()
{
  if (m_server == nullptr)
    return;
  m_server->close();
  m_server->deleteLater();
  m_server = nullptr;
}

bool Listener::isListening() const
{
  return m_server != nullptr && m_server->isListening();
}

quint16 Listener::port() const
{
  return isListening() ? m_server->serverPort() : 0;
}

QByteArray Listener::certificateDigest() const
{
  return isListening() ? digest(m_server->sslConfiguration().localCertificate()) : QByteArray();
}

void Listener::handleConnection(QSslSocket *socket)
{
  connect(socket, &QSslSocket::disconnected, socket, &QObject::deleteLater);
  connect(socket, &QSslSocket::readyRead, this, [this, socket] { handleLine(socket); });
  // one request per connection, soon after it opens
  QTimer::singleShot(kRequestTimeout, socket, [socket] {
    if (socket->findChild<Request *>() == nullptr)
      socket->abort();
  });
  handleLine(socket);
}

void Listener::handleLine(QSslSocket *socket)
{
  if (!socket->canReadLine()) {
    if (socket->bytesAvailable() > kMaxLine)
      socket->abort();
    return;
  }

  const auto line = socket->readLine(kMaxLine);
  if (auto *request = socket->findChild<Request *>()) {
    request->handleLine(line);
    return;
  }
  const auto json = QJsonDocument::fromJson(line).object();
  const auto refuse = [socket](const QString &error) {
    socket->write(jsonLine({{QStringLiteral("ok"), false}, {QStringLiteral("error"), error}}));
    socket->disconnectFromHost();
  };

  if (json.value(QStringLiteral("command")).toString() != QLatin1String(kConnect)) {
    refuse(tr("Unknown command"));
    return;
  }
  const auto certificate = socket->peerCertificate();
  if (certificate.isNull()) {
    refuse(tr("No certificate"));
    return;
  }

  const auto name = json.value(QStringLiteral("name")).toString().trimmed().left(64);
  auto server = json.value(QStringLiteral("server")).toString().trimmed().left(255);
  if (server.isEmpty())
    server = peerHost(socket);
  const Fingerprint fingerprint{QCryptographicHash::Sha256, digest(certificate)};

  qInfo().noquote() << "remote control:" << (name.isEmpty() ? peerHost(socket) : name)
                    << "asks this computer to connect to" << server;
  Q_EMIT connectRequested(new Request(this, socket, name, server, fingerprint));
}

//
// Sender
//

Sender::Sender(QObject *parent) : QObject(parent), m_timeout(new QTimer(this))
{
  m_timeout->setSingleShot(true);
  connect(m_timeout, &QTimer::timeout, this, [this] { finish(false, tr("No answer")); });
}

void Sender::sendConnect(
    const QString &host, quint16 port, const QString &name, const QString &server, const QString &certificatePath
)
{
  if (m_socket != nullptr)
    return;

  auto config = QSslConfiguration::defaultConfiguration();
  if (!loadIdentity(certificatePath, config)) {
    Q_EMIT finished(false, tr("This Mac has no certificate"));
    return;
  }
  // who answers is not checked here: it is only trusted once it proved that it
  // shows the code the user typed
  config.setPeerVerifyMode(QSslSocket::VerifyNone);

  m_request = jsonLine({
      {QStringLiteral("command"), QLatin1String(kConnect)},
      {QStringLiteral("name"), name},
      {QStringLiteral("server"), server},
  });

  m_proof.reset();
  m_socket = new QSslSocket(this);
  m_socket->setSslConfiguration(config);
  auto *socket = m_socket;
  connect(socket, &QSslSocket::sslErrors, socket, [socket](const QList<QSslError> &) { socket->ignoreSslErrors(); });
  connect(socket, &QSslSocket::encrypted, this, [this, socket] { socket->write(m_request); });
  connect(socket, &QSslSocket::readyRead, this, [this, socket] {
    // an answer may close the socket, or be followed by another one
    while (m_socket == socket && socket->canReadLine())
      handleAnswer(socket->readLine(kMaxLine));
  });
  connect(socket, &QSslSocket::errorOccurred, this, [this, socket](QAbstractSocket::SocketError) {
    finish(false, socket->errorString());
  });
  m_timeout->start(kRequestTimeout);

  qInfo().noquote() << "remote control: asking" << host << "to connect to" << server;
  m_socket->connectToHostEncrypted(host, port);
}

void Sender::handleAnswer(const QByteArray &line)
{
  const auto answer = QJsonDocument::fromJson(line).object();
  const auto question = answer.value(QStringLiteral("ask")).toString();
  if (m_proof && question != QLatin1String("code") && answer.value(QStringLiteral("ok")) != false) {
    // it took the code: now it has to prove that it knows it too
    const auto proof = std::exchange(m_proof, nullptr);
    if (!proof->accepts(decoded(answer, QStringLiteral("proof")))) {
      finish(false, tr("It is not the Mac that shows the code"));
      return;
    }
    Q_EMIT recognised({QCryptographicHash::Sha256, digest(m_socket->peerCertificate())});
    return;
  }
  if (question.isEmpty()) {
    finish(answer.value(QStringLiteral("ok")).toBool(), answer.value(QStringLiteral("error")).toString());
    return;
  }
  const auto *name =
      std::find_if(std::begin(kAskNames), std::end(kAskNames), [&](const auto &n) { return question == QLatin1String(n.second); });
  if (name == std::end(kAskNames)) {
    finish(false, tr("Actual Control on the other Mac is a different version"));
    return;
  }
  m_proof.reset();
  m_codeShare = decoded(answer, QStringLiteral("share"));
  // the other computer gives up first
  m_timeout->start(kAskTimeout + kRequestTimeout);
  Q_EMIT asked(
      name->first, answer.value(QStringLiteral("server")).toString().left(64), answer.value(QStringLiteral("wrong")).toInt()
  );
}

void Sender::send(const QByteArray &line)
{
  if (m_socket == nullptr)
    return;
  m_socket->write(line);
  m_timeout->start(kRequestTimeout);
}

void Sender::sendCode(const QString &code)
{
  if (m_socket == nullptr)
    return;
  m_proof = std::make_unique<CodeProof>(
      CodeProof::Side::Asking, code, digest(m_socket->localCertificate()), digest(m_socket->peerCertificate())
  );
  if (!m_proof->setOtherShare(m_codeShare)) {
    finish(false, tr("Actual Control on the other Mac is a different version"));
    return;
  }
  send(jsonLine({
      {QStringLiteral("share"), encoded(m_proof->share())},
      {QStringLiteral("proof"), encoded(m_proof->proof())},
  }));
}

void Sender::confirm()
{
  send(jsonLine({{QStringLiteral("confirm"), true}}));
}

void Sender::cancel()
{
  if (m_socket == nullptr)
    return;
  qInfo("remote control: the request is cancelled");
  close();
}

void Sender::close()
{
  m_timeout->stop();
  m_socket->disconnect(this);
  m_socket->abort();
  m_socket->deleteLater();
  m_socket = nullptr;
}

void Sender::finish(bool ok, const QString &error)
{
  if (m_socket == nullptr)
    return;
  close();
  if (ok)
    qInfo("remote control: the other computer connects");
  else
    qWarning().noquote() << "remote control: the other computer does not connect:" << error;
  Q_EMIT finished(ok, error);
}

} // namespace actualcontrol::remote
