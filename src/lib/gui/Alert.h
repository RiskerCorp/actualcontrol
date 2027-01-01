/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace actualcontrol {

//! A message or question in the middle of the screen
struct Alert
{
  std::string title;
  std::string text;
  //! Return presses the first one, Escape the last one
  std::vector<std::string> buttons = {"OK"};
  //! A checkbox under the text; empty: none
  std::string checkbox;
};

struct AlertAnswer
{
  std::size_t button = 0; //!< index in Alert::buttons
  bool isChecked = false;
};

//! Shows @p alert in front of the other apps and waits for the answer. Main
//! thread only; the app goes on meanwhile
AlertAnswer showAlert(const Alert &alert);

//! Shows @p alert as soon as the main thread is free, and hands the answer to
//! @p answered there. From any thread
void showAlertLater(Alert alert, std::function<void(const AlertAnswer &)> answered);

} // namespace actualcontrol
