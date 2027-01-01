/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "server/ClientProxy1_10.h"

#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"

#include <cstring>

ClientProxy1_10::ClientProxy1_10(
    const std::string &name, deskflow::IStream *adoptedStream, Server *server, IEventQueue *events, bool largeManifests,
    bool fileDragReturn, bool mouseWheelEvents
)
    : ClientProxy1_9(name, adoptedStream, server, events, largeManifests),
      m_fileDragReturn(fileDragReturn),
      m_mouseWheelEvents(mouseWheelEvents)
{
}

void ClientProxy1_10::returnFileDrag()
{
  if (m_fileDragReturn) {
    ProtocolUtil::writef(getStream(), kMsgCFileDragReturn);
  }
}

void ClientProxy1_10::trackpadEvent(const std::string &bytes)
{
  ProtocolUtil::writef(getStream(), kMsgDTrackpadEvent, &bytes);
}

bool ClientProxy1_10::parseMessage(const uint8_t *code)
{
  if (memcmp(code, kMsgDScreenLockState, 4) != 0) {
    return ClientProxy1_9::parseMessage(code);
  }
  // Up to version 1.5.1 a client reports when its screen is locked. Nothing uses
  // that any more, but it has to be read to get to the next message.
  uint8_t state = 0;
  std::string token;
  ProtocolUtil::readf(getStream(), kMsgDScreenLockState + 4, &state, &token);
  return true;
}
