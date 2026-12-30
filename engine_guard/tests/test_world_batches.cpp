// The engine's list of a map's surfaces in small, and the bytes of Shader_DrawChainsStatic and its call in a miniature image.
#include "nl_test.h"
#include "world_batches.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {
namespace batches = nl::engine_guard::world_batches;
using batches::Block;
using batches::Group;
using batches::Groups;

// The engine's list as AddSurfaceToTail fills it, with one sort group in use.
struct List {
  struct Header {
    Block* blocks = nullptr;
    int allocated = 0, grow = 0, count = 0, unused = 0;
    Block* view = nullptr;
    std::uint8_t between[0x40]{};
    Groups groups[batches::kSortGroups]{};
    std::uint8_t after[0x40]{};
  } header;
  static_assert(offsetof(Header, count) == batches::kBlockCount && offsetof(Header, groups) == batches::kGroups);
  std::vector<Block> blocks;
  std::vector<std::unique_ptr<Group>> groups;
  std::vector<Group*> items;
  std::vector<std::unique_ptr<std::array<std::uint8_t, 4>>> surfaces;

  Group& group(int surface_count, std::uint8_t vertices, std::uint8_t flags = 0) {
    auto& made = *groups.emplace_back(std::make_unique<Group>());
    made = {-1, -1, 0, static_cast<std::int16_t>(groups.size() - 1), 0, 0, 0, 0};
    for (int i = 0; i < surface_count; ++i) {
      if (made.tail < 0 || blocks[made.tail].count == 15) {
        const auto next = static_cast<std::int16_t>(blocks.size());
        blocks.push_back({-1, 0, 0, {}});
        (made.tail < 0 ? made.head : blocks[made.tail].next) = next;
        made.tail = next;
      }
      auto& surface = *surfaces.emplace_back(std::make_unique<std::array<std::uint8_t, 4>>());
      surface = {flags, 0, 0, vertices};
      blocks[made.tail].surfaces[blocks[made.tail].count++] = surface.data();
      made.vertices = static_cast<std::uint16_t>(made.vertices + vertices);
      made.triangles = static_cast<std::uint16_t>(made.triangles + vertices - 2);
      ++made.surfaces;
    }
    items.push_back(&made);
    return made;
  }
  void* close(int sort_group = 0) {
    header.blocks = header.view = blocks.data();
    header.count = header.allocated = static_cast<int>(blocks.size());
    header.groups[sort_group] = {items.data(), static_cast<int>(items.size()), 0, static_cast<int>(items.size()), items.data()};
    return &header;
  }
};

// The engine's function: it stops at a group that is larger than its index buffer, and at the 255th change.
struct Drawn {
  std::vector<const std::uint8_t*> surfaces;
  std::vector<int> calls;       // groups in each call
  std::vector<unsigned> largest;  // triangles of the largest group in each
  int sort_group = -1, depth_mode = -1;
  void* material = nullptr;
  bool lost = false;
} g_drawn;
void engine(void* list, int sort_group, int depth_mode, void* material) {
  auto& header = *static_cast<List::Header*>(list);
  const auto& groups = header.groups[sort_group];
  g_drawn.sort_group = sort_group;
  g_drawn.depth_mode = depth_mode;
  g_drawn.material = material;
  g_drawn.calls.push_back(groups.count);
  unsigned largest = 0;
  for (int i = 0; i < groups.count; ++i) {
    const Group& group = *groups.items[i];
    const bool one_by_one = group.head >= 0 && (header.blocks[group.head].surfaces[0][0] & batches::kDynamic);
    if (!one_by_one && (group.triangles * 3 > 32768 || i >= 255)) {
      g_drawn.lost = true;
      break;
    }
    unsigned written = 0, vertices = 0;
    int last = -1;
    for (int at = group.head; at >= 0; at = header.blocks[at].next) {
      last = at;
      for (int s = 0; s < header.blocks[at].count; ++s) {
        g_drawn.surfaces.push_back(header.blocks[at].surfaces[s]);
        vertices += header.blocks[at].surfaces[s][3];
        written += header.blocks[at].surfaces[s][3] - 2u;
      }
    }
    CHECK(last == group.tail);
    if (!one_by_one) {
      CHECK(written == group.triangles);
      CHECK(vertices == group.vertices);
      largest = std::max(largest, written);
    }
  }
  g_drawn.largest.push_back(largest);
}
unsigned draw(void* list, int sort_group = 0) {
  g_drawn = {};
  return batches::draw(&engine, list, sort_group, 2, &g_drawn);
}
}  // namespace

TEST_CASE("world batches: a map of ordinary groups is drawn by the engine as it was") {
  List list;
  list.group(40, 4);
  list.group(1, 250);
  list.group(5461, 4);  // 10,922 triangles: 32,766 indices still fit
  CHECK(draw(list.close(3), 3) == 0);
  CHECK(g_drawn.calls == std::vector<int>{3} && !g_drawn.lost && g_drawn.surfaces.size() == 5502);
  CHECK(g_drawn.sort_group == 3 && g_drawn.depth_mode == 2 && g_drawn.material == &g_drawn);
}

TEST_CASE("world batches: a group that is too large is drawn in parts, every surface once and in its order") {
  List list;
  list.group(3, 4);
  list.group(7576, 4);  // 45,456 indices, more than gm_vague's largest
  list.group(20, 5);
  void* const at = list.close();
  const auto before = list.blocks;
  const auto header = list.header;

  g_drawn = {};
  engine(at, 0, 0, nullptr);
  CHECK(g_drawn.lost && g_drawn.surfaces.size() == 3);  // the bug: this group and the one after it are gone

  CHECK(draw(at) == 1);
  CHECK(!g_drawn.lost && g_drawn.surfaces.size() == list.surfaces.size() && g_drawn.calls == std::vector<int>{4});
  for (std::size_t i = 0; i < list.surfaces.size(); ++i) CHECK(g_drawn.surfaces[i] == list.surfaces[i]->data());
  CHECK(g_drawn.largest[0] <= batches::kMostTriangles && g_drawn.largest[0] > batches::kMostTriangles - 30);
  // The engine's list is as it was.
  CHECK(!std::memcmp(before.data(), list.blocks.data(), before.size() * sizeof(Block)));
  CHECK(!std::memcmp(&header, &list.header, sizeof(header)));
  CHECK(list.groups[1]->triangles == 15152 && list.items[1] == list.groups[1].get());
  CHECK(draw(at) == 1);
  CHECK(!g_drawn.lost);
}

TEST_CASE("world batches: a group whose 16-bit count of triangles has wrapped is counted again") {
  List list;
  auto& group = list.group(9000, 10);  // 72,000 triangles, 6,464 by the engine's count
  CHECK(group.triangles == 6464);
  CHECK(draw(list.close()) == 1);
  CHECK(!g_drawn.lost && g_drawn.surfaces.size() == 9000);
}

TEST_CASE("world batches: a few thousand many-sided faces can wrap the triangle count too") {
  List list;
  auto& group = list.group(4096, 18);  // 65,536 triangles exactly
  list.group(3, 4);
  CHECK(group.triangles == 0);
  CHECK(draw(list.close()) == 1);
  CHECK(!g_drawn.lost && g_drawn.surfaces.size() == 4099);
  CHECK(g_drawn.largest[0] <= batches::kMostTriangles);
}

TEST_CASE("world batches: a long list of groups is drawn in several calls") {
  List list;
  for (int i = 0; i < 620; ++i) list.group(1, 4);
  list.group(6000, 4);
  void* const at = list.close();
  g_drawn = {};
  engine(at, 0, 0, nullptr);
  CHECK(g_drawn.lost);
  CHECK(draw(at) == 1);
  CHECK(!g_drawn.lost && g_drawn.surfaces.size() == 6620);
  CHECK(g_drawn.calls == std::vector<int>({250, 250, 122}));
}

TEST_CASE("world batches: what is drawn one by one, and what does not add up, is left to the engine") {
  List list;
  list.group(7576, 4, batches::kDynamic);
  CHECK(draw(list.close()) == 0);
  CHECK(!g_drawn.lost && g_drawn.surfaces.size() == 7576 && g_drawn.calls == std::vector<int>{1});

  for (int fault = 0; fault < 13; ++fault) {
    List broken;
    auto& group = broken.group(7576, 4);
    void* const at = broken.close();
    if (fault == 0) ++group.triangles;
    if (fault == 1) ++group.surfaces;
    if (fault == 2) broken.blocks[5].count = 16;
    if (fault == 3) broken.blocks[5].next = static_cast<std::int16_t>(broken.blocks.size());
    if (fault == 4) broken.blocks[5].next = 2;  // a circle
    if (fault == 5) broken.blocks[0].surfaces[0] = nullptr;
    if (fault == 6) broken.blocks[400].surfaces[2] = nullptr;  // after a cut
    if (fault == 7) (*broken.surfaces[123])[3] = 1;
    if (fault == 8) --group.tail;
    if (fault == 9) broken.blocks.back().next = -2;
    if (fault == 10) broken.items[0] = nullptr;
    if (fault == 11) broken.blocks[400].surfaces[2] = reinterpret_cast<const std::uint8_t*>(std::uintptr_t{1});
    if (fault == 12) broken.header.blocks = reinterpret_cast<Block*>(std::uintptr_t{1});
    const auto before = broken.blocks;
    int calls = 0;
    static int* counter;
    counter = &calls;
    CHECK(batches::draw([](void*, int, int, void*) { ++*counter; }, at, 0, 0, nullptr) == 0);
    CHECK(calls == 1 && broken.header.groups[0].items == broken.items.data() && broken.header.groups[0].count == 1);
    CHECK(!std::memcmp(before.data(), broken.blocks.data(), before.size() * sizeof(Block)));
  }
  static int without;
  without = 0;
  const auto count = [](void*, int, int, void*) { ++without; };
  List empty;
  CHECK(batches::draw(count, empty.close(), 0, 0, nullptr) == 0 && batches::draw(count, empty.close(), 4, 0, nullptr) == 0 &&
        batches::draw(count, empty.close(), -1, 0, nullptr) == 0 && batches::draw(count, nullptr, 0, 0, nullptr) == 0);
  CHECK(without == 4);
  CHECK(batches::draw(count, reinterpret_cast<void*>(std::uintptr_t{1}), 0, 0, nullptr) == 0);
  CHECK(without == 5);
  List next;
  next.group(4200, 18);
  CHECK(draw(next.close()) == 1 && !g_drawn.lost && g_drawn.surfaces.size() == 4200);
}

namespace {
constexpr DWORD kCode = 0x100, kCaller = 0x120, kFunction = 0x200, kFirst = 0x400, kIndices = 0x440, kEndOfCode = 0x500;
constexpr DWORD kName = 0x600, kFaces = 0x640, kChanges = 0x6a0, kSize = 0x740;
bool holds(const std::uint8_t* image, const std::uint8_t* p, std::size_t bytes, bool code) {
  const auto offset = static_cast<std::size_t>(p - image);
  return code ? offset >= kCode && offset + bytes <= kEndOfCode : offset >= kEndOfCode;
}
struct Image {
  std::array<std::uint8_t, kSize> bytes{};
  std::array<RUNTIME_FUNCTION, 3> entries{{{kCaller, kCaller + 0x40, 0}, {kFunction, kFunction + 0x120, 0}, {kIndices, kIndices + 0x20, 0}}};
  DWORD end = kFunction;
  DWORD group_register = 0;  // which one holds the group differs between the builds
  void put(DWORD at, std::string_view code) { std::memcpy(bytes.data() + at, code.data(), code.size()); }
  void to(DWORD operand, DWORD target) {
    const auto distance = static_cast<std::int32_t>(target - operand - 4);
    std::memcpy(bytes.data() + operand, &distance, sizeof(distance));
  }
  void add(std::string_view code, DWORD target = 0) {
    put(end, code);
    end += static_cast<DWORD>(code.size());
    if (target) to(end - 4, target);
  }
  // The registers of the x86-64 branch's build, or those of the others.
  explicit Image(bool extended = false) {
    using namespace std::string_view_literals;
    put(kCaller, "\x48\x8b\x01\x48\x8d\x15\0\0\0\0\xff\x50\x10\x49\x83\xc6\x18\x4d\x8b\xcc\x49\x8b\xce\x44\x8b\xc5\x41\x8b\xd5\xe8\0\0\0\0"sv);
    to(kCaller + 6, kName);
    to(kCaller + 30, kFunction);
    add(extended ? "\x48\x83\xc6\x03\x90\x48\xc1\xe6\x05"sv : "\x49\x83\xc7\x03\x90\x49\xc1\xe7\x05"sv);
    add("\xe8\0\0\0\0"sv, kFirst);
    add("\xe8\0\0\0\0"sv, kFirst);
    add("\x48\x8b\xf0\xf6\x00\x80"sv);
    group_register = end + 3;
    add(extended ? "\x41\x0f\xb7\x45\x0c\x44\x8d\x24\x40"sv : "\x41\x0f\xb7\x47\x0c\x44\x8d\x24\x40"sv);
    add("\x48\x8d\x0d\0\0\0\0"sv, kChanges);
    add("\xe8\0\0\0\0"sv, kIndices);
    add("\x48\x8d\x0d\0\0\0\0"sv, kFaces);
    put(kFirst, extended ? "\x48\x0f\xbf\x02\x4c\x8b\xc1\x48\xc1\xe1\x07\x48\x8b\x44\x01\x08\xc3"sv
                         : "\x0f\xbf\x02\x4c\x8b\xc1\x90\x48\xc1\xe1\x07\x48\x8b\x44\x01\x08\xc3"sv);
    put(kIndices, "\x44\x0f\xb6\x5a\x03\x44\x0f\xb7\x4a\x18\x41\x83\xeb\x02"sv);
    put(kName, "Shader_DrawChainsStatic");
    put(kFaces, "Too many faces with the same material in scene!\n");
    put(kChanges, "Too many vertex format changes in frame, whole world not rendered\n");
  }
  batches::Match locate() const { return batches::locate(bytes, holds, entries); }
};
}  // namespace

TEST_CASE("world batches: the engine's function is found in both of its builds") {
  for (const bool extended : {false, true}) {
    const auto match = Image(extended).locate();
    CHECK(match.call == kCaller + 29 && match.function == kFunction);
  }
}

TEST_CASE("world batches: code that differs in one place is refused") {
  const Image good;
  for (DWORD at = kFunction; at < good.end; ++at) {
    if (good.bytes[at] == 0x90 || at == good.group_register) continue;
    Image image;
    image.bytes[at] ^= 1;
    CHECK(!image.locate().call);
  }
  for (const DWORD at : {kCaller, kCaller + 29, kCaller + 30, kFirst + 2, kFirst + 9, kIndices + 4, kIndices + 13, kName + 3, kFaces + 10,
                         kChanges + 60}) {
    Image image;
    image.bytes[at] ^= 1;
    CHECK(!image.locate().call);
  }
  Image twice;  // a second call of the same function
  twice.put(kIndices - 0x20, {reinterpret_cast<const char*>(twice.bytes.data() + kCaller), 34});
  twice.to(kIndices - 0x20 + 6, kName);
  twice.to(kIndices - 0x20 + 30, kFunction);
  twice.entries[2] = {kIndices - 0x20, kIndices + 0x20, 0};
  CHECK(!twice.locate().call);
  Image unknown;  // the call leads into the middle of a function
  unknown.entries[1].BeginAddress -= 8;
  CHECK(!unknown.locate().call);
}

TEST_CASE("world batches: short images and unreadable code are refused") {
  const Image image;
  for (std::size_t size = 0; size < kChanges + 60; ++size)
    CHECK(!batches::locate({image.bytes.data(), size}, holds, image.entries).call);
  CHECK(!batches::locate(image.bytes, [](const std::uint8_t*, const std::uint8_t*, std::size_t, bool code) { return !code; },
                         image.entries).call);
  CHECK(!batches::locate(image.bytes, holds, {}).call);
}

// NL_ENGINE_DLL names the engine.dll of an installed game; the test is skipped without it.
TEST_CASE("world batches: an installed game's engine is recognised") {
  wchar_t path[MAX_PATH]{};
  if (!GetEnvironmentVariableW(L"NL_ENGINE_DLL", path, MAX_PATH)) return;
  const HMODULE module = LoadLibraryExW(path, nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE | LOAD_LIBRARY_AS_DATAFILE);
  CHECK(module != nullptr);
  const auto* const image = reinterpret_cast<const std::uint8_t*>(reinterpret_cast<std::uintptr_t>(module) & ~std::uintptr_t{3});
  const auto& nt = *reinterpret_cast<const IMAGE_NT_HEADERS64*>(image + reinterpret_cast<const IMAGE_DOS_HEADER*>(image)->e_lfanew);
  const auto table = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
  const auto anything = [](const std::uint8_t*, const std::uint8_t*, std::size_t, bool) { return true; };
  const auto match = batches::locate({image, nt.OptionalHeader.SizeOfImage}, anything,
      {reinterpret_cast<const RUNTIME_FUNCTION*>(image + table.VirtualAddress), table.Size / sizeof(RUNTIME_FUNCTION)});
  std::printf("  the call is at 0x%lx, the function at 0x%lx\n", match.call, match.function);
  CHECK(match.call && match.function && match.call % 8 <= 3);
  FreeLibrary(module);
}

TEST_CASE("world batches: nothing is changed in a process without the runtime") {
  const auto status = batches::install();
  CHECK(!status.installed && status.reason == "not a Remix start" && status.divided == 0);
}
