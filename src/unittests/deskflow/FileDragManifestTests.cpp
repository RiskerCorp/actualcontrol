/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#include "FileDragManifestTests.h"

#include "FileDragHelpers.h"
#include "deskflow/AppUtil.h"

#include <QStandardPaths>

namespace {

class TestAppUtil : public AppUtil
{
public:
  int run() override
  {
    return 0;
  }
  std::vector<std::string> getKeyboardLayoutList() override
  {
    return {"en"};
  }
  std::string getCurrentLanguageCode() override
  {
    return "en";
  }
};

} // namespace

void FileDragManifestTests::initTestCase()
{
  static TestAppUtil appUtil;
  QStandardPaths::setTestModeEnabled(true);
  QVERIFY(m_tmp.isValid());
}

void FileDragManifestTests::manifestRoundTrip()
{
  Manifest m;
  m.entries = {
      file("a.txt", 12), dir("Photos été"), file("Photos été/big.mov", 5'000'000'000ULL), dir("Photos été/empty"),
      file("empty", 0)
  };
  const auto parsed = Manifest::parse(m.serialize());
  QVERIFY(parsed.has_value());
  QCOMPARE(parsed->entries.size(), size_t(5));
  QCOMPARE(parsed->entries[2].path, std::string("Photos été/big.mov"));
  QCOMPARE(parsed->entries[2].size, 5'000'000'000ULL);
  QVERIFY(parsed->entries[3].isDirectory());
  QCOMPARE(parsed->totalSize(), 5'000'000'012ULL);
  QCOMPARE(parsed->fileCount(), size_t(3));
}

void FileDragManifestTests::manifestRejectsUnsafePaths()
{
  for (const char *bad : {"", ".", "..", "../etc/passwd", "a/../b", "a//b", "/abs", "a/", "a\\b", "x:y"}) {
    Manifest m;
    m.entries = {dir("a"), file(bad, 1)};
    QVERIFY2(!Manifest::parse(m.serialize()).has_value(), bad);
  }
  QVERIFY(!isSafeFileName(std::string(256, 'a')));
  QVERIFY(isSafeFileName(std::string(255, 'a')));
  QVERIFY(!isSafeFileName(std::string("a\0b", 3)));

  std::string deep = "d";
  for (uint32_t i = 1; i < kMaxDepth + 1; ++i)
    deep += "/d";
  QVERIFY(!isSafeRelativePath(deep));

  Manifest dup;
  dup.entries = {file("a", 1), file("a", 1)};
  QVERIFY(!Manifest::parse(dup.serialize()).has_value());

  Manifest sizedDir;
  sizedDir.entries = {{"a", 3, EntryType::Directory}};
  QVERIFY(!Manifest::parse(sizedDir.serialize()).has_value());
}

void FileDragManifestTests::manifestRejectsChildBeforeParent()
{
  Manifest m;
  m.entries = {file("Photos/a.jpg", 1), dir("Photos")};
  QVERIFY(!Manifest::parse(m.serialize()).has_value());

  Manifest fileParent;
  fileParent.entries = {file("Photos", 1), file("Photos/a.jpg", 1)};
  QVERIFY(!Manifest::parse(fileParent.serialize()).has_value());
}

void FileDragManifestTests::manifestRejectsTruncatedOrOldData()
{
  Manifest m;
  m.entries = {file("a.txt", 12)};
  const std::string data = m.serialize();
  QVERIFY(!Manifest::parse(data.substr(0, data.size() - 1)).has_value());
  QVERIFY(!Manifest::parse(data + "x").has_value());

  // version 1 layout (count, size, name) is refused
  std::string v1("\0\0\0\x01", 4);
  v1 += std::string("\0\0\0\0\0\0\0\x0c", 8) + std::string("\0\0\0\x05", 4) + "a.txt";
  QVERIFY(!Manifest::parse(v1).has_value());
}

void FileDragManifestTests::manifestItems()
{
  Manifest m;
  m.entries = {file("a.txt", 1), dir("F"), file("F/x", 1), dir("F/G"), file("F/G/y", 1), file("b.txt", 1)};
  QCOMPARE(m.items(), (std::vector<size_t>{0, 1, 5}));
  QCOMPARE(m.itemOfEntry(), (std::vector<size_t>{0, 1, 1, 1, 1, 2}));
}

void FileDragManifestTests::manifestKeepsModesAndSymlinks()
{
  Manifest m;
  m.entries = {
      dir("A.app"), dir("A.app/Contents"), dir("A.app/Contents/MacOS"), file("A.app/Contents/MacOS/A", 4),
      link("A.app/Contents/Current", "MacOS")
  };
  m.entries[3].mode = 0755;
  const auto parsed = Manifest::parse(m.serialize());
  QVERIFY(parsed.has_value());
  QCOMPARE(parsed->entries[3].mode, uint16_t(0755));
  QVERIFY(parsed->entries[4].isSymlink());
  QCOMPARE(parsed->entries[4].target, std::string("MacOS"));
  QCOMPARE(parsed->fileCount(), size_t(1));
  QCOMPARE(parsed->totalSize(), uint64_t(4));
}

void FileDragManifestTests::manifestRejectsUnsafeLinkTargets()
{
  QVERIFY(isSafeLinkTarget("F/G/l", "../x"));
  QVERIFY(isSafeLinkTarget("F/G/l", "Versions/Current/x"));
  QVERIFY(isSafeLinkTarget("F/l", "."));
  for (const char *bad : {"", "/etc/passwd", "..", "../x", "a/../..", "a/..", "x/../../y"}) {
    QVERIFY2(!isSafeLinkTarget("F/l", bad), bad);
    Manifest m;
    m.entries = {dir("F"), link("F/l", bad)};
    QVERIFY2(!Manifest::parse(m.serialize()).has_value(), bad);
  }
  QVERIFY(!isSafeLinkTarget("F/G/l", "../../x"));

  // a dragged item cannot be a symlink, and a symlink is not a parent
  Manifest top;
  top.entries = {link("l", "x")};
  QVERIFY(!Manifest::parse(top.serialize()).has_value());
  Manifest parent;
  parent.entries = {dir("F"), dir("F/d"), link("F/l", "d"), file("F/l/x", 1)};
  QVERIFY(!Manifest::parse(parent.serialize()).has_value());
}

void FileDragManifestTests::manifestAcceptsVersion2()
{
  // DFM2: u8 type, u64 size, u32 path length, path
  std::string v2("DFM2", 4);
  v2 += std::string("\0\0\0\x01", 4);
  v2 += std::string("\0", 1) + std::string("\0\0\0\0\0\0\0\x0c", 8) + std::string("\0\0\0\x05", 4) + "a.txt";
  const auto parsed = Manifest::parse(v2);
  QVERIFY(parsed.has_value());
  QCOMPARE(parsed->entries[0].path, std::string("a.txt"));
  QCOMPARE(parsed->entries[0].size, uint64_t(12));
  QCOMPARE(parsed->entries[0].mode, uint16_t(0));
}

void FileDragManifestTests::buildManifestWalksFolders()
{
  const fs::path root = fs::path(m_tmp.path().toStdString()) / "walk";
  writeFile(root / "Album" / "b.jpg", "bb");
  writeFile(root / "Album" / "a.jpg", "a");
  writeFile(root / "Album" / "Sub" / "c.txt", "ccc");
  fs::create_directories(root / "Album" / "Empty");
  fs::create_symlink(root / "Album" / "a.jpg", root / "Album" / "link.jpg"); // absolute: skipped
  fs::create_symlink("../../outside", root / "Album" / "Sub" / "escape");    // leaves the item: skipped
  fs::create_symlink("a.jpg", root / "Album" / "rel.jpg");                   // kept
  const auto single = writeFile(root / "single.txt", "single");

  std::vector<std::string> sources;
  const auto m = buildManifest({(root / "Album").string(), single.string()}, sources);
  QCOMPARE(
      paths(m), (std::vector<std::string>{
                    "Album", "Album/Empty", "Album/Sub", "Album/a.jpg", "Album/b.jpg", "Album/rel.jpg",
                    "Album/Sub/c.txt", "single.txt"
                })
  );
  QVERIFY(m.entries[5].isSymlink());
  QCOMPARE(m.entries[5].target, std::string("a.jpg"));
  QCOMPARE(m.totalSize(), uint64_t(1 + 2 + 3 + 6));
  QCOMPARE(sources.size(), m.entries.size());
  QCOMPARE(sources[6], (root / "Album" / "Sub" / "c.txt").string());
  QVERIFY(Manifest::parse(m.serialize()).has_value()); // what we send is accepted
}

void FileDragManifestTests::buildManifestRenamesClashingItems()
{
  const fs::path root = fs::path(m_tmp.path().toStdString()) / "clash";
  const auto a = writeFile(root / "one" / "report.pdf", "1");
  const auto b = writeFile(root / "two" / "report.pdf", "2");
  const auto c = writeFile(root / "three" / "report.pdf", "3");
  std::vector<std::string> sources;
  const auto m = buildManifest({a.string(), b.string(), c.string()}, sources);
  QCOMPARE(paths(m), (std::vector<std::string>{"report.pdf", "report 2.pdf", "report 3.pdf"}));
}

void FileDragManifestTests::manifestAssemblerJoinsParts()
{
  using namespace deskflow::filedrag;
  ManifestAssembler parts;
  // a manifest sent whole
  QCOMPARE(parts.finish(1, "whole"), std::string("whole"));
  // in parts
  QVERIFY(parts.addPart(2, "ab"));
  QVERIFY(parts.addPart(2, "cd"));
  QCOMPARE(parts.finish(2, "ef"), std::string("abcdef"));
  // nothing left over for the next one
  QCOMPARE(parts.finish(3, "gh"), std::string("gh"));
  // parts of an abandoned transfer don't leak into the next one
  QVERIFY(parts.addPart(4, "stale"));
  QVERIFY(parts.addPart(5, "fresh-"));
  QCOMPARE(parts.finish(5, "end"), std::string("fresh-end"));
  QVERIFY(parts.addPart(6, "stale"));
  QCOMPARE(parts.finish(7, "other"), std::string("other"));
}

void FileDragManifestTests::manifestAssemblerDropsOversized()
{
  using namespace deskflow::filedrag;
  ManifestAssembler parts;
  const std::string big(kMaxManifestSize / 2 + 1, 'x');
  QVERIFY(parts.addPart(1, big));
  QVERIFY(!parts.addPart(1, big));
  QVERIFY(!parts.addPart(1, "more"));
  // empty: fails to parse, so the drag is refused instead of truncated
  QVERIFY(parts.finish(1, "end").empty());
  QVERIFY(!Manifest::parse(""));
  // and the next transfer starts clean
  QCOMPARE(parts.finish(2, "next"), std::string("next"));
}

QTEST_MAIN(FileDragManifestTests)
