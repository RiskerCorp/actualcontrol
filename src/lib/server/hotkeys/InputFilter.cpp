/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2005 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "server/hotkeys/InputFilter.h"
#include "server/PrimaryClient.h"

#include <cstdint>

// -----------------------------------------------------------------------------
// Input Filter Class
// -----------------------------------------------------------------------------
InputFilter::InputFilter(IEventQueue *events) : m_events(events)
{
  // do nothing
}

InputFilter::InputFilter(const InputFilter &x) : m_ruleList(x.m_ruleList), m_events(x.m_events)
{
  setPrimaryClient(x.m_primaryClient);
}

InputFilter::~InputFilter()
{
  setPrimaryClient(nullptr);
}

InputFilter &InputFilter::operator=(const InputFilter &x)
{
  if (&x != this) {
    PrimaryClient *oldClient = m_primaryClient;
    setPrimaryClient(nullptr);

    m_ruleList = x.m_ruleList;

    setPrimaryClient(oldClient);
  }
  return *this;
}

void InputFilter::addFilterRule(const Rule &rule)
{
  m_ruleList.push_back(rule);
  if (m_primaryClient != nullptr) {
    m_ruleList.back().enable(m_primaryClient);
  }
}

InputFilter::Rule &InputFilter::getRule(uint32_t index)
{
  return m_ruleList[index];
}

void InputFilter::setPrimaryClient(PrimaryClient *client)
{
  if (m_primaryClient == client) {
    return;
  }

  using enum EventTypes;
  if (m_primaryClient != nullptr) {
    for (auto rule = m_ruleList.begin(); rule != m_ruleList.end(); ++rule) {
      rule->disable(m_primaryClient);
    }

    m_events->removeHandler(KeyStateKeyDown, m_primaryClient->getEventTarget());
    m_events->removeHandler(KeyStateKeyUp, m_primaryClient->getEventTarget());
    m_events->removeHandler(KeyStateKeyRepeat, m_primaryClient->getEventTarget());
    m_events->removeHandler(PrimaryComputerButtonDown, m_primaryClient->getEventTarget());
    m_events->removeHandler(PrimaryComputerButtonUp, m_primaryClient->getEventTarget());
    m_events->removeHandler(PrimaryComputerHotkeyDown, m_primaryClient->getEventTarget());
    m_events->removeHandler(PrimaryComputerHotkeyUp, m_primaryClient->getEventTarget());
    m_events->removeHandler(ServerConnected, m_primaryClient->getEventTarget());
  }

  m_primaryClient = client;

  if (m_primaryClient != nullptr) {
    m_events->addHandler(KeyStateKeyDown, m_primaryClient->getEventTarget(), [this](const auto &e) { handleEvent(e); });
    m_events->addHandler(KeyStateKeyUp, m_primaryClient->getEventTarget(), [this](const auto &e) { handleEvent(e); });
    m_events->addHandler(KeyStateKeyRepeat, m_primaryClient->getEventTarget(), [this](const auto &e) {
      handleEvent(e);
    });
    m_events->addHandler(PrimaryComputerButtonDown, m_primaryClient->getEventTarget(), [this](const auto &e) {
      handleEvent(e);
    });
    m_events->addHandler(PrimaryComputerButtonUp, m_primaryClient->getEventTarget(), [this](const auto &e) {
      handleEvent(e);
    });
    m_events->addHandler(PrimaryComputerHotkeyDown, m_primaryClient->getEventTarget(), [this](const auto &e) {
      handleEvent(e);
    });
    m_events->addHandler(PrimaryComputerHotkeyUp, m_primaryClient->getEventTarget(), [this](const auto &e) {
      handleEvent(e);
    });
    m_events->addHandler(ServerConnected, m_primaryClient->getEventTarget(), [this](const auto &e) { handleEvent(e); });

    for (auto rule = m_ruleList.begin(); rule != m_ruleList.end(); ++rule) {
      rule->enable(m_primaryClient);
    }
  }
}

std::string InputFilter::format(const std::string_view &linePrefix) const
{
  std::string s;
  for (auto i = m_ruleList.begin(); i != m_ruleList.end(); ++i) {
    s += linePrefix;
    s += i->format();
    s += "\n";
  }
  return s;
}

uint32_t InputFilter::getNumRules() const
{
  return static_cast<uint32_t>(m_ruleList.size());
}

bool InputFilter::operator==(const InputFilter &x) const
{
  // if there are different numbers of rules then we can't be equal
  if (m_ruleList.size() != x.m_ruleList.size()) {
    return false;
  }

  // compare rule lists.  the easiest way to do that is to format each
  // rule into a string, sort the strings, then compare the results.
  std::vector<std::string> aList;
  std::vector<std::string> bList;
  for (auto i = m_ruleList.begin(); i != m_ruleList.end(); ++i) {
    aList.push_back(i->format());
  }
  for (auto i = x.m_ruleList.begin(); i != x.m_ruleList.end(); ++i) {
    bList.push_back(i->format());
  }
  std::ranges::partial_sort(aList, aList.end());
  std::ranges::partial_sort(bList, bList.end());
  return (aList == bList);
}

void InputFilter::handleEvent(const Event &event)
{
  // copy event and adjust target
  Event myEvent(
      event.getType(), this, event.getData(),
      event.getFlags() | Event::EventFlags::DontFreeData | Event::EventFlags::DeliverImmediately
  );

  // let each rule try to match the event until one does
  for (auto rule = m_ruleList.begin(); rule != m_ruleList.end(); ++rule) {
    if (rule->handleEvent(myEvent)) {
      // handled
      return;
    }
  }

  // not handled so pass through
  m_events->addEvent(std::move(myEvent));
}
