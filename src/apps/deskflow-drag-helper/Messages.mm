/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#import "Messages.h"

#include <mutex>

namespace draghelper {

namespace {

std::mutex s_outMutex;

} // namespace

void emit(NSDictionary *message)
{
  NSData *json = [NSJSONSerialization dataWithJSONObject:message options:0 error:nil];
  if (json == nil) {
    return;
  }
  std::scoped_lock lock(s_outMutex);
  fwrite(json.bytes, 1, json.length, stdout);
  fputc('\n', stdout);
  fflush(stdout);
}

void emitLog(NSString *level, NSString *text)
{
  emit(@{@"evt" : @"log", @"level" : level, @"msg" : text});
}

} // namespace draghelper
