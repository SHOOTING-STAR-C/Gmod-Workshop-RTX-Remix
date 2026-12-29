// The two places of the shader API's comparison, in a miniature image that nothing runs. test_material_mode.cpp runs a
// stand-in of the function through a switch.
#include "mesh_fields.h"
#include "nl_test.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <numeric>
#include <vector>

namespace fields = nl::engine_guard::mesh_fields;

namespace {
bool g_readable = true;
bool readable(const std::uint8_t*, const std::uint8_t*, std::size_t) { return g_readable; }

// The function comes in three pieces as in the game, each with an entry of its own. The second one ends between the jump and
// the call after it.
struct Image {
  static constexpr DWORD kFirst = 0x40, kSecond = 0x100, kNo = 0x140, kEnd = 0x148;
  std::vector<std::uint8_t> bytes = std::vector<std::uint8_t>(0x1000, 0xcc);
  std::vector<RUNTIME_FUNCTION> functions;

  void put(std::size_t at, std::initializer_list<int> code) {
    for (const int byte : code) bytes[at++] = static_cast<std::uint8_t>(byte);
  }
  Image() {
    first(kFirst);
    second(kSecond);
    functions = {{0x20, 0x30, 0}, {kFirst, kFirst + 0x21, 0}, {kFirst + 0x21, kNo - 0x2d, 0}, {kNo - 0x2d, kEnd, 0}, {0x400, 0x3000, 0}};
  }
  void first(DWORD at) {
    put(at + 5, {0x48, 0x8b, 0xca, 0x49, 0x8b, 0xc2, 0x48, 0xc1, 0xe9, 0x11, 0x48, 0xc1, 0xe8, 0x11, 0x83, 0xe1, 0x07, 0x83, 0xe0,
                 0x07, 0x3a, 0xc8, 0x0f, 0x82});
    const std::int32_t distance = static_cast<std::int32_t>(kNo) - static_cast<std::int32_t>(at + 5 + 24 + 4);
    std::memcpy(&bytes[at + 5 + 24], &distance, sizeof(distance));
  }
  void second(DWORD at) {
    put(at + kNo - kSecond - 0x32, {0x45, 0x84, 0xd2, 0x74, 0x2d, 0x48, 0x8b, 0x0d, 1, 2, 3, 4, 0x48, 0x8b, 0x01, 0xff, 0x90, 0x10,
                                    0x01, 0x00, 0x00});
  }
  fields::Places find() { return fields::locate(bytes, &readable, functions); }
};
}  // namespace

TEST_CASE("mesh fields: both comparisons are found once, and lose their refusal") {
  Image image;
  const auto places = image.find();
  CHECK(places);
  CHECK(places.pictures == &image.bytes[Image::kFirst + 5 + 21] && *places.pictures == 0xc8);
  CHECK(places.others == &image.bytes[Image::kNo - 0x32 + 4] && *places.others == 0x2d);
  const auto before = image.bytes;
  CHECK(fields::let_through(places));
  CHECK(*places.pictures == 0xc9 && *places.others == 0);
  CHECK(std::inner_product(before.begin(), before.end(), image.bytes.begin(), 0, std::plus<>(), std::not_equal_to<>()) == 2);
  CHECK(!image.find());  // the changed code is not looked for: only the first module that opens does this
  CHECK(!fields::let_through({}));
}

TEST_CASE("mesh fields: other code stays as it is") {
  const auto refused = [](auto change) {
    Image image;
    change(image);
    const auto before = image.bytes;
    const auto places = image.find();
    return !places && !fields::let_through(places) && image.bytes == before;
  };
  CHECK(refused([](Image& image) { image.bytes[Image::kFirst + 5 + 20] = 0x38; }));
  CHECK(refused([](Image& image) { image.bytes[Image::kNo - 0x32] = 0x44; }));
  CHECK(refused([](Image& image) { image.bytes[Image::kNo - 0x32 + 17] = 0x18; }));  // it asks for something else
  CHECK(refused([](Image& image) { image.bytes[Image::kFirst + 5 + 24] ^= 1; }));    // the two lead to different answers
  CHECK(refused([](Image& image) { image.functions.pop_back(), image.functions.pop_back(); }));
  CHECK(refused([](Image& image) { image.functions[3].BeginAddress += 1; }));  // the pieces are not one function
  CHECK(refused([](Image& image) {  // twice
    image.first(0x200);
    image.functions.push_back({0x200, 0x230, 0});
  }));
  CHECK(refused([](Image& image) {
    image.second(0x200);
    image.functions.push_back({0x200, 0x248, 0});
  }));
  g_readable = false;
  CHECK(refused([](Image&) {}));
  g_readable = true;
}
