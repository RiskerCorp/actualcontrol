/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2004 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

// OSXComputer: file drags to and from another computer

#include "platform/computer/OSXComputer.h"

#include "arch/Arch.h"
#include "base/Event.h"
#include "base/IEventQueue.h"
#include "base/Log.h"
#include "platform/OSXFileDrag.h"

#include <filesystem>

#include "OSXComputerHelpers.h"

//
// file drag and drop
//

bool OSXComputer::getDraggedFiles(std::vector<std::string> &paths)
{
  namespace fd = deskflow::osx::filedrag;
  if (m_isPrimary) {
    if (!m_isOnComputer || !CGEventSourceButtonState(kCGEventSourceStateCombinedSessionState, kCGMouseButtonLeft)) {
      return false;
    }
  } else if (!m_buttonState.test(0)) {
    // on a client the button is held by us, on behalf of the server
    return false;
  }
  const int64_t snapshot = m_dragChangeCountAtMouseDown;
  if (snapshot < 0 || fd::dragPasteboardChangeCount() == snapshot) {
    return false;
  }
  paths = fd::draggedFilePaths();
  return !paths.empty();
}

void OSXComputer::cancelLocalDrag()
{
  LOG_DEBUG("file drag: cancelling local drag");
  m_dragChangeCountAtMouseDown = -1;
  // the server leaves right after: see leave()
  m_fileDragCancelledOnLeave = m_isPrimary;
  deskflow::osx::filedrag::postCancelKey();
}

void OSXComputer::addFileDragHandlers()
{
  if (m_fileDragHandlerAdded) {
    return;
  }
  m_events->addHandler(EventTypes::FileDragWindowReady, this, [this](const Event &e) {
    const auto *info = static_cast<deskflow::filedrag::FileDragEndedInfo *>(e.getDataObject());
    onFileDragWindowReady(info->m_transferId);
  });
  m_events->addHandler(EventTypes::FileDragWindowPlaced, this, [this](const Event &e) {
    const auto *info = static_cast<deskflow::filedrag::FileDragEndedInfo *>(e.getDataObject());
    onFileDragWindowPlaced(info->m_transferId);
  });
  m_fileDragHandlerAdded = true;
}

bool OSXComputer::beginLocalFileDrag(const std::vector<std::string> &paths)
{
  namespace fd = deskflow::osx::filedrag;
  if (paths.empty()) {
    return false;
  }
  addFileDragHandlers();

  std::vector<fd::Item> items;
  for (const auto &path : paths) {
    std::error_code ec;
    const std::filesystem::path p(path);
    if (!std::filesystem::exists(p, ec)) {
      continue; // moved or deleted meanwhile
    }
    items.push_back({p.filename().string(), 0, path, std::filesystem::is_directory(p, ec), 1});
  }
  if (items.empty()) {
    return false;
  }

  const uint32_t dragId = m_nextLocalDragId++;
  IEventQueue *events = m_events;
  void *self = this;
  fd::Callbacks callbacks;
  callbacks.ready = [events, self, dragId] {
    events->addEvent(
        Event(EventTypes::FileDragWindowReady, self, new deskflow::filedrag::FileDragEndedInfo(dragId, false))
    );
  };
  callbacks.placed = [events, self, dragId] {
    events->addEvent(
        Event(EventTypes::FileDragWindowPlaced, self, new deskflow::filedrag::FileDragEndedInfo(dragId, false))
    );
  };

  // as for an incoming drag: the helper keeps its panel under the real cursor
  // and the press is injected wherever the cursor is when it is ready
  CGEventRef now = CGEventCreate(nullptr);
  const CGPoint pos = CGEventGetLocation(now);
  CFRelease(now);
  m_hasDeferredMove = false;
  m_pendingFileDrag = dragId;
  m_pendingFileDragSince = Arch::time();
  m_leftReleasesAtDragBegin = m_leftReleases;
  LOG_DEBUG("file drag: dragging %zu item(s) again from the cursor (%.0f,%.0f)", items.size(), pos.x, pos.y);
  fd::beginLocal(dragId, std::move(items), pos.x, pos.y, std::move(callbacks));
  return true;
}

bool OSXComputer::beginFileDrag(uint32_t transferId, const std::vector<deskflow::filedrag::StagedItem> &files)
{
  namespace fd = deskflow::osx::filedrag;
  if (files.empty()) {
    return false;
  }
  addFileDragHandlers();

  std::vector<fd::Item> items;
  for (const auto &f : files) {
    items.push_back({f.name, f.size, f.path, f.isDirectory, f.entryCount});
  }

  IEventQueue *events = m_events;
  void *self = this;
  void *target = getEventTarget();
  fd::Callbacks callbacks;
  callbacks.ready = [events, self, transferId] {
    events->addEvent(
        Event(EventTypes::FileDragWindowReady, self, new deskflow::filedrag::FileDragEndedInfo(transferId, false))
    );
  };
  callbacks.placed = [events, self, transferId] {
    events->addEvent(
        Event(EventTypes::FileDragWindowPlaced, self, new deskflow::filedrag::FileDragEndedInfo(transferId, false))
    );
  };
  callbacks.ended = [events, target, transferId](bool accepted) {
    events->addEvent(
        Event(EventTypes::FileDragEnded, target, new deskflow::filedrag::FileDragEndedInfo(transferId, accepted))
    );
  };
  callbacks.delivered = [events, target, transferId](size_t index, bool ok) {
    events->addEvent(Event(
        EventTypes::FileDragDelivered, target,
        new deskflow::filedrag::FileDragItemInfo(transferId, static_cast<uint32_t>(index), ok)
    ));
  };
  callbacks.cancelRequested = [events, target, transferId] {
    events->addEvent(
        Event(EventTypes::FileDragCancelRequested, target, new deskflow::filedrag::FileDragEndedInfo(transferId, false))
    );
  };

  if (m_isPrimary) {
    // the user moves the real cursor here: the helper keeps its panel under
    // it, and the press is injected wherever the cursor is when it is ready
    CGEventRef now = CGEventCreate(nullptr);
    const CGPoint pos = CGEventGetLocation(now);
    CFRelease(now);
    m_pendingFileDrag = transferId;
    m_pendingFileDragSince = Arch::time();
    m_leftReleasesAtDragBegin = m_leftReleases;
    LOG_DEBUG("file drag: preparing drag window at the cursor (%.0f,%.0f)", pos.x, pos.y);
    fd::beginReceive(transferId, std::move(items), pos.x, pos.y, std::move(callbacks));
    return true;
  }

  if (!cursor().m_valid) {
    int32_t x;
    int32_t y;
    getCursorPos(x, y);
  }

  m_pendingFileDrag = transferId;
  m_pendingFileDragSince = Arch::time();
  m_hasDeferredMove = false;
  const auto current = cursor();
  LOG_DEBUG("file drag: preparing drag window at %d,%d", current.m_x, current.m_y);
  fd::beginReceive(transferId, std::move(items), current.m_x, current.m_y, std::move(callbacks));
  return true;
}

void OSXComputer::onFileDragWindowReady(uint32_t transferId)
{
  if (transferId != m_pendingFileDrag) {
    return;
  }
  // Decide where to press and park the window there first: if the window kept
  // following the cursor, a move between the press and its delivery could pull
  // it away and the press would hit whatever is underneath.
  if (m_isPrimary) {
    CGEventRef now = CGEventCreate(nullptr);
    m_fileDragPressAt = CGEventGetLocation(now);
    CFRelease(now);
  } else {
    const auto current = cursor();
    m_fileDragPressAt = CGPointMake(current.m_x, current.m_y); // moves are held back meanwhile
  }
  deskflow::osx::filedrag::pressAt(transferId, m_fileDragPressAt.x, m_fileDragPressAt.y);
}

void OSXComputer::onFileDragWindowPlaced(uint32_t transferId)
{
  if (transferId != m_pendingFileDrag) {
    return;
  }
  m_pendingFileDrag = 0;

  if (m_isPrimary) {
    if (!m_isOnComputer || Arch::time() - m_pendingFileDragSince > 2.0 || m_leftReleases != m_leftReleasesAtDragBegin) {
      LOG_WARN("file drag: too late to start the drag here (button released or cursor gone)");
      deskflow::osx::filedrag::abortReceive(transferId);
      m_events->addEvent(Event(
          EventTypes::FileDragEnded, getEventTarget(), new deskflow::filedrag::FileDragEndedInfo(transferId, false)
      ));
      return;
    }
    // The user still holds the physical button, but its press happened on the
    // client, so the system did not see it. Press for them under the cursor
    // (tagged: our event tap lets it through); their real release ends the drag.
    LOG_DEBUG("file drag: window placed, pressing the button");
    // the drag this press starts can be handed over again (getDraggedFiles)
    m_dragChangeCountAtMouseDown = deskflow::osx::filedrag::dragPasteboardChangeCount();
    CGEventRef down = CGEventCreateMouseEvent(nullptr, kCGEventLeftMouseDown, m_fileDragPressAt, kCGMouseButtonLeft);
    if (needsEventNumber()) {
      if (m_mouseEventNumber == 0) {
        m_mouseEventNumber =
            CGEventSourceCounterForEventType(kCGEventSourceStateHIDSystemState, kCGEventLeftMouseDown) +
            CGEventSourceCounterForEventType(kCGEventSourceStateHIDSystemState, kCGEventRightMouseDown) +
            CGEventSourceCounterForEventType(kCGEventSourceStateHIDSystemState, kCGEventOtherMouseDown);
      }
      ++m_mouseEventNumber;
      CGEventSetIntegerValueField(down, kCGMouseEventNumber, m_mouseEventNumber);
    }
    CGEventSetIntegerValueField(down, kCGMouseEventClickState, 1);
    CGEventSetIntegerValueField(down, kCGEventSourceUserData, deskflow::osx::filedrag::kSyntheticEventTag);
    CGEventPost(kCGHIDEventTap, down);
    CFRelease(down);
    return;
  }

  // the cursor has not moved since the window was placed under it
  LOG_DEBUG("file drag: window placed, pressing the button");
  fakeMouseButton(kButtonLeft, true);
  if (m_hasDeferredMove) {
    m_hasDeferredMove = false;
    fakeMouseMove(m_deferredX, m_deferredY);
  }
}

void OSXComputer::giveUpPendingFileDrag(const char *why)
{
  const uint32_t transferId = m_pendingFileDrag;
  m_pendingFileDrag = 0;
  LOG_WARN("file drag: %s", why);
  deskflow::osx::filedrag::abortReceive(transferId);
  m_events->addEvent(
      Event(EventTypes::FileDragEnded, getEventTarget(), new deskflow::filedrag::FileDragEndedInfo(transferId, false))
  );
  if (m_hasDeferredMove) {
    m_hasDeferredMove = false;
    fakeMouseMove(m_deferredX, m_deferredY);
  }
}

void OSXComputer::fileDragItemInfo(uint32_t transferId, uint32_t item, uint64_t size, uint32_t entries)
{
  deskflow::osx::filedrag::itemInfo(transferId, item, size, entries);
}

void OSXComputer::fileDragItemReady(uint32_t transferId, uint32_t item)
{
  deskflow::osx::filedrag::itemReady(transferId, item);
}

void OSXComputer::fileDragProgress(uint32_t transferId, uint32_t item, uint64_t bytes)
{
  deskflow::osx::filedrag::itemProgress(transferId, item, bytes);
}

void OSXComputer::abortFileDrag(uint32_t transferId)
{
  if (transferId == m_pendingFileDrag) {
    m_pendingFileDrag = 0;
    if (m_hasDeferredMove) {
      m_hasDeferredMove = false;
      fakeMouseMove(m_deferredX, m_deferredY);
    }
  }
  deskflow::osx::filedrag::abortReceive(transferId);
}
