/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "base/Log.h"

#include "FileDragHelpers.h"
#include "MockEventQueue.h"
#include "deskflow/AppUtil.h"
#include "deskflow/Computer.h"
#include "deskflow/FileDragReceiver.h"
#include "deskflow/IPlatformComputer.h"
#include "io/IStream.h"
#include "server/ClientProxy1_10.h"
#include "server/PrimaryClient.h"
#include "server/core/Server.h"

// Drags between computers, before and while the files arrive

namespace {

Log s_log;
const test::TempFolder s_tmp;

} // namespace

namespace {

class TestDragComputer : public IPlatformComputer
{
public:
  explicit TestDragComputer(IEventQueue *events) : IPlatformComputer(events)
  {
  }
  std::vector<StagedItem> dragItems;
  uint32_t starts = 0, ready = 0, aborted = 0;
  uint64_t size = 0;
  uint32_t entries = 0;
  bool beginFileDrag(uint32_t, const std::vector<StagedItem> &items) override
  {
    dragItems = items;
    ++starts;
    return true;
  }
  void fileDragItemReady(uint32_t, uint32_t) override
  {
    ++ready;
  }
  void abortFileDrag(uint32_t) override
  {
    ++aborted;
  }
  void fileDragItemInfo(uint32_t, uint32_t, uint64_t bytes, uint32_t count) override
  {
    size = bytes;
    entries = count;
  }
  void *getEventTarget() const override
  {
    return const_cast<TestDragComputer *>(this);
  }
  bool getClipboard(ClipboardID id, IClipboard *) const override
  {
    return {};
  }
  void getShape(int32_t &x, int32_t &y, int32_t &width, int32_t &height) const override
  {
  }
  void getCursorPos(int32_t &x, int32_t &y) const override
  {
  }
  void reconfigure(uint32_t activeSides) override
  {
  }
  uint32_t activeSides() override
  {
    return {};
  }
  void warpCursor(int32_t x, int32_t y) override
  {
  }
  uint32_t registerHotKey(KeyID key, KeyModifierMask mask) override
  {
    return {};
  }
  void unregisterHotKey(uint32_t id) override
  {
  }
  void fakeInputBegin() override
  {
  }
  void fakeInputEnd() override
  {
  }
  int32_t getJumpZoneSize() const override
  {
    return {};
  }
  bool isAnyMouseButtonDown(uint32_t &buttonID) const override
  {
    return {};
  }
  void getCursorCenter(int32_t &x, int32_t &y) const override
  {
  }
  bool isOnDisplay(int32_t x, int32_t y) const override
  {
    return true;
  }
  void fakeMouseButton(ButtonID id, bool press) override
  {
  }
  void fakeMouseMove(int32_t x, int32_t y) override
  {
  }
  void fakeMouseRelativeMove(int32_t dx, int32_t dy) const override
  {
  }
  void fakeMouseWheel(ScrollDelta delta) const override
  {
  }
  void updateKeyMap() override
  {
  }
  void updateKeyState() override
  {
  }
  void setHalfDuplexMask(KeyModifierMask) override
  {
  }
  void fakeKeyDown(KeyID id, KeyModifierMask mask, KeyButton button, const std::string &lang) override
  {
  }
  bool fakeKeyRepeat(KeyID id, KeyModifierMask mask, int32_t count, KeyButton button, const std::string &lang) override
  {
    return {};
  }
  bool fakeKeyUp(KeyButton button) override
  {
    return {};
  }
  void fakeAllKeysUp() override
  {
  }
  bool fakeCtrlAltDel() override
  {
    return {};
  }
  bool fakeMediaKey(KeyID id) override
  {
    return {};
  }
  bool isKeyDown(KeyButton) const override
  {
    return {};
  }
  KeyModifierMask getActiveModifiers() const override
  {
    return {};
  }
  KeyModifierMask pollActiveModifiers() const override
  {
    return {};
  }
  int32_t pollActiveGroup() const override
  {
    return {};
  }
  void pollPressedKeys(KeyButtonSet &pressedKeys) const override
  {
  }
  void enable() override
  {
  }
  void disable() override
  {
  }
  void enter() override
  {
  }
  bool canLeave() override
  {
    return {};
  }
  void leave() override
  {
  }
  bool setClipboard(ClipboardID id, const IClipboard *) override
  {
    return {};
  }
  void checkClipboards() override
  {
  }
  void openScreensaver(bool notify) override
  {
  }
  void closeScreensaver() override
  {
  }
  void screensaver(bool activate) override
  {
  }
  void resetOptions() override
  {
  }
  void setOptions(const OptionsList &options) override
  {
  }
  void setSequenceNumber(uint32_t) override
  {
  }
  std::string getSecureInputApp() const override
  {
    return {};
  }
  bool isPrimary() const override
  {
    return {};
  }
  void handleSystemEvent(const Event &event) override
  {
  }
};

class DragEvents : public MockEventQueue
{
public:
  std::map<std::pair<EventTypes, void *>, EventHandler> handlers;
  void addHandler(EventTypes type, void *target, const EventHandler &handler) override
  {
    handlers[{type, target}] = handler;
  }
  void removeHandler(EventTypes type, void *target) override
  {
    handlers.erase({type, target});
  }
  bool dispatchEvent(const Event &event) override
  {
    const auto it = handlers.find({event.getType(), event.getTarget()});
    if (it == handlers.end())
      return false;
    const auto handler = it->second;
    handler(event);
    return true;
  }
};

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

class EdgeDragComputer : public TestDragComputer
{
public:
  using TestDragComputer::TestDragComputer;
  bool held = true;
  bool isPrimary() const override
  {
    return true;
  }
  bool canLeave() override
  {
    return true;
  }
  int32_t getJumpZoneSize() const override
  {
    return 1;
  }
  bool isAnyMouseButtonDown(uint32_t &button) const override
  {
    button = kButtonLeft;
    return held;
  }
  void getShape(int32_t &x, int32_t &y, int32_t &w, int32_t &h) const override
  {
    x = y = 0;
    w = h = 1000;
  }
  void getCursorPos(int32_t &x, int32_t &y) const override
  {
    x = y = 500;
  }
};

class DragStream : public deskflow::IStream
{
public:
  std::vector<std::string> codes;
  void write(const void *data, uint32_t size) override
  {
    if (size >= 4)
      codes.emplace_back(static_cast<const char *>(data), 4);
  }
  void close() override
  {
  }
  uint32_t read(void *, uint32_t) override
  {
    return 0;
  }
  void flush() override
  {
  }
  void shutdownInput() override
  {
  }
  void shutdownOutput() override
  {
  }
  void *getEventTarget() const override
  {
    return const_cast<DragStream *>(this);
  }
  bool isReady() const override
  {
    return false;
  }
  uint32_t getSize() const override
  {
    return 0;
  }
};

class EdgeDragClient : public ClientProxy1_10
{
public:
  using ClientProxy1_10::ClientProxy1_10;
  bool isDraggingFiles() const override
  {
    return true;
  }
  void getShape(int32_t &x, int32_t &y, int32_t &w, int32_t &h) const override
  {
    x = y = 0;
    w = h = 1000;
  }
  void getCursorPos(int32_t &x, int32_t &y) const override
  {
    x = y = 500;
  }
};

class DragRemote : public FileDragRemote
{
public:
  uint32_t acks = 0, cancels = 0;
  void sendFileDragAck(uint32_t, uint32_t chunks) override
  {
    acks = chunks;
  }
  void sendFileDragCancel(uint32_t, uint8_t) override
  {
    ++cancels;
  }
};

} // namespace

SETUP()
{
  static TestAppUtil appUtil;
}

TEST(previewCanBeDroppedBeforeManifest)
{
  DragEvents events;
  auto *platform = new TestDragComputer(&events);
  deskflow::Computer computer(platform, &events);
  FileDragReceiver receiver(&events, &computer, s_tmp / "Drops");
  DragRemote remote;
  Manifest preview{{dir("Album")}};
  Manifest full{{dir("Album"), file("Album/a.txt", 3)}};
  CHECK(receiver.begin(101, preview.serialize(), &remote, true));
  receiver.startDrag();
  CHECK_EQUAL(platform->starts, 1u);
  CHECK_EQUAL(platform->ready, 0u); // a preview must never deliver an empty folder
  events.dispatchEvent(Event(EventTypes::FileDragEnded, computer.getEventTarget(), new FileDragEndedInfo(101, true)));
  CHECK(!receiver.abortUndropped()); // accepted drop survives moving away
  CHECK(receiver.completeManifest(101, full.serialize(), &remote));
  CHECK_EQUAL(platform->starts, 1u); // keep the existing promises, even after mouse-up
  CHECK_EQUAL(platform->size, uint64_t(3));
  CHECK_EQUAL(platform->entries, 2u);
  CHECK_EQUAL(platform->ready, 0u);
  receiver.data(101, 1, "abc");
  receiver.fileEnd(101, 1);
  CHECK_EQUAL(platform->ready, 1u);
  CHECK_EQUAL(remote.acks, 1u);
  CHECK_EQUAL(remote.cancels, 0u);
  CHECK_EQUAL(readFile(platform->dragItems.front().path + "/a.txt"), std::string("abc"));
}

TEST(cancelledPreviewStaysCancelled)
{
  DragEvents events;
  auto *platform = new TestDragComputer(&events);
  deskflow::Computer computer(platform, &events);
  FileDragReceiver receiver(&events, &computer, s_tmp / "Drops");
  DragRemote remote;
  Manifest preview{{dir("Album")}};
  CHECK(receiver.begin(102, preview.serialize(), &remote, true));
  receiver.startDrag();
  CHECK(receiver.abortUndropped());
  CHECK_EQUAL(receiver.transfers(), size_t(0));
  CHECK(!receiver.completeManifest(102, preview.serialize(), &remote));
  CHECK_EQUAL(platform->starts, 1u);
  CHECK_EQUAL(platform->ready, 0u);
  CHECK_EQUAL(platform->aborted, 1u);
  CHECK_EQUAL(receiver.transfers(), size_t(0));
}

TEST(previewRejectsChangedItems)
{
  DragEvents events;
  auto *platform = new TestDragComputer(&events);
  deskflow::Computer computer(platform, &events);
  FileDragReceiver receiver(&events, &computer, s_tmp / "Drops");
  DragRemote remote;
  Manifest preview{{dir("Album")}};
  Manifest changed{{dir("Other")}};
  CHECK(receiver.begin(103, preview.serialize(), &remote, true));
  receiver.startDrag();
  CHECK(!receiver.completeManifest(103, changed.serialize(), &remote));
  CHECK_EQUAL(remote.cancels, 1u);
  CHECK_EQUAL(platform->ready, 0u);
  CHECK_EQUAL(receiver.transfers(), size_t(0));
}

TEST(previewCompletesEmptyFolder)
{
  DragEvents events;
  auto *platform = new TestDragComputer(&events);
  deskflow::Computer computer(platform, &events);
  FileDragReceiver receiver(&events, &computer, s_tmp / "Drops");
  DragRemote remote;
  Manifest preview{{dir("Empty")}};
  CHECK(receiver.begin(104, preview.serialize(), &remote, true));
  // Full list may arrive before the platform starts the pending drag.
  CHECK(receiver.completeManifest(104, preview.serialize(), &remote));
  CHECK_EQUAL(platform->ready, 0u);
  receiver.startDrag();
  CHECK_EQUAL(platform->ready, 1u);
  CHECK_EQUAL(platform->starts, 1u);
}

TEST(clientDragReturnsAcrossEdge)
{
  struct Case
  {
    const char *name;
    bool previewArrived;
    bool released;
    bool supportsReturn;
  };
  const Case cases[] = {
      {"return-before-preview", false, false, true},
      {"return-while-scanning", true, false, true},
      {"dropped-transfer-keeps-receiving", true, true, true},
      {"legacy-peer-does-not-get-new-command", true, false, false},
  };
  for (const auto &[caseName, previewArrived, released, supportsReturn] : cases) {
    const test::Case named(caseName);
    DragEvents events;
    auto *platform = new EdgeDragComputer(&events);
    deskflow::Computer computer(platform, &events);
    PrimaryClient primary("server", &computer);
    deskflow::server::Config config(&events);
    CHECK(config.addComputer("server"));
    CHECK(config.addComputer("client"));
    CHECK(config.connect("server", Direction::Right, 0, 1, "client", 0, 1));
    CHECK(config.connect("client", Direction::Left, 0, 1, "server", 0, 1));
    Server server(config, &primary, &computer, &events);
    auto *stream = new DragStream;
    auto *client = new EdgeDragClient("client", stream, &server, &events, true, supportsReturn);
    server.adoptClient(client);
    auto dispatch = [&](Event &&event) {
      events.dispatchEvent(event);
      Event::deleteData(event);
    };
    Server::SwitchToComputerInfo switchInfo("client");
    dispatch(
        Event(EventTypes::ServerSwitchToComputer, config.getInputFilter(), &switchInfo, Event::EventFlags::DontFreeData)
    );
    stream->codes.clear();
    // The held button locks normal edge crossings, but the client's file drag
    // must still reach the server. The mock platform exposes no file URLs.
    dispatch(Event(
        EventTypes::PrimaryComputerMotionOnSecondary, computer.getEventTarget(),
        IPlatformComputer::MotionInfo::alloc(-600, 0)
    ));
    CHECK(std::find(stream->codes.begin(), stream->codes.end(), "DGHO") != stream->codes.end());
    const uint32_t id = kClientTransferIdBase + 1;
    const Manifest preview{{dir("Album")}};
    if (previewArrived) {
      server.fileDragIncoming(client, id, preview.serialize(), true);
      CHECK_EQUAL(server.fileDragReceiver().transfers(), size_t(1));
    }
    if (released) {
      dispatch(Event(EventTypes::FileDragEnded, computer.getEventTarget(), new FileDragEndedInfo(id, true)));
      platform->held = false;
      dispatch(Event(
          EventTypes::PrimaryComputerButtonUp, config.getInputFilter(),
          IPlatformComputer::ButtonInfo::alloc(kButtonLeft, 0)
      ));
    }
    stream->codes.clear();
    dispatch(Event(
        EventTypes::PrimaryComputerMotionOnPrimary, computer.getEventTarget(),
        IPlatformComputer::MotionInfo::alloc(1000, 500)
    ));
    const bool returned = supportsReturn && !released;
    CHECK_EQUAL(std::count(stream->codes.begin(), stream->codes.end(), "DGRT"), returned ? 1 : 0);
    if (returned) {
      // Cancellation and return precede enter; late previews must be refused.
      const auto back = std::find(stream->codes.begin(), stream->codes.end(), "DGRT");
      const auto enter = std::find(stream->codes.begin(), stream->codes.end(), "CINN");
      CHECK(enter != stream->codes.end());
      CHECK(back < enter);
      CHECK_EQUAL(server.fileDragReceiver().transfers(), size_t(0));
      server.fileDragIncoming(client, id, preview.serialize(), true);
      CHECK_EQUAL(server.fileDragReceiver().transfers(), size_t(0));
      CHECK_EQUAL(platform->aborted, previewArrived ? 1u : 0u);
    } else {
      CHECK_EQUAL(server.fileDragReceiver().transfers(), size_t(1));
      CHECK_EQUAL(platform->aborted, 0u);
    }
  }
}
