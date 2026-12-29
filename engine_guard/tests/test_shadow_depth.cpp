// The place of the shadow manager's depth passes in a stand-in class of this program. What happens to the passes is tested
// end to end (test_material_mode.cpp).
#include "nl_test.h"
#include "shadow_depth.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>

namespace {
volatile int g_calls = 0;
}  // namespace

// No part of a namespace, as the game's own class.
class CStandInShadowMgr {
 public:
  virtual void f0(const void*) { g_calls = g_calls + 1; }
  virtual void f1(const void*) { g_calls = g_calls + 2; }
  virtual void ComputeShadowDepthTextures(const void*) { g_calls = g_calls + 4; }
  virtual void f3(const void*) { g_calls = g_calls + 8; }
};

namespace {
const char g_name[] = "CClientShadowMgr::ComputeShadowDepthTextures";
CStandInShadowMgr g_shadows;

// ret, and at kStart: nop; lea rdx, [g_name]; ret. In a page of its own that is made executable.
constexpr std::size_t kStart = 16;
alignas(4096) std::uint8_t g_code[4096] = {0xc3, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc,
                                           0x90, 0x48, 0x8d, 0x15, 0,    0,    0,    0,    0xc3};

void** locate(HMODULE module = GetModuleHandleW(nullptr)) {
  // Put together here: the whole name as a text of this program would be taken for a second class.
  static const std::string type = std::string(".?AVCStandIn") + "ShadowMgr@@";
  return nl::engine_guard::shadow_depth::locate(module, type.c_str());
}
void put(std::size_t entry, void* function) {
  void** table = *reinterpret_cast<void***>(&g_shadows);
  DWORD old = 0;
  CHECK(VirtualProtect(table + entry, sizeof(void*), PAGE_READWRITE, &old));
  table[entry] = function;
  VirtualProtect(table + entry, sizeof(void*), old, &old);
}
}  // namespace

TEST_CASE("shadow depth: found by its class and its name, once or not at all") {
  void** const table = *reinterpret_cast<void***>(&g_shadows);
  void* const plain = table[3];
  CHECK(locate() == nullptr);  // no function names itself yet
  DWORD old = 0;
  CHECK(VirtualProtect(g_code, sizeof(g_code), PAGE_EXECUTE_READWRITE, &old));
  auto* const code = g_code + kStart;
  const auto offset = static_cast<std::int32_t>(reinterpret_cast<const std::uint8_t*>(g_name) - (code + 8));
  std::memcpy(code + 4, &offset, 4);
  put(2, code);
  CHECK(locate() == table + 2);
  // A short function before it in memory, before and behind it in the table.
  for (const std::size_t entry : {std::size_t{1}, std::size_t{3}}) {
    void* const own = table[entry];
    put(entry, g_code);
    CHECK(locate() == table + 2);
    put(entry, own);
  }
  put(3, code);
  CHECK(locate() == nullptr);  // twice is not known
  std::memcpy(code + 256, code, 9);
  const std::int32_t farther = offset - 256;
  std::memcpy(code + 256 + 4, &farther, 4);
  put(3, code + 256);
  CHECK(locate() == nullptr);  // nor in two functions
  put(3, plain);
  code[4] ^= 1;
  CHECK(locate() == nullptr);  // another text
  code[4] ^= 1;
  CHECK(locate() == table + 2);
  CHECK(locate(nullptr) == nullptr);
  CHECK(locate(GetModuleHandleW(L"kernel32.dll")) == nullptr);
}
