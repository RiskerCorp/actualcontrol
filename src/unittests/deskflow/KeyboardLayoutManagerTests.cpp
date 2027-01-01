/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2014 - 2024 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "base/Log.h"

#include "deskflow/KeyboardLayoutManager.h"

namespace {

Log s_log;

} // namespace

SETUP()
{
  s_log.setFilter(LogLevel::Level::Verbose);
}

TEST(remoteLayouts)
{
  std::string remoteLayouts = "ruenuk";
  deskflow::KeyboardLayoutManager manager({"ru", "en", "uk"});

  manager.setRemoteLayouts(remoteLayouts);
  CHECK_EQUAL(manager.getRemoteLayouts(), (std::vector<std::string>{"ru", "en", "uk"}));

  manager.setRemoteLayouts(std::string());
  CHECK(manager.getRemoteLayouts().empty());
}

TEST(remoteLayouts_tooShort_returnsEmpty)
{
  deskflow::KeyboardLayoutManager manager({"ru", "en", "uk"});

  manager.setRemoteLayouts("a");
  CHECK(manager.getRemoteLayouts().empty());
}

TEST(remoteLayouts_oddLength_returnsEmpty)
{
  deskflow::KeyboardLayoutManager manager({"ru", "en", "uk"});

  manager.setRemoteLayouts("rue");
  CHECK(manager.getRemoteLayouts().empty());
}

TEST(localLayout)
{
  std::vector<std::string> localLayouts = {"ru", "en", "uk"};
  deskflow::KeyboardLayoutManager manager(localLayouts);
  CHECK_EQUAL(manager.getLocalLayouts(), (std::vector<std::string>{"ru", "en", "uk"}));
}

TEST(missedLayout)
{
  std::string remoteLayouts = "ruenuk";
  std::vector<std::string> localLayouts = {"en"};
  deskflow::KeyboardLayoutManager manager(localLayouts);

  manager.setRemoteLayouts(remoteLayouts);
  CHECK_EQUAL(manager.getMissedLayouts(), "ru, uk");
}

TEST(layoutInstall)
{
  std::vector<std::string> localLayouts = {"ru", "en", "uk"};
  deskflow::KeyboardLayoutManager manager(localLayouts);

  CHECK(!manager.isLayoutInstalled("us"));
  CHECK(manager.isLayoutInstalled("en"));
}

TEST(serializeLocalLayouts)
{
  std::vector<std::string> localLayouts = {"ru", "en", "uk"};
  deskflow::KeyboardLayoutManager manager(localLayouts);

  CHECK_EQUAL(manager.getSerializedLocalLayouts(), "ruenuk");
}
