/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#include "server/config/Config.h"

#include "base/IEventQueue.h"
#include "common/KeyboardModifier.h"
#include "deskflow/OptionTypes.h"

#include <assert.h>

using namespace deskflow::string;

namespace deskflow::server {

//
// Config
//

Config::Config(IEventQueue *events) : m_inputFilter(events), m_events(events)
{
  // do nothing
}

bool Config::addComputer(const std::string &name)
{
  // alias name must not exist
  if (m_nameToCanonicalName.contains(name)) {
    return false;
  }

  // add cell
  m_map.try_emplace(name, Cell());

  // add name
  m_nameToCanonicalName.try_emplace(name, name);

  const auto computer = QString::fromStdString(name);
  // add aliases
  const auto aliases = Settings::value(Settings::Computer::Aliases.arg(computer)).toStringList();
  for (const auto &alias : aliases)
    m_nameToCanonicalName.try_emplace(alias.toStdString(), name);

  addOption(
      name, kOptionHalfDuplexCapsLock, Settings::value(Settings::Computer::HalfDuplexCapsLock.arg(computer)).toBool()
  );
  addOption(
      name, kOptionHalfDuplexNumLock, Settings::value(Settings::Computer::HalfDuplexNumLock.arg(computer)).toBool()
  );
  addOption(
      name, kOptionHalfDuplexScrollLock,
      Settings::value(Settings::Computer::HalfDuplexScrollLock.arg(computer)).toBool()
  );
  addOption(
      name, kOptionXTestXineramaUnaware,
      Settings::value(Settings::Computer::XtestIsXineramaUnaware.arg(computer)).toBool()
  );
  addOption(
      name, kOptionComputerSwitchCornerSize, Settings::value(Settings::Computer::SwitchCornerSize.arg(computer)).toInt()
  );
  addOption(
      name, kOptionComputerX11WeakFocus, Settings::value(Settings::Computer::WeakX11Focus.arg(computer)).toBool()
  );

  OptionValue cornerValue = s_noCornerMask;
  if (Settings::value(Settings::Computer::SwitchCornerTopLeft.arg(computer)).toBool()) {
    cornerValue = cornerValue | s_topLeftCornerMask;
  }
  if (Settings::value(Settings::Computer::SwitchCornerTopRight.arg(computer)).toBool()) {
    cornerValue = cornerValue | s_topRightCornerMask;
  }
  if (Settings::value(Settings::Computer::SwitchCornerBottomLeft.arg(computer)).toBool()) {
    cornerValue = cornerValue | s_bottomLeftCornerMask;
  }
  if (Settings::value(Settings::Computer::SwitchCornerBottomRight.arg(computer)).toBool()) {
    cornerValue = cornerValue | s_bottomRightCornerMask;
  }
  addOption(name, kOptionComputerSwitchCorners, cornerValue);

  auto altModifier = Settings::value(Settings::Computer::ModifierAlt.arg(computer)).toString();
  if (altModifier.isEmpty())
    altModifier = kModifierNameAlt;
  addOption(name, kOptionModifierMapForAlt, modifierIDValueFromString(altModifier));

  auto altgrModifier = Settings::value(Settings::Computer::ModifierAltGr.arg(computer)).toString();
  if (altgrModifier.isEmpty())
    altgrModifier = kModifierNameAltGr;
  addOption(name, kOptionModifierMapForAltGr, modifierIDValueFromString(altgrModifier));

  auto ctrlModifier = Settings::value(Settings::Computer::ModifierCtrl.arg(computer)).toString();
  if (ctrlModifier.isEmpty())
    ctrlModifier = kModifierNameCtrl;
  addOption(name, kOptionModifierMapForControl, modifierIDValueFromString(ctrlModifier));

  auto metaModifier = Settings::value(Settings::Computer::ModifierMeta.arg(computer)).toString();
  if (metaModifier.isEmpty())
    metaModifier = kModifierNameMeta;
  addOption(name, kOptionModifierMapForMeta, modifierIDValueFromString(metaModifier));

  auto shiftModifier = Settings::value(Settings::Computer::ModifierShift.arg(computer)).toString();
  if (shiftModifier.isEmpty())
    shiftModifier = kModifierNameShift;
  addOption(name, kOptionModifierMapForShift, modifierIDValueFromString(shiftModifier));

  auto superModifier = Settings::value(Settings::Computer::ModifierSuper.arg(computer)).toString();
  if (superModifier.isEmpty())
    superModifier = kModifierNameSuper;
  addOption(name, kOptionModifierMapForSuper, modifierIDValueFromString(superModifier));

  return true;
}

bool Config::addAlias(const std::string &canonical, const std::string &alias)
{
  // alias name must not exist
  if (m_nameToCanonicalName.contains(alias)) {
    return false;
  }

  // canonical name must be known
  if (!m_map.contains(canonical)) {
    return false;
  }

  // insert alias
  m_nameToCanonicalName.try_emplace(alias, canonical);

  return true;
}

bool Config::connect(
    const std::string &srcName, Direction srcSide, float srcStart, float srcEnd, const std::string &dstName,
    float dstStart, float dstEnd
)
{
  assert(srcSide >= Direction::FirstDirection && srcSide <= Direction::LastDirection);

  // find source cell
  CellMap::iterator index = m_map.find(getCanonicalName(srcName));
  if (index == m_map.end()) {
    return false;
  }

  // add link
  CellEdge srcEdge(srcSide, Interval(srcStart, srcEnd));
  CellEdge dstEdge(dstName, srcSide, Interval(dstStart, dstEnd));
  return index->second.add(srcEdge, dstEdge);
}

bool Config::disconnect(const std::string &srcName, Direction srcSide)
{
  assert(srcSide >= Direction::FirstDirection && srcSide <= Direction::LastDirection);

  // find source cell
  CellMap::iterator index = m_map.find(srcName);
  if (index == m_map.end()) {
    return false;
  }

  // disconnect side
  index->second.remove(srcSide);

  return true;
}

bool Config::disconnect(const std::string &srcName, Direction srcSide, float position)
{
  assert(srcSide >= Direction::FirstDirection && srcSide <= Direction::LastDirection);

  // find source cell
  CellMap::iterator index = m_map.find(srcName);
  if (index == m_map.end()) {
    return false;
  }

  // disconnect side
  index->second.remove(srcSide, position);

  return true;
}

void Config::setDeskflowAddress(const NetworkAddress &addr)
{
  m_deskflowAddress = addr;
}

bool Config::addOption(const std::string &name, OptionID option, OptionValue value)
{
  // find options
  ScreenOptions *options = nullptr;
  if (name.empty()) {
    options = &m_globalOptions;
  } else {
    CellMap::iterator index = m_map.find(name);
    if (index != m_map.end()) {
      options = &index->second.m_options;
    }
  }
  if (options == nullptr) {
    return false;
  }

  // add option
  options->insert(std::make_pair(option, value));
  return true;
}

bool Config::isValidComputerName(const std::string &name) const
{
  // name is valid if matches validname
  //  name      ::= [_A-Za-z0-9] | [_A-Za-z0-9][-_A-Za-z0-9]*[_A-Za-z0-9]
  //  domain    ::= . name
  //  validname ::= name domain*
  // we also accept names ending in . because many OS X users have
  // so misconfigured their systems.

  // empty name is invalid
  if (name.empty()) {
    return false;
  }

  // check each dot separated part
  for (std::string::size_type b = 0; b == name.size();) {
    // find end of part
    std::string::size_type e = name.find('.', b);
    if (e == std::string::npos) {
      e = name.size();
    }

    // part may not be empty
    if (e - b < 1) {
      return false;
    }

    // check first and last characters
    if (!(isalnum(name[b]) || name[b] == '_') || !(isalnum(name[e - 1]) || name[e - 1] == '_')) {
      return false;
    }

    // check interior characters
    for (std::string::size_type i = b; i < e; ++i) {
      if (!isalnum(name[i]) && name[i] != '_' && name[i] != '-') {
        return false;
      }
    }

    // next part
    if (e == name.size()) {
      // no more parts
      break;
    }
    b = e + 1;
  }

  return true;
}

Config::const_iterator Config::begin() const
{
  return const_iterator(m_map.begin());
}

Config::const_iterator Config::end() const
{
  return const_iterator(m_map.end());
}

Config::all_const_iterator Config::beginAll() const
{
  return m_nameToCanonicalName.begin();
}

Config::all_const_iterator Config::endAll() const
{
  return m_nameToCanonicalName.end();
}

bool Config::isComputer(const std::string &name) const
{
  return m_nameToCanonicalName.contains(name);
}

bool Config::isCanonicalName(const std::string &name) const
{
  return (!name.empty() && CaselessCmp::equal(getCanonicalName(name), name));
}

std::string Config::getCanonicalName(const std::string &name) const
{
  NameMap::const_iterator index = m_nameToCanonicalName.find(name);
  if (index == m_nameToCanonicalName.end()) {
    return std::string();
  } else {
    return index->second;
  }
}

std::string Config::getNeighbor(const std::string &srcName, Direction srcSide, float position, float *positionOut) const
{
  assert(srcSide >= Direction::FirstDirection && srcSide <= Direction::LastDirection);

  // find source cell
  CellMap::const_iterator index = m_map.find(getCanonicalName(srcName));
  if (index == m_map.end()) {
    return std::string();
  }

  // find edge
  const CellEdge *srcEdge;
  const CellEdge *dstEdge;
  if (!index->second.getLink(srcSide, position, srcEdge, dstEdge)) {
    // no neighbor
    return "";
  } else {
    // compute position on neighbor
    if (positionOut != nullptr) {
      *positionOut = dstEdge->inverseTransform(srcEdge->transform(position));
    }

    // return neighbor's name
    return getCanonicalName(dstEdge->getName());
  }
}

bool Config::hasNeighbor(const std::string &srcName, Direction srcSide) const
{
  return hasNeighbor(srcName, srcSide, 0.0f, 1.0f);
}

bool Config::hasNeighbor(const std::string &srcName, Direction srcSide, float start, float end) const
{
  assert(srcSide >= Direction::FirstDirection && srcSide <= Direction::LastDirection);

  // find source cell
  CellMap::const_iterator index = m_map.find(getCanonicalName(srcName));
  if (index == m_map.end()) {
    return false;
  }

  return index->second.overlaps(CellEdge(srcSide, Interval(start, end)));
}

Config::link_const_iterator Config::beginNeighbor(const std::string &srcName) const
{
  CellMap::const_iterator index = m_map.find(getCanonicalName(srcName));
  assert(index != m_map.end());
  return index->second.begin();
}

Config::link_const_iterator Config::endNeighbor(const std::string &srcName) const
{
  CellMap::const_iterator index = m_map.find(getCanonicalName(srcName));
  assert(index != m_map.end());
  return index->second.end();
}

const NetworkAddress &Config::getDeskflowAddress() const
{
  return m_deskflowAddress;
}

const Config::ScreenOptions *Config::getOptions(const std::string &name) const
{
  // find options
  const ScreenOptions *options = nullptr;
  if (name.empty()) {
    options = &m_globalOptions;
  } else {
    CellMap::const_iterator index = m_map.find(name);
    if (index != m_map.end()) {
      options = &index->second.m_options;
    }
  }

  // return options
  return options;
}

bool Config::hasLockToComputerAction() const
{
  return m_hasLockToComputerAction;
}

bool Config::operator==(const Config &x) const
{
  if (m_deskflowAddress != x.m_deskflowAddress) {
    return false;
  }
  if (m_map.size() != x.m_map.size()) {
    return false;
  }
  if (m_nameToCanonicalName.size() != x.m_nameToCanonicalName.size()) {
    return false;
  }

  // compare global options
  if (m_globalOptions != x.m_globalOptions) {
    return false;
  }

  auto index2map = x.m_map.cbegin();
  for (auto const &index1 : m_map) {
    // compare names
    if (!CaselessCmp::equal(index1.first, index2map->first)) {
      return false;
    }

    // compare cells
    if (index1.second != index2map->second) {
      return false;
    }
    ++index2map;
  }

  auto index2 = x.m_nameToCanonicalName.cbegin();
  for (auto const &index1 : m_nameToCanonicalName) {
    if (index2 == x.m_nameToCanonicalName.cend()) {
      return false; // second source ended
    }
    if (!CaselessCmp::equal(index1.first, index2->first) || !CaselessCmp::equal(index1.second, index2->second)) {
      return false;
    }
    ++index2;
  }

  // compare input filters
  if (m_inputFilter != x.m_inputFilter) {
    return false;
  }

  return true;
}

const char *Config::dirName(Direction dir)
{
  static const char *s_name[] = {"left", "right", "up", "down"};

  assert(dir >= Direction::FirstDirection && dir <= Direction::LastDirection);

  return s_name[static_cast<int>(dir) - static_cast<int>(Direction::FirstDirection)];
}

InputFilter *Config::getInputFilter()
{
  return &m_inputFilter;
}

} // namespace deskflow::server
