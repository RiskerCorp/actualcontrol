/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */
#include "../Test.h"
#include "base/Log.h"

#include "deskflow/keyboard/KeyMap.h"

using namespace deskflow;
using KeyItemList = KeyMap::KeyItemList;
using KeyEntryList = std::vector<KeyItemList>;

namespace deskflow {

//! A friend of KeyMap
class KeyMapTests
{
public:
  static int findBestKey(const KeyMap &keyMap, const KeyEntryList &entryList, KeyModifierMask desiredState)
  {
    return keyMap.findBestKey(entryList, desiredState);
  }
};

} // namespace deskflow

namespace {

Log s_log;

} // namespace

TEST(findBestKey_requiredDown_matchExactFirstItem)
{
  KeyMap keyMap;
  KeyEntryList entryList;
  KeyItemList itemList;
  KeyMap::KeyItem item;
  item.m_required = KeyModifierShift;
  item.m_sensitive = KeyModifierShift;
  KeyModifierMask desiredState = KeyModifierShift;
  itemList.push_back(item);
  entryList.push_back(itemList);

  CHECK_EQUAL(KeyMapTests::findBestKey(keyMap, entryList, desiredState), 0);
}

TEST(findBestKey_requiredAndExtraSensitiveDown_matchExactFirstItem)
{
  KeyMap keyMap;
  KeyEntryList entryList;
  KeyItemList itemList;
  KeyMap::KeyItem item;
  item.m_required = KeyModifierShift;
  item.m_sensitive = KeyModifierShift | KeyModifierAlt;
  KeyModifierMask desiredState = KeyModifierShift;
  itemList.push_back(item);
  entryList.push_back(itemList);

  CHECK_EQUAL(KeyMapTests::findBestKey(keyMap, entryList, desiredState), 0);
}

TEST(findBestKey_requiredAndExtraSensitiveDown_matchExactSecondItem)
{
  KeyMap keyMap;
  KeyEntryList entryList;
  KeyItemList itemList1;
  KeyMap::KeyItem item1;
  item1.m_required = KeyModifierAlt;
  item1.m_sensitive = KeyModifierShift | KeyModifierAlt;
  KeyMap::KeyItemList itemList2;
  KeyMap::KeyItem item2;
  item2.m_required = KeyModifierShift;
  item2.m_sensitive = KeyModifierShift | KeyModifierAlt;
  KeyModifierMask desiredState = KeyModifierShift;
  itemList1.push_back(item1);
  itemList2.push_back(item2);
  entryList.push_back(itemList1);
  entryList.push_back(itemList2);
  CHECK_EQUAL(KeyMapTests::findBestKey(keyMap, entryList, desiredState), 1);
}

TEST(findBestKey_extraSensitiveDown_matchExactSecondItem)
{
  KeyMap keyMap;
  KeyEntryList entryList;
  KeyItemList itemList1;
  KeyMap::KeyItem item1;
  item1.m_required = 0;
  item1.m_sensitive = KeyModifierAlt;
  KeyMap::KeyItemList itemList2;
  KeyMap::KeyItem item2;
  item2.m_required = 0;
  item2.m_sensitive = KeyModifierShift;
  KeyModifierMask desiredState = KeyModifierAlt;
  itemList1.push_back(item1);
  itemList2.push_back(item2);
  entryList.push_back(itemList1);
  entryList.push_back(itemList2);

  CHECK_EQUAL(KeyMapTests::findBestKey(keyMap, entryList, desiredState), 1);
}

TEST(findBestKey_noRequiredDown_matchOneRequiredChangeItem)
{
  KeyMap keyMap;
  KeyEntryList entryList;
  KeyItemList itemList1;
  KeyMap::KeyItem item1;
  item1.m_required = KeyModifierShift | KeyModifierAlt;
  item1.m_sensitive = KeyModifierShift | KeyModifierAlt;
  KeyMap::KeyItemList itemList2;
  KeyMap::KeyItem item2;
  item2.m_required = KeyModifierShift;
  item2.m_sensitive = KeyModifierShift | KeyModifierAlt;
  KeyModifierMask desiredState = 0;
  itemList1.push_back(item1);
  itemList2.push_back(item2);
  entryList.push_back(itemList1);
  entryList.push_back(itemList2);

  CHECK_EQUAL(KeyMapTests::findBestKey(keyMap, entryList, desiredState), 1);
}

TEST(findBestKey_onlyOneRequiredDown_matchTwoRequiredChangesItem)
{
  KeyMap keyMap;
  KeyEntryList entryList;
  KeyItemList itemList1;
  KeyMap::KeyItem item1;
  item1.m_required = KeyModifierShift | KeyModifierAlt | KeyModifierControl;
  item1.m_sensitive = KeyModifierShift | KeyModifierAlt | KeyModifierControl;
  KeyItemList itemList2;
  KeyMap::KeyItem item2;
  item2.m_required = KeyModifierShift | KeyModifierAlt;
  item2.m_sensitive = KeyModifierShift | KeyModifierAlt | KeyModifierControl;
  KeyModifierMask desiredState = 0;
  itemList1.push_back(item1);
  itemList2.push_back(item2);
  entryList.push_back(itemList1);
  entryList.push_back(itemList2);

  CHECK_EQUAL(KeyMapTests::findBestKey(keyMap, entryList, desiredState), 1);
}

TEST(findBestKey_noRequiredDown_cannotMatch)
{
  KeyMap keyMap;
  KeyEntryList entryList;
  KeyItemList itemList;
  KeyMap::KeyItem item;
  item.m_required = 0xffffffff;
  item.m_sensitive = 0xffffffff;
  KeyModifierMask desiredState = 0;
  itemList.push_back(item);
  entryList.push_back(itemList);

  CHECK_EQUAL(KeyMapTests::findBestKey(keyMap, entryList, desiredState), -1);
}

TEST(isCommand)
{
  KeyMap keyMap;
  KeyModifierMask mask = KeyModifierShift;
  CHECK(!keyMap.isCommand(mask));

  mask = KeyModifierControl;
  CHECK(keyMap.isCommand(mask));

  mask = KeyModifierAlt;
  CHECK(keyMap.isCommand(mask));

  mask = KeyModifierAltGr;
  CHECK(keyMap.isCommand(mask));

  mask = KeyModifierMeta;
  CHECK(keyMap.isCommand(mask));

  mask = KeyModifierSuper;
  CHECK(keyMap.isCommand(mask));
}

TEST(mapkey)
{
  KeyMap keyMap{};
  KeyMap::Keystroke stroke('A', true, false, 1);
  KeyMap::KeyItem keyItem;
  keyItem.m_button = 'A';
  keyItem.m_group = 1;
  keyItem.m_id = 'A';
  keyMap.addKeyEntry(keyItem);
  keyMap.finish();
  KeyMap::Keystrokes strokes{stroke};
  KeyMap::ModifierToKeys activeModifiers{};
  KeyModifierMask currentState{};
  KeyModifierMask desiredMask{};
  auto result = keyMap.mapKey(strokes, kKeySetModifiers, 1, activeModifiers, currentState, desiredMask, false, "en");
  CHECK(result != nullptr);
  desiredMask = KeyModifierControl;
  result = keyMap.mapKey(strokes, kKeySetModifiers, 1, activeModifiers, currentState, desiredMask, false, "en");
  CHECK(result == nullptr);
}

TEST(parseModifiers_plusKey_keepsPlusAsKey)
{
  std::string keystroke = "Control+Shift++";
  KeyModifierMask mask = 0;

  CHECK(KeyMap::parseModifiers(keystroke, mask));
  CHECK_EQUAL(mask, static_cast<KeyModifierMask>(KeyModifierControl | KeyModifierShift));
  CHECK_EQUAL(keystroke, std::string("+"));
}

TEST(parseKey_plusSymbol_parsesAsAsciiKey)
{
  KeyID key = kKeyNone;

  CHECK(KeyMap::parseKey("+", key));
  CHECK_EQUAL(key, static_cast<KeyID>('+'));
}
