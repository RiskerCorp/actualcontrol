/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#pragma once

#import <Foundation/Foundation.h>

#include <condition_variable>
#include <memory>
#include <mutex>
#include <vector>

namespace draghelper {

struct Item
{
  NSString *name;
  NSString *path;
  bool isDirectory = false;
  uint64_t size = 0;
  uint32_t count = 1; // files and folders in this item, itself included
};

struct Session
{
  uint32_t transferId = 0;
  std::vector<Item> items;
  std::vector<bool> ready;
  std::vector<uint64_t> bytes;        // received so far, per item
  std::vector<NSProgress *> progress; // published while an item is pending after the drop
  std::vector<bool> placeholder;      // a placeholder was put at the destination
  std::vector<bool> settled;          // its promise finished (delivered or failed)
  std::vector<bool> delivered;        // its promise was answered (with or without placeholder)
  NSString *destination = nil;        // display name of the drop folder
  bool failed = false;
  bool dragStarted = false;
  bool local = false; // items are the user's own files, dragged as file URLs
  std::mutex mutex;
  std::condition_variable changed;
};

void addSession(const std::shared_ptr<Session> &session);
std::shared_ptr<Session> findSession(uint32_t transferId);
void removeSession(uint32_t transferId);

} // namespace draghelper
