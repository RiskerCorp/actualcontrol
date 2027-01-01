/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2024 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "Messages.h"

#include "common/Settings.h"
#include "common/UrlConstants.h"
#include "common/VersionInfo.h"
#include "gui/Alert.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QMutex>
#include <QTextStream>
#include <QThread>

#include <cstdlib>

namespace deskflow::gui::messages {

namespace {

const auto kForceDebugMessages = QStringList{
    QStringLiteral("No functional TLS backend was found"), QStringLiteral("No TLS backend is available"),
    QStringLiteral("QSslSocket::connectToHostEncrypted: TLS initialization failed"),
    QStringLiteral("Retrying to obtain clipboard."), QStringLiteral("Unable to obtain clipboard.")
};

bool s_logDebug = false;

QMutex s_errorMutex;
bool s_isErrorShown = false;
QStringList s_ignoredErrors;

void log(QtMsgType type, const QString &message, const QString &fileLine)
{
  if (kForceDebugMessages.contains(message))
    type = QtDebugMsg;

  QString typeString;
  auto *out = stdout;
  switch (type) {
  case QtDebugMsg:
    if (!s_logDebug)
      return;
    typeString = QStringLiteral("DEBUG");
    break;
  case QtInfoMsg:
    typeString = QStringLiteral("INFO");
    break;
  case QtWarningMsg:
    typeString = QStringLiteral("WARNING");
    out = stderr;
    break;
  case QtCriticalMsg:
    typeString = QStringLiteral("CRITICAL");
    out = stderr;
    break;
  case QtFatalMsg:
    typeString = QStringLiteral("FATAL");
    out = stderr;
    break;
  }

  const auto time = QDateTime::currentDateTime().toString(Qt::ISODateWithMs);
  QTextStream stream(out);
  stream << QStringLiteral("[%1] %2: %3\n").arg(time, typeString, message);
  if (!fileLine.isEmpty())
    stream << '\t' << fileLine << '\n';
}

actualcontrol::Alert errorAlert(const QString &title, const QString &message, const QString &fileLine)
{
  const auto text =
      QObject::tr("Please report it, with this text, at %1\n\nv%2\n%3\n%4").arg(kUrlHelp, kVersion, message, fileLine);
  return {.title = title.toStdString(), .text = text.toStdString()};
}

void showFatalError(const QString &message, const QString &fileLine)
{
  // wait for the user: the app is gone after this. only the main thread can
  if (QCoreApplication::instance() && QThread::currentThread() == QCoreApplication::instance()->thread())
    actualcontrol::showAlert(errorAlert(QObject::tr("%1 has to stop").arg(kAppName), message, fileLine));
}

void showError(const QString &message, const QString &fileLine)
{
  {
    const QMutexLocker lock(&s_errorMutex);
    // one at a time; the others are in the log
    if (s_isErrorShown || s_ignoredErrors.contains(message))
      return;
    s_isErrorShown = true;
  }
  auto alert = errorAlert(QObject::tr("Something went wrong in %1").arg(kAppName), message, fileLine);
  alert.checkbox = QObject::tr("Don't show this again").toStdString();
  // the message handler must not wait for it
  actualcontrol::showAlertLater(alert, [message](const actualcontrol::AlertAnswer &answer) {
    const QMutexLocker lock(&s_errorMutex);
    s_isErrorShown = false;
    if (answer.isChecked)
      s_ignoredErrors.append(message);
  });
}

void handleMessage(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
  const auto fileLine =
      context.file ? QStringLiteral("%1:%2").arg(context.file, QString::number(context.line)) : QString();
  log(type, message, fileLine);

  if (type == QtCriticalMsg)
    showError(message, fileLine);

  if (type == QtFatalMsg) {
    showFatalError(message, fileLine);
    // developers: if you hit this line in your debugger, traverse the stack
    // to find the cause of the fatal error. important: crash the app on fatal
    // error to prevent the app being used in a broken state.
    //
    // hint: if you don't want to crash, but still want to show an error
    // message, use `qCritical()` instead of `qFatal()`. you should use
    // fatal errors when the app is in an unrecoverable state; i.e. it cannot
    // function correctly in it's current state and must be restarted.
    abort();
  }
}

} // namespace

void installHandler()
{
  // now, not in the handler: loading the settings also logs
  s_logDebug = Settings::value(Settings::Log::GuiDebug).toBool();
  qInstallMessageHandler(handleMessage);
}

} // namespace deskflow::gui::messages
