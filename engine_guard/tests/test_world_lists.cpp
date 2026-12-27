// A miniature image with two sort-count queries and four sort groups.
#include "nl_test.h"
#include "world_lists.h"

#include <array>
#include <cstring>

namespace {
namespace lists = nl::engine_guard::world_lists;
constexpr DWORD base = 0x80, factory = base + 0x80, pop = base + 0x20, pool = 0x700;
constexpr DWORD clear = base + 0x200, other = base + 0x400;

bool executable(const std::uint8_t* image, const std::uint8_t* p, std::size_t bytes) {
  const auto offset = static_cast<std::size_t>(p - image);
  return offset >= base && offset + bytes <= base + 0x600;
}

struct Scene {
  std::array<std::uint8_t, 0x720> code{};
  std::array<RUNTIME_FUNCTION, 2> entries{};
  void relative(DWORD at, DWORD dest) {
    const auto displacement = static_cast<std::int32_t>(dest - at - 4);
    std::memcpy(code.data() + at, &displacement, 4);
  }
  void cleanup(DWORD start) {
    auto* fn = code.data() + start;
    std::memcpy(fn, "\x48\x89\x5c\x24\x18\x48\x89\x6c\x24\x20\x56\x48\x83\xec\x20\x33\xed", 17);
    std::memcpy(fn + 0x20, "\x48\x8d\x0d", 3);
    relative(start + 0x23, pool);
    fn[0x27] = 0xe8;
    relative(start + 0x28, pop);
    std::memcpy(fn + 0x2c, "\x84\xc0\x0f\x84", 4);
    relative(start + 0x30, start + 0x17f);
    std::memcpy(fn + 0x140, "\x48\x8d\x4f\x18\xe8", 5);
    std::memcpy(fn + 0x149, "\x48\x8d\x8f\x28\x02\x00\x00\xe8", 8);
    std::memcpy(fn + 0x155, "\x48\x8d\x8f\x20\x01\x00\x00\xe8", 8);
    std::memcpy(fn + 0x161, "\x48\x8d\x8f\x30\x03\x00\x00\xe8", 8);
    for (auto operand : {0x145u, 0x151u, 0x15du, 0x169u}) relative(start + operand, base + 8);
    std::memcpy(fn + 0x16d, "\x48\x8b\x47\x08\x48\x8d\x4f\x08\x8d\x56\x01\xff\x10\xe9", 14);
    relative(start + 0x17b, start + 0x16);
    fn[0x193] = 0xc3;
  }
  explicit Scene(bool extended = false) {
    auto* f = code.data() + factory;
    std::memcpy(f + 0x1d, "\x48\x8d\x0d", 3);
    relative(factory + 0x20, pool);
    f[0x2f] = 0xe8;
    relative(factory + 0x30, pop);
    std::memcpy(f + 0x59, "\x66\x83\xbb\x78\x05\x00\x00\x00\x0f\x85", 10);
    for (auto query : {0x71, 0xaa}) std::memcpy(f + query, extended ? "\xff\x90\x08\x03\0\0" : "\xff\x90\xe8\x02\0\0", 6);
    std::memcpy(f + 0x77, "\x48\x8d\x4b\x18", 4);
    std::memcpy(f + 0xb0, "\x48\x8d\x8b\x20\x01\0\0", 7);
    entries[0].BeginAddress = clear;
    entries[0].EndAddress = clear + 0x194;
    entries[1].BeginAddress = other;
    entries[1].EndAddress = other + 0x194;
    cleanup(clear);
  }
  lists::Match locate(bool extended = false) const { return lists::locate(code, executable, entries, factory, extended); }
};
}  // namespace

TEST_CASE("world lists: each ABI requires both sort queries and a single cleanup for its own pool") {
  for (const bool extended : {false, true}) {
    Scene scene(extended);
    CHECK(scene.locate(extended).clear == clear);
    CHECK(scene.locate(extended).pool == pool);
    CHECK(!scene.locate(!extended).clear);
    scene.cleanup(other);
    CHECK(!scene.locate(extended).clear);
    scene.relative(other + 0x23, pool + 8);
    CHECK(scene.locate(extended).clear == clear);
  }
}

TEST_CASE("world lists: a different pop, pool, group, loop or release is refused") {
  for (auto pos : {factory + 0x59, factory + 0x71, factory + 0xaa, factory + 0xb6, clear + 0x23, clear + 0x28,
                   clear + 0x30, clear + 0x145, clear + 0x14c, clear + 0x15d, clear + 0x161, clear + 0x17b, clear + 0x193}) {
    Scene scene;
    scene.code[pos] ^= 1;
    CHECK(!scene.locate().clear);
  }
  Scene scene;
  scene.relative(factory + 0x30, base - 1);
  scene.relative(clear + 0x28, base - 1);
  CHECK(!scene.locate().clear);
}

TEST_CASE("world lists: short images and bad function boundaries do not permit a reload") {
  Scene scene;
  for (std::size_t size = 0; size <= pool; ++size)
    CHECK(!lists::locate({scene.code.data(), size}, executable, scene.entries, factory, false).clear);
  for (const DWORD rva : std::array<DWORD, 3>{0, base - 1, MAXDWORD})
    CHECK(!lists::locate(scene.code, executable, scene.entries, rva, false).clear);
  const auto protected_page = [](const std::uint8_t* image, const std::uint8_t* p, std::size_t bytes) {
    return p != image + clear && executable(image, p, bytes);
  };
  CHECK(!lists::locate(scene.code, protected_page, scene.entries, factory, false).clear);
  scene.entries[0].BeginAddress = MAXDWORD - 3;
  scene.entries[0].EndAddress = 0x190;
  CHECK(!scene.locate().clear);
}
