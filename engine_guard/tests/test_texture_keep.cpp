// The textures' keeper against a stand-in texture manager whose class, table and reload entry lie in this program.
#include "nl_test.h"
#include "texture_keep.h"

#include <cstdint>
#include <cstring>

namespace {
int g_calls[4];
}

// Its name and its fourteen functions are what the keeper looks for, so it is no part of a namespace.
class CTextureManager {
 public:
  virtual void f0() {}
  virtual void f1() {}
  virtual void f2() {}
  virtual void f3() {}
  virtual void f4() {}
  virtual void f5() {}
  virtual void f6() {}
  virtual void f7() {}
  virtual void f8() {}
  virtual void f9() {}
  virtual void ReleaseTextures() { ++g_calls[0]; }
  virtual void RestoreRenderTargets() { ++g_calls[1]; }
  virtual void RestoreNonRenderTargetTextures() { ++g_calls[2]; }
  virtual void RemoveUnusedTextures() { ++g_calls[3]; }
};
class COtherManager : public CTextureManager {
 public:
  void f0() override { g_calls[0] += 100; }
};

namespace {
namespace keep = nl::engine_guard::texture_keep;

CTextureManager g_real;
COtherManager g_other;
CTextureManager* g_global = &g_real;
CTextureManager* g_second = &g_real;

// A page of its own, made executable below: the keeper takes code only from an executable page of the module.
alignas(4096) std::uint8_t g_entry[4096] = {
    0x48, 0x83, 0xec, 0x28, 0x48, 0x8b, 0x0d, 0, 0, 0, 0, 0x48, 0x8b, 0x01, 0xff, 0x50, 0x58, 0x48, 0x8b, 0x0d,
    0,    0,    0,    0,    0x48, 0x8b, 0x01, 0x48, 0x83, 0xc4, 0x28, 0x48, 0xff, 0x60, 0x60, 0xcc};

void point(std::size_t operand, CTextureManager** to) {
  const auto offset = static_cast<std::int32_t>(reinterpret_cast<std::uint8_t*>(to) - (g_entry + operand + 4));
  std::memcpy(g_entry + operand, &offset, 4);
}
const char* prepare() { return keep::prepare(GetModuleHandleW(nullptr), g_entry); }
void fresh() {
  DWORD old = 0;
  CHECK(VirtualProtect(g_entry, sizeof(g_entry), PAGE_EXECUTE_READWRITE, &old));
  g_global = &g_real;
  point(7, &g_global);
  point(20, &g_global);
  std::memset(g_calls, 0, sizeof(g_calls));
}
// Through the table, as the engine calls it: the compiler may not settle the call here.
CTextureManager* volatile g_engine = &g_real;
void reload() {
  g_engine->RemoveUnusedTextures();
  g_engine->ReleaseTextures();
  g_engine->RestoreRenderTargets();
  g_engine->RestoreNonRenderTargetTextures();
}
}  // namespace

TEST_CASE("textures: held through a reload, unused ones dropped after it") {
  fresh();
  CHECK(prepare() == nullptr);
  {
    const keep::Held held;
    CHECK(held.active());
    reload();
    CHECK(g_calls[0] == 0 && g_calls[1] == 0 && g_calls[2] == 0 && g_calls[3] == 0);
  }
  CHECK(g_calls[0] == 0 && g_calls[1] == 0 && g_calls[2] == 0 && g_calls[3] == 1);
  reload();  // every other reload of the game works as before
  CHECK(g_calls[0] == 1 && g_calls[1] == 1 && g_calls[2] == 1 && g_calls[3] == 2);
}

TEST_CASE("textures: nothing inside another hold or beside another hook") {
  fresh();
  CHECK(prepare() == nullptr);
  {
    const keep::Held held;
    const keep::Held inner;
    CHECK(held.active() && !inner.active());
  }
  CHECK(g_calls[3] == 1);
  void** table = *reinterpret_cast<void***>(&g_real);
  DWORD old = 0;
  CHECK(VirtualProtect(table + 12, sizeof(void*), PAGE_READWRITE, &old));
  void* const own = table[12];
  table[12] = table[0];
  {
    const keep::Held held;
    CHECK(!held.active());
  }
  CHECK(table[12] == table[0]);
  table[12] = own;
  VirtualProtect(table + 12, sizeof(void*), old, &old);
  CHECK(g_calls[3] == 1);
}

TEST_CASE("textures: everything unknown is refused") {
  fresh();
  for (std::size_t i = 0; i < 35; ++i) {
    if ((i >= 7 && i < 11) || (i >= 20 && i < 24)) continue;  // the two addresses
    g_entry[i] ^= 1;
    CHECK(prepare() != nullptr);
    CHECK(!keep::Held().active());
    g_entry[i] ^= 1;
  }
  point(20, &g_second);
  CHECK(std::strcmp(prepare(), "texture reload layout") == 0);
  point(20, &g_global);
  g_global = &g_other;
  CHECK(std::strcmp(prepare(), "texture manager type") == 0);
  g_global = nullptr;
  CHECK(std::strcmp(prepare(), "texture manager") == 0);
  g_global = &g_real;
  CHECK(std::strcmp(keep::prepare(GetModuleHandleW(L"kernel32.dll"), g_entry), "texture reload entry") == 0);
  CHECK(prepare() == nullptr);
}
