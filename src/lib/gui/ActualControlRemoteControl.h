/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-04 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "net/CodeProof.h"
#include "net/Fingerprint.h"

#include <QDeadlineTimer>
#include <QHostAddress>
#include <QObject>
#include <QPointer>
#include <QString>

#include <memory>

class QSslServer;
class QSslSocket;
class QTimer;

//! Asking another computer to use the keyboard and mouse of this one
/*!
Every computer takes requests on a TLS port next to the server port, and
advertises it with Bonjour. A server connects with its own certificate and
asks it to connect; the other computer answers, or asks something back first.
One JSON line each time:

    -> {"command":"connect","name":"MacBook","server":"MacBook.local"}
    <- {"ask":"code","wrong":0,"share":"..."}    -> {"share":"...","proof":"..."}
    <- {"proof":"..."}
    <- {"ask":"leaveServer","server":"Werk"}     -> {"confirm":true}
    <- {"ask":"stopSharing"}                     -> {"confirm":true}
    <- {"ok":true}  or  {"ok":false,"error":"..."}

The computer asked often has no keyboard or mouse of its own, so its user
answers everything on the computer that asks. The first time, the computer
asked shows a code on its screen, to type there: whoever asks can see that
screen. Both prove that they know the code, without sending it (see
CodeProof), and trust each other from then on. Later it knows who asks by the
fingerprint of its certificate, the one its server uses too (see
AppController::handleConnectRequest).
*/
namespace actualcontrol::remote {

//! The control port: the server port plus one
quint16 controlPort(quint16 serverPort);

//! The name this computer is reached by on the local network, e.g. my-mac.local
QString localHostName();

//! What the computer asked has to know before it connects
enum class Ask
{
  Nothing,
  Code,        //!< the code on its screen: it doesn't know who asks
  LeaveServer, //!< whether it may leave the server it uses now
  StopSharing  //!< whether it may stop sharing its own keyboard and mouse
};

//! How the computer asked stands towards the one asking
struct Standing
{
  bool isTrusted = false;       //!< it knows who asks
  bool sharesItsOwn = false;    //!< it is a server itself
  bool usesOtherServer = false; //!< it is connected to another server
  Ask confirmed = Ask::Nothing; //!< what the user confirmed already
};

//! What to ask next; Ask::Nothing when it can connect
Ask nextAsk(const Standing &standing);

class Listener;

//! A request to connect to a server, waiting for its answer
class Request : public QObject
{
  Q_OBJECT

public:
  Request(
      Listener *listener, QSslSocket *socket, const QString &name, const QString &server, const Fingerprint &fingerprint
  );

  QString name() const
  {
    return m_name;
  }
  //! The server to connect to, host[:port]; the peer's address when it sent none
  QString server() const
  {
    return m_server;
  }
  //! Fingerprint of the certificate of the computer asking
  Fingerprint fingerprint() const
  {
    return m_fingerprint;
  }
  //! What its user confirmed last
  Ask confirmedAsk() const
  {
    return m_confirmed;
  }

  //! Asks for the code returned, to show on this computer's screen; followed
  //! by codeAccepted(). Empty if it was refused: too many wrong codes just now
  QString askCode();
  //! Asks the user of the other computer to confirm @p ask; followed by
  //! confirmed(). @p server: the server this computer uses now
  void askToConfirm(Ask ask, const QString &server = {});

  //! Sends the answer and closes the connection; @p error is shown to the
  //! computer that asked
  void reply(bool ok, const QString &error = {});

Q_SIGNALS:
  void codeAccepted();
  void confirmed();

private:
  friend class Listener;

  void handleLine(const QByteArray &line);
  void send(Ask ask, const QString &server);

  QPointer<Listener> m_listener;
  QPointer<QSslSocket> m_socket;
  QString m_name;
  QString m_server;
  Fingerprint m_fingerprint;
  QString m_code; // four digits, shown here and typed on the computer asking
  std::unique_ptr<CodeProof> m_proof;
  int m_wrongCodes = 0;
  Ask m_asked = Ask::Nothing; // waiting for the answer to this
  Ask m_confirmed = Ask::Nothing;
  bool m_replied = false;
};

//! Takes requests from other computers while listening
class Listener : public QObject
{
  Q_OBJECT

public:
  //! Wrong codes, of all requests together, before no code is given for a while
  static constexpr int kTries = 3;

  explicit Listener(QObject *parent = nullptr);
  ~Listener() override;

  //! Listens on @p port with the certificate and key in @p certificatePath
  bool start(quint16 port, const QString &certificatePath);
  void stop();
  bool isListening() const;
  quint16 port() const;
  //! SHA-256 of the certificate it uses, empty when not listening
  QByteArray certificateDigest() const;

Q_SIGNALS:
  //! The request is deleted once replied to, or when its connection closes
  void connectRequested(actualcontrol::remote::Request *request);

private:
  friend class Request;

  void handleConnection(QSslSocket *socket);
  void handleLine(QSslSocket *socket);

  QSslServer *m_server = nullptr;
  // one request at a time asks its user something
  QPointer<Request> m_asking;
  // no new codes until then, so nobody can go through them all
  QDeadlineTimer m_noCodeUntil;
  int m_wrongCodes = 0;
};

//! Asks another computer to connect to this one
class Sender : public QObject
{
  Q_OBJECT

public:
  explicit Sender(QObject *parent = nullptr);

  bool isBusy() const
  {
    return m_socket != nullptr;
  }

  //! Asks @p host on @p port to connect to @p server; this computer is
  //! known there as @p name
  void sendConnect(
      const QString &host, quint16 port, const QString &name, const QString &server, const QString &certificatePath
  );

  //! Answers asked(Ask::Code) with the code the user typed
  void sendCode(const QString &code);
  //! Answers asked() for the other questions: the user agrees
  void confirm();
  //! Drops the request, without finished()
  void cancel();

Q_SIGNALS:
  //! The other computer is the one that shows the code the user typed;
  //! @p fingerprint: of its certificate
  void recognised(const Fingerprint &fingerprint);
  //! The other computer asks something back: answer with sendCode() or
  //! confirm(). @p server: the server it uses now; @p wrongCodes: the codes
  //! that were wrong so far
  void asked(actualcontrol::remote::Ask ask, const QString &server, int wrongCodes);
  void finished(bool ok, const QString &error);

private:
  void send(const QByteArray &line);
  void handleAnswer(const QByteArray &line);
  void close();
  void finish(bool ok, const QString &error);

  QSslSocket *m_socket = nullptr;
  QTimer *m_timeout = nullptr;
  QByteArray m_request;
  QByteArray m_codeShare;             // of the other computer, for the code it asks
  std::unique_ptr<CodeProof> m_proof; // sent, waiting for the one of the other computer
};

} // namespace actualcontrol::remote
