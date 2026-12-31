/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2005 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

// InputFilter: a rule, a condition with its actions

#include "base/Log.h"
#include "server/PrimaryClient.h"
#include "server/hotkeys/InputFilter.h"

//
// InputFilter::Rule
//

InputFilter::Rule::Rule(Condition *adoptedCondition) : m_condition(adoptedCondition)
{
  // do nothing
}

InputFilter::Rule::Rule(const Rule &rule)
{
  copy(rule);
}

InputFilter::Rule::~Rule()
{
  clear();
}

InputFilter::Rule &InputFilter::Rule::operator=(const Rule &rule)
{
  if (&rule != this) {
    copy(rule);
  }
  return *this;
}

void InputFilter::Rule::clear()
{
  delete m_condition;
  for (auto i = m_activateActions.begin(); i != m_activateActions.end(); ++i) {
    delete *i;
  }
  for (auto i = m_deactivateActions.begin(); i != m_deactivateActions.end(); ++i) {
    delete *i;
  }

  m_condition = nullptr;
  m_activateActions.clear();
  m_deactivateActions.clear();
}

void InputFilter::Rule::copy(const Rule &rule)
{
  clear();
  if (rule.m_condition != nullptr) {
    m_condition = rule.m_condition->clone();
  }
  for (auto i = rule.m_activateActions.begin(); i != rule.m_activateActions.end(); ++i) {
    m_activateActions.push_back((*i)->clone());
  }
  for (auto i = rule.m_deactivateActions.begin(); i != rule.m_deactivateActions.end(); ++i) {
    m_deactivateActions.push_back((*i)->clone());
  }
}

void InputFilter::Rule::adoptAction(Action *action, bool onActivation)
{
  if (action != nullptr) {
    if (onActivation) {
      m_activateActions.push_back(action);
    } else {
      m_deactivateActions.push_back(action);
    }
  }
}

void InputFilter::Rule::enable(PrimaryClient *primaryClient)
{
  if (m_condition != nullptr) {
    m_condition->enablePrimary(primaryClient);
  }
}

void InputFilter::Rule::disable(PrimaryClient *primaryClient)
{
  if (m_condition != nullptr) {
    m_condition->disablePrimary(primaryClient);
  }
}

bool InputFilter::Rule::handleEvent(const Event &event)
{
  // nullptr condition never matches
  if (m_condition == nullptr) {
    return false;
  }

  // match
  const ActionList *actions;
  switch (m_condition->match(event)) {
    using enum FilterStatus;
  default:
    // not handled
    return false;

  case Activate:
    actions = &m_activateActions;
    LOG_VERBOSE("activate actions");
    break;

  case Deactivate:
    actions = &m_deactivateActions;
    LOG_VERBOSE("deactivate actions");
    break;
  }

  // perform actions
  for (auto action : *actions) {
    LOG_VERBOSE("hotkey: %s", action->format().c_str());
    action->perform(event);
  }

  return true;
}

std::string InputFilter::Rule::format() const
{
  std::string s;
  if (m_condition != nullptr) {
    // condition
    s += m_condition->format();
    s += " = ";

    // activate actions
    auto i = m_activateActions.begin();
    if (i != m_activateActions.end()) {
      s += (*i)->format();
      while (++i != m_activateActions.end()) {
        s += ", ";
        s += (*i)->format();
      }
    }

    // deactivate actions
    if (!m_deactivateActions.empty()) {
      s += "; ";
      i = m_deactivateActions.begin();
      if (i != m_deactivateActions.end()) {
        s += (*i)->format();
        while (++i != m_deactivateActions.end()) {
          s += ", ";
          s += (*i)->format();
        }
      }
    }
  }
  return s;
}
