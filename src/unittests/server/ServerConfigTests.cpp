/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2014 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "server/config/Config.h"

class OnlySystemFilter : public InputFilter::Condition
{
public:
  Condition *clone() const override
  {
    return new OnlySystemFilter();
  }
  std::string format() const override
  {
    return "";
  }

  InputFilter::FilterStatus match(const Event &ev) override
  {
    return ev.getType() == EventTypes::System ? InputFilter::FilterStatus::Activate
                                              : InputFilter::FilterStatus::NoMatch;
  }
};

using namespace deskflow::server;

TEST(equalityCheck)
{
  Config a(nullptr);
  Config b(nullptr);
  CHECK(a.addComputer("computerA"));
  CHECK(a != b);

  CHECK(b.addComputer("computerB"));
  CHECK(a != b);

  CHECK(a.addComputer("computerB"));
  CHECK(a.addComputer("computerC"));
  CHECK(a.connect("computerA", Direction::Bottom, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  CHECK(a.connect("computerB", Direction::Left, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  CHECK(b.addComputer("computerA"));
  CHECK(b.addComputer("computerC"));
  CHECK(b.connect("computerA", Direction::Bottom, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  CHECK(b.connect("computerB", Direction::Left, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  CHECK(a.addOption("computerA", kOptionClipboardSharing, 1));
  CHECK(b.addOption("computerA", kOptionClipboardSharing, 1));
  CHECK(a.addOption(std::string(), kOptionClipboardSharing, 1));
  CHECK(b.addOption(std::string(), kOptionClipboardSharing, 1));

  a.getInputFilter()->addFilterRule(InputFilter::Rule{new OnlySystemFilter()});
  b.getInputFilter()->addFilterRule(InputFilter::Rule{new OnlySystemFilter()});
  CHECK(a.addAlias("computerA", "aliasA"));
  CHECK(b.addAlias("computerA", "aliasA"));
  /* TODO Fix linking to the proper libs
  NetworkAddress addr1("localhost", 8080);
  addr1.resolve();
  NetworkAddress addr2("localhost", 8080);
  addr2.resolve();
  a.setDeskflowAddress(addr1);
  b.setDeskflowAddress(addr2);
  */
  CHECK(a == b);
}

TEST(equalityCheck_diff_options)
{
  Config a(nullptr);
  Config b(nullptr);

  CHECK(a.addComputer("computerA"));
  CHECK(b.addComputer("computerA"));
  CHECK(a.addOption("computerA", kOptionClipboardSharing, 0));
  CHECK(b.addOption("computerA", kOptionClipboardSharing, 1));
  CHECK(a != b);
}

TEST(equalityCheck_diff_alias)
{
  Config a(nullptr);
  Config b(nullptr);

  CHECK(a.addComputer("computerA"));
  CHECK(b.addComputer("computerA"));
  CHECK(b.addAlias("computerA", "aliasA"));
  CHECK(a != b);

  CHECK(a.addAlias("computerA", "aliasA"));
  CHECK(b.addAlias("computerA", "aliasB"));
  CHECK(a != b);
}

TEST(equalityCheck_diff_filters)
{
  Config a(nullptr);
  Config b(nullptr);
  CHECK(a.addComputer("computerA"));
  CHECK(b.addComputer("computerA"));

  a.getInputFilter()->addFilterRule(InputFilter::Rule{new OnlySystemFilter()});
  CHECK(a != b);
}

// TODO FIX
/*
void equalityCheck_diff_address()
{
  Config a(nullptr);
  Config b(nullptr);
  CHECK(a.addComputer("computerA"));
  CHECK(b.addComputer("computerA"));
  a.setDeskflowAddress(NetworkAddress(8000));
  b.setDeskflowAddress(NetworkAddress(9000));
  CHECK(a != b);
}
*/

TEST(equalityCheck_diff_neighbours1)
{
  Config a(nullptr);
  Config b(nullptr);
  CHECK(a.addComputer("computerA"));
  CHECK(a.addComputer("computerB"));
  CHECK(a.connect("computerA", Direction::Bottom, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  CHECK(b.addComputer("computerA"));
  CHECK(b.addComputer("computerB"));
  CHECK(a != b);
  CHECK(b != a);
}

TEST(equalityCheck_diff_neighbours2)
{
  Config a(nullptr);
  Config b(nullptr);
  CHECK(a.addComputer("computerA"));
  CHECK(a.addComputer("computerB"));
  CHECK(a.connect("computerA", Direction::Bottom, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  CHECK(b.addComputer("computerA"));
  CHECK(b.addComputer("computerB"));
  CHECK(b.connect("computerA", Direction::Bottom, 0.0f, 0.25f, "computerB", 0.25f, 1.0f));
  CHECK(a != b);
}

TEST(equalityCheck_diff_neighbours3)
{
  Config a(nullptr);
  Config b(nullptr);
  CHECK(a.addComputer("computerA"));
  CHECK(a.addComputer("computerB"));
  CHECK(a.addComputer("computerC"));
  CHECK(a.connect("computerA", Direction::Bottom, 0.0f, 0.5f, "computerB", 0.5f, 1.0f));
  CHECK(b.addComputer("computerA"));
  CHECK(b.addComputer("computerB"));
  CHECK(b.addComputer("computerC"));
  CHECK(b.connect("computerA", Direction::Bottom, 0.0f, 0.5f, "computerC", 0.5f, 1.0f));
  CHECK(a != b);
}
