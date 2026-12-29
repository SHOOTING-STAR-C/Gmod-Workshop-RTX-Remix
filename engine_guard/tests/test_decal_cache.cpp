// The engine's cache of finished decals in a miniature image, with the bytes of its two functions.
#include "decal_cache.h"
#include "nl_test.h"

#include <array>
#include <cstring>
#include <vector>

namespace {
namespace cache = nl::engine_guard::decal_cache;
constexpr DWORD kCode = 0x100, kSort = 0x140, kDrop = 0x200, kThird = 0x300, kEndOfCode = 0x400;
constexpr DWORD kDecals = 0x500, kCount = 0x510, kCache = 0x1000, kSize = kCache + 0x20000 + 0x20;

bool executable(const std::uint8_t* image, const std::uint8_t* p, std::size_t bytes) {
  const auto offset = static_cast<std::size_t>(p - image);
  return offset >= kCode && offset + bytes <= kEndOfCode;
}
void bytes(std::uint8_t* to, const char* hex) {
  for (; *hex; hex += 2) {
    while (*hex == ' ') ++hex;
    const char pair[3] = {hex[0], hex[1], 0};
    *to++ = static_cast<std::uint8_t>(std::strtoul(pair, nullptr, 16));
  }
}

struct Image {
  std::vector<std::uint8_t> code = std::vector<std::uint8_t>(kSize);
  // As in the game, an entry ends in the middle of the function that begins there.
  std::array<RUNTIME_FUNCTION, 4> entries{{{kSort, kSort + 0x17, 0}, {kDrop, kDrop + 0x19, 0}, {kThird, kThird + 0x17, 0},
                                           {kThird, kThird + 0x19, 0}}};
  std::vector<std::vector<std::uint8_t>> decals;
  std::vector<std::uint8_t*> pool;

  template <class T>
  void set(std::size_t at, T value) { std::memcpy(code.data() + at, &value, sizeof(value)); }
  template <class T>
  T get(std::size_t at) const {
    T value{};
    std::memcpy(&value, code.data() + at, sizeof(value));
    return value;
  }
  void to(DWORD at, DWORD target) { set(at, static_cast<std::int32_t>(target - at - 4)); }
  void sorts(DWORD at) {
    bytes(code.data() + at, "40574883ec20e80000000048633d000000004885ff7e2f48895c243033db6690488b0500000000488b0cd84885c97409"
                            "488b5110e80000000048ffc3483bdf7cdf");
    to(at + 14, kCount);
    to(at + 35, kDecals);
  }
  void drops(DWORD at) {
    bytes(code.data() + at, "4885c90f8455010000534883ec20440fb7496441b8ffff00004889742430488bd9453bc874484c8d15000000000f1f00"
                            "4963d148c1e207428b4c122c42c744124c010000008b05000000004289 44122c42c744120cffffffffff050000000044890d"
                            "00000000448bc9413bc875c2488b4b1033f6c743620000ffff");
    to(at + 41, kCache);
    to(at + 71, kCache + 0x20004);
    to(at + 91, kCache + 0x20000);
    to(at + 98, kCache + 0x20004);
  }
  Image() {
    sorts(kSort);
    drops(kDrop);
    // The cache as the engine leaves it at its start.
    for (int i = 0; i < 1024; ++i) {
      set(block(i) + 0x0c, -1);
      set(block(i) + 0x2c, i == 1023 ? 0xffff : i + 1);
      set(block(i) + 0x4c, 1);
    }
    set(kCache + 0x20000, 1024);
  }
  static std::size_t block(int index) { return kCache + static_cast<std::size_t>(index) * 128; }
  // A decal of `size` vertices, four in a block, and 0 for one that nothing has drawn yet.
  void decal(int size) {
    auto& made = decals.emplace_back(0x70, std::uint8_t{0xee});
    int first = 0xffff, last = -1;
    for (int left = size; left > 0; left -= 4) {
      const int taken = get<int>(kCache + 0x20004);
      set(kCache + 0x20004, get<int>(block(taken) + 0x2c));
      set(kCache + 0x20000, get<int>(kCache + 0x20000) - 1);
      set(block(taken) + 0x4c, 0);
      set(block(taken) + 0x0c, static_cast<int>(decals.size()) - 1);
      set(block(taken) + 0x2c, 0xffff);
      if (last < 0) first = taken; else set(block(last) + 0x2c, taken);
      last = taken;
    }
    const std::uint16_t numbers[] = {static_cast<std::uint16_t>(size), static_cast<std::uint16_t>(first)};
    std::memcpy(made.data() + 0x62, numbers, sizeof(numbers));
  }
  void fill(std::initializer_list<int> sizes, int number) {
    for (const int size : sizes) size < 0 ? static_cast<void>(decals.emplace_back()) : decal(size);
    for (auto& made : decals) pool.push_back(made.empty() ? nullptr : made.data());
    set(kDecals, pool.data());
    set(kCount, number);
  }
  std::uint32_t handle(int index) const {
    std::uint32_t value = 0;
    std::memcpy(&value, decals[static_cast<std::size_t>(index)].data() + 0x62, sizeof(value));
    return value;
  }
  int unused() const {
    int number = 0, next = get<int>(kCache + 0x20004);
    for (; next != 0xffff && number < 2000; ++number) {
      if (get<int>(block(next) + 0x4c) != 1 || get<int>(block(next) + 0x0c) != -1) return -1;
      next = get<int>(block(next) + 0x2c);
    }
    return number;
  }
  cache::Match locate() const { return cache::locate(code, executable, entries); }
};
}  // namespace

TEST_CASE("decal cache: every decal gives its blocks back and is made again at its next draw") {
  Image image;
  image.fill({4, 0, 9, -1, 64, 3}, 6);
  CHECK(image.unused() == 1024 - 1 - 3 - 16 - 1);
  const auto at = image.locate();
  CHECK(at.cache == kCache && at.decals == kDecals && at.count == kCount);
  cache::forget(image.code.data(), at);
  CHECK(image.unused() == 1024 && image.get<int>(kCache + 0x20000) == 1024);
  for (const int decal : {0, 1, 2, 4, 5}) {
    CHECK(image.handle(decal) == 0xffff0000);
    CHECK(image.decals[static_cast<std::size_t>(decal)][0x61] == 0xee && image.decals[static_cast<std::size_t>(decal)][0x66] == 0xee);
  }
  cache::forget(image.code.data(), at);
  CHECK(image.unused() == 1024);
}

TEST_CASE("decal cache: before a map, and with a number or a chain that cannot be, nothing outside is touched") {
  Image none;
  cache::forget(none.code.data(), none.locate());
  cache::forget(none.code.data(), {});
  CHECK(none.unused() == 1024);
  Image many;
  many.fill({4}, 65537);
  cache::forget(many.code.data(), many.locate());
  CHECK(many.unused() == 1023);
  Image ring;
  ring.fill({8}, 1);
  ring.set(Image::block(1) + 0x2c, 0);  // its second block leads to its first
  const auto before = ring.code.size();
  cache::forget(ring.code.data(), ring.locate());
  CHECK(ring.code.size() == before && ring.handle(0) == 0xffff0000);
}

TEST_CASE("decal cache: other code, two such functions and addresses that do not agree are refused") {
  for (const DWORD at : {kSort + 11u, kSort + 43u, kSort + 64u, kDrop + 18u, kDrop + 59u, kDrop + 68u, kDrop + 119u}) {
    Image image;
    image.code[at] ^= 1;
    CHECK(!image.locate().cache);
  }
  for (const DWORD operand : {71u, 91u, 98u}) {
    Image image;
    image.to(kDrop + operand, kCache + 0x20008);
    CHECK(!image.locate().cache);
  }
  for (const bool sorts : {false, true}) {
    Image image;
    sorts ? image.sorts(kThird) : image.drops(kThird);
    CHECK(!image.locate().cache);
  }
  Image outside;
  outside.to(kSort + 35, kSize - 4);
  CHECK(!outside.locate().cache);
  Image cut;
  cut.entries[1] = {kEndOfCode - 0x40, kEndOfCode - 0x27, 0};
  cut.drops(kEndOfCode - 0x40);
  CHECK(!cut.locate().cache);
}
