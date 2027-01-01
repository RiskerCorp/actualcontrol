/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "deskflow/protocol/ClientInfo.h"
#include "deskflow/protocol/ClipboardMessages.h"
#include "deskflow/protocol/CommandMessages.h"
#include "deskflow/protocol/ErrorMessages.h"
#include "deskflow/protocol/FileMessages.h"
#include "deskflow/protocol/HandshakeMessages.h"
#include "deskflow/protocol/InfoMessages.h"
#include "deskflow/protocol/KeyboardMessages.h"
#include "deskflow/protocol/MouseMessages.h"
#include "deskflow/protocol/ProtocolConstants.h"
#include "deskflow/protocol/QueryMessages.h"
#include "deskflow/protocol/SystemMessages.h"

/**
 * @file ProtocolTypes.h
 * @brief Deskflow Network Protocol Specification and Implementation
 *
 * @section protocol_overview Protocol Overview
 *
 * These files define the data types, constants, and message structures for the
 * Deskflow network protocol. For a high-level conceptual overview of the protocol,
 * including the distinction between Client/Server and Primary/Secondary roles,
 * please see the @ref protocol_reference "Protocol Reference" document.
 */

/**
 * @defgroup protocol_messages Protocol Message Definitions
 * @brief All protocol message types and their format specifications
 *
 * In parameter descriptions, `$n` refers to the n\'th argument (counting from one).
 *
 * Messages are categorized by their first letter:
 * - **Greeting**: Connection handshake messages (no prefix)
 * - **C**: Command messages (server → client control)
 * - **D**: Data messages (input events, clipboard, files)
 * - **Q**: Query messages (information requests)
 * - **E**: Error messages (protocol violations, failures)
 */

/**
 * @defgroup protocol_data Data Messages
 * @ingroup protocol_messages
 * @brief Input events, clipboard data, and file transfer messages
 */
