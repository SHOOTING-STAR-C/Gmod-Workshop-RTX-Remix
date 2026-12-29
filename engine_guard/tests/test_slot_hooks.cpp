// Replaced functions of a virtual table: all or none, and back.
#include "nl_test.h"
#include "slot_hooks.h"

#include <windows.h>

#include <vector>

namespace hooks = nl::engine_guard::slot_hooks;
namespace {
int first(void*) { return 1; }
int second(void*) { return 2; }
int third(void*) { return 3; }
int other(void*) { return 9; }
void* pointer(int (*function)(void*)) { return reinterpret_cast<void*>(function); }

// A table on a page of its own that cannot be written, as the game's are.
struct Table {
  Table() : slots(static_cast<void**>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE))) {
    slots[0] = pointer(&first);
    slots[1] = pointer(&second);
    slots[2] = pointer(&third);
    DWORD old = 0;
    VirtualProtect(slots, 4096, PAGE_READONLY, &old);
  }
  ~Table() { VirtualFree(slots, 0, MEM_RELEASE); }
  Table(const Table&) = delete;
  Table& operator=(const Table&) = delete;
  int call(int index) { return reinterpret_cast<int (*)(void*)>(slots[index])(&slots); }
  bool read_only() const {
    MEMORY_BASIC_INFORMATION page{};
    return VirtualQuery(slots, &page, sizeof(page)) && page.Protect == PAGE_READONLY;
  }
  void** slots;
};
}  // namespace

TEST_CASE("slot hooks: all of them, and back") {
  Table table;
  hooks::Set<3> set;
  const hooks::Hook two[] = {hooks::hook(&table.slots, 0, pointer(&other)), hooks::hook(&table.slots, 2, pointer(&other))};
  CHECK(two[0].original == pointer(&first) && two[1].address == table.slots + 2);
  CHECK(set.add(two));
  CHECK(table.call(0) == 9 && table.call(1) == 2 && table.call(2) == 9);
  CHECK(table.read_only());
  set.undo();
  CHECK(table.call(0) == 1 && table.call(1) == 2 && table.call(2) == 3);
  CHECK(table.read_only());
}

TEST_CASE("slot hooks: none when one of them is not what it was, and what was there before stays") {
  Table table;
  hooks::Set<3> set;
  const hooks::Hook before[] = {hooks::hook(&table.slots, 1, pointer(&other))};
  CHECK(set.add(before));
  auto changed = hooks::hook(&table.slots, 2, pointer(&other));
  changed.original = pointer(&first);
  const hooks::Hook two[] = {hooks::hook(&table.slots, 0, pointer(&other)), changed};
  CHECK(!set.add(two));
  CHECK(table.call(0) == 1 && table.call(1) == 9 && table.call(2) == 3);
  // More than there is room for.
  const std::vector<hooks::Hook> three(3, hooks::hook(&table.slots, 0, pointer(&first)));
  CHECK(!set.add(three));
  CHECK(table.call(0) == 1 && table.call(1) == 9);
  // Asked before, without changing anything.
  CHECK(!hooks::replaceable(two) && hooks::replaceable(std::vector(1, two[0])));
  CHECK(table.call(0) == 1 && table.call(1) == 9 && table.call(2) == 3 && table.read_only());
  // A function that another module replaced meanwhile is not taken from it.
  DWORD old = 0;
  VirtualProtect(table.slots, 4096, PAGE_READWRITE, &old);
  table.slots[1] = pointer(&third);
  set.undo();
  CHECK(table.call(1) == 3);
}

TEST_CASE("slot hooks: none in a table that cannot be made writable") {
  const auto mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 4096, nullptr);
  REQUIRE(mapping != nullptr);
  auto* const view = static_cast<void**>(MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 4096));
  REQUIRE(view != nullptr);
  const hooks::Hook one[] = {{view, nullptr, pointer(&other)}};
  hooks::Set<1> set;
  CHECK(!hooks::replaceable(one) && !set.add(one));
  CHECK(view[0] == nullptr);
  UnmapViewOfFile(view);
  CloseHandle(mapping);
}
