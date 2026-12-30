/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

#include <cstdint>

/**
 * @defgroup protocol_structures Protocol Data Structures
 * @brief Data structures used in protocol messages
 * @{
 */

/**
 * @brief Client computer information structure
 *
 * Contains comprehensive information about a secondary computer,
 * including dimensions, position, and current mouse location.
 * This data is sent via kMsgDInfo messages.
 *
 * **Usage**:
 * - Sent by client in response to kMsgQInfo
 * - Sent when computer resolution changes
 * - Used by server for computer layout calculations
 *
 * **Coordinate System**:
 * - Origin (0,0) is typically top-left corner
 * - Coordinates can be negative for multi-monitor setups
 * - All values are in pixels
 *
 * @see kMsgDInfo, kMsgQInfo
 * @since Protocol version 1.0
 */
class ClientInfo
{
public:
  /**
   * @brief Computer position coordinates
   *
   * The position of the upper-left corner of the computer in the
   * virtual desktop coordinate system. This is typically (0,0)
   * for single-monitor setups, but can be different in multi-monitor
   * configurations.
   *
   * @since Protocol version 1.0
   */
  int32_t m_x; ///< Left edge X coordinate
  int32_t m_y; ///< Top edge Y coordinate

  /**
   * @brief Computer dimensions
   *
   * The size of the computer in pixels. These values represent
   * the usable computer area for mouse movement and window placement.
   *
   * @since Protocol version 1.0
   */
  int32_t m_w; ///< Computer width in pixels
  int32_t m_h; ///< Computer height in pixels

  /**
   * @brief Obsolete jump zone size
   *
   * @deprecated This field is no longer used and should be set to 0
   * @since Protocol version 1.0
   */
  int32_t obsolete1;

  /**
   * @brief Current mouse position
   *
   * The current location of the mouse cursor on this computer.
   * Coordinates are relative to the computer's coordinate system
   * (m_x, m_y represent the origin).
   *
   * **Usage**:
   * - Updated when mouse moves on this computer
   * - Used for cursor synchronization between computers
   * - Helps with smooth transitions during computer switching
   *
   * @since Protocol version 1.0
   */
  int32_t m_mx; ///< Mouse X position
  int32_t m_my; ///< Mouse Y position
};

/** @} */ // end of protocol_structures group
