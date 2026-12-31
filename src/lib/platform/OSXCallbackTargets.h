/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <mutex>
#include <set>

//! The objects that callbacks from macOS may still use
/*!
macOS runs these callbacks on the main thread, while the objects go away on
another one. Unregistering the callback is not enough then: it does not wait
for a callback that is running or about to.
*/
template <class T> class OSXCallbackTargets
{
public:
  void add(T *target)
  {
    std::scoped_lock lock{m_mutex};
    m_targets.insert(target);
  }

  //! No callback uses \p target any more once this returns.
  void remove(T *target)
  {
    std::scoped_lock lock{m_mutex};
    m_targets.erase(target);
  }

  //! Calls \p function with the target, unless that is gone.
  template <class Function> void with(void *target, const Function &function)
  {
    std::scoped_lock lock{m_mutex};
    if (auto *object = static_cast<T *>(target); m_targets.contains(object)) {
      function(*object);
    }
  }

private:
  std::mutex m_mutex;
  std::set<T *> m_targets;
};
