/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

/**
 * @defgroup protocol_files File Transfer Messages
 * @ingroup protocol_data
 * @brief File transfer and drag-and-drop messages (v1.5+)
 * @{
 */

/**
 * @brief File transfer data
 *
 * **Message Code**: `"DFTR"`
 * **Direction**: Primary ↔ Secondary
 * **Format**: `"DFTR%1i%s"`
 * **Parameters**:
 * - `$1`: Transfer mark (1 byte) - Transfer state
 * - `$2`: Data (string) - Content depends on mark
 *
 * **Transfer Marks**:
 * - `1` (kDataStart): Data contains file size (8 bytes)
 * - `2` (kDataChunk): Data contains file content chunk
 * - `3` (kDataEnd): Transfer complete (data may be empty)
 *
 * **Example Transfer Sequence**:
 *
 * Send 4096 bytes
 * ```
 * "DFTR\x01\x00\x00\x00\x00\x00\x00\x10\x00"
 * "DFTR\x02[1024 bytes of file data]"
 * "DFTR\x02[1024 bytes of file data]"
 * "DFTR\x02[1024 bytes of file data]"
 * "DFTR\x02[1024 bytes of file data]"
 * "DFTR\x03"
 * ```
 *
 * **Protocol Flow**:
 * 1. Sender initiates with kDataStart containing total file size
 * 2. Sender sends multiple kDataChunk messages with file content
 * 3. Sender concludes with kDataEnd to signal completion
 * 4. Receiver can abort by closing connection
 *
 * @see kMsgDDragInfo, EDataTransfer
 * @since Protocol version 1.5
 * @deprecated File drag and drop is no longer implemented.
 */
extern const char *const kMsgDFileTransfer;

/**
 * @brief Drag and drop information
 *
 * **Message Code**: `"DDRG"`
 * **Direction**: Primary ↔ Secondary
 * **Format**: `"DDRG%2i%s"`
 * **Parameters**:
 * - `$1`: Number of files (2 bytes)
 * - `$2`: File paths (string) - Null-separated file paths
 *
 * **Example**:
 *
 * Dragging 2 files
 * ``` * "DDRG\x00\x02/path/to/file1.txt\x00/path/to/file2.txt\x00"
 * ```
 *
 * Sent when a drag-and-drop operation begins. Contains the list
 * of files being dragged. The actual file transfer follows using
 * kMsgDFileTransfer messages.
 *
 * **File Path Format**:
 * - Paths are null-terminated strings
 * - Multiple paths are concatenated with null separators
 * - Paths should use forward slashes for compatibility
 *
 * @see kMsgDFileTransfer
 * @since Protocol version 1.5
 * @deprecated File drag and drop is no longer implemented.
 */
extern const char *const kMsgDDragInfo;

/**
 * @brief File drag: begin
 *
 * **Message Code**: `"DGBN"`
 * **Direction**: Primary → Secondary
 * **Format**: `"DGBN%4i%s"`
 * - `$1`: Transfer id
 * - `$2`: Manifest (see deskflow::filedrag::Manifest::serialize)
 *
 * Sent right before kMsgCEnter when the user drags files across the edge.
 * File contents follow in kMsgDFileDragData messages, file by file, in order.
 *
 * @since Protocol version 1.9
 */
extern const char *const kMsgDFileDragBegin;

/**
 * @brief File drag: part of a large manifest
 *
 * **Message Code**: `"DGBP"`
 * **Format**: `"DGBP%4i%s"` (transfer id, bytes)
 * **Direction**: Both
 *
 * A manifest larger than deskflow::filedrag::kManifestPartSize is split: its
 * leading parts come in these messages, right before kMsgDFileDragBegin
 * or kMsgDFileDragManifest, which carries the rest.
 * Only sent after negotiating protocol 1.11.
 *
 * @since Protocol version 1.11
 */
extern const char *const kMsgDFileDragManifestPart;

//! Start folder promises with just the dragged items, before scanning them.
extern const char *const kMsgDFileDragPreview;
//! Full manifest after a preview (possibly preceded by DGBP parts).
extern const char *const kMsgDFileDragManifest;

/**
 * @brief File drag: data chunk
 *
 * **Message Code**: `"DGDT"`
 * **Format**: `"DGDT%4i%4i%s"` (transfer id, file index, bytes)
 *
 * @since Protocol version 1.9
 */
extern const char *const kMsgDFileDragData;

/**
 * @brief File drag: file complete
 *
 * **Message Code**: `"DGFE"`
 * **Format**: `"DGFE%4i%4i"` (transfer id, file index)
 *
 * @since Protocol version 1.9
 */
extern const char *const kMsgDFileDragFileEnd;

/**
 * @brief File drag: acknowledge received chunks
 *
 * **Message Code**: `"DGAK"`
 * **Direction**: Secondary → Primary
 * **Format**: `"DGAK%4i%4i"` (transfer id, total chunks received)
 *
 * The sender bounds the unacknowledged chunks in flight (a window that adapts
 * to how long acks take, see deskflow::filedrag::WindowControl) so file data
 * never delays input events for long.
 *
 * @since Protocol version 1.9
 */
extern const char *const kMsgDFileDragAck;

/**
 * @brief File drag: cancel
 *
 * **Message Code**: `"DGCN"`
 * **Direction**: Primary ↔ Secondary
 * **Format**: `"DGCN%4i%1i"` (transfer id, deskflow::filedrag::CancelReason)
 *
 * @since Protocol version 1.9
 */
extern const char *const kMsgDFileDragCancel;

/**
 * @brief File drag: client drag state
 *
 * **Message Code**: `"DGST"`
 * **Direction**: Secondary → Primary
 * **Format**: `"DGST%1i"` (1 = the user is dragging files on the client, 0 = not any more)
 *
 * Lets the server allow the cursor to leave the client while the mouse
 * button is held, so the drag can continue on the server.
 *
 * @since Protocol version 1.9
 */
extern const char *const kMsgDFileDragState;

/**
 * @brief File drag: hand over
 *
 * **Message Code**: `"DGHO"`
 * **Direction**: Primary → Secondary
 * **Format**: `"DGHO"`
 *
 * Sent right before leaving a client that reported a file drag: the client
 * cancels its local drag, releases the button and sends the dragged files
 * with kMsgDFileDragBegin and the following messages (which therefore flow
 * in both directions; transfer ids from the client start at 0x80000000).
 *
 * @since Protocol version 1.9
 */
extern const char *const kMsgCFileDragHandOver;

/**
 * @brief Resume the client's original file drag on the next enter.
 *
 * **Message Code / Format**: `"DGRT"`
 * **Direction**: Primary → Secondary
 *
 * Sent before enter when a client → server drag goes back without a drop.
 * The server cancels its incoming transfer separately. The client resumes
 * its original file URLs, even if the file list has not arrived yet.
 *
 * @since Protocol version 1.12
 */
extern const char *const kMsgCFileDragReturn;

/** @} */ // end of protocol_files group
