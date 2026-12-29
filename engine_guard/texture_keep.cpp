// Textures stay on the card while a renderer switch rebuilds Source's materials. See texture_keep.h.
#include "texture_keep.h"

#include "image_memory.h"
#include "queue_check.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace nl::engine_guard::texture_keep {
namespace {
using image_memory::readable;

using Call = void (*)(void*);

// ITextureManager, the same in the public, dev and x86-64 builds. ReleaseShaderObjects calls the first,
// RestoreShaderObjects the next two, UncacheAllMaterials the last.
// In their order: ReleaseTextures, RestoreRenderTargets, RestoreNonRenderTargetTextures, RemoveUnusedTextures.
constexpr std::size_t kFirst = 10;
constexpr std::size_t kCount = 4;
constexpr std::size_t kUnused = 3;

void* g_manager = nullptr;
Call g_original[kCount]{};

void nothing(void*) {}

// mov rcx, [manager]; mov rax, [rcx]; call [rax+58h]; mov rcx, [manager]; mov rax, [rcx]; add rsp, 28h; jmp [rax+60h]
void* const* manager_of(const std::uint8_t* code) noexcept {
  const auto at = [code](std::size_t operand) {
    std::int32_t offset = 0;
    std::memcpy(&offset, code + operand, sizeof(offset));
    return reinterpret_cast<void* const*>(code + operand + sizeof(offset) + offset);
  };
  if (std::memcmp(code, "\x48\x83\xec\x28\x48\x8b\x0d", 7) || std::memcmp(code + 11, "\x48\x8b\x01\xff\x50\x58\x48\x8b\x0d", 9) ||
      std::memcmp(code + 24, "\x48\x8b\x01\x48\x83\xc4\x28\x48\xff\x60\x60", 11) || at(7) != at(20)) return nullptr;
  return at(7);
}

bool set(std::size_t first, std::size_t count, Call const* to) noexcept {
  auto* place = *static_cast<Call**>(g_manager) + first;
  DWORD old = 0;
  if (!VirtualProtect(place, count * sizeof(Call), PAGE_READWRITE, &old)) return false;
  std::memcpy(place, to, count * sizeof(Call));
  DWORD ignored = 0;
  VirtualProtect(place, count * sizeof(Call), old, &ignored);
  return true;
}

}  // namespace

const char* prepare(HMODULE module, const void* reload_textures) noexcept {
  g_manager = nullptr;
  const auto* code = static_cast<const std::uint8_t*>(reload_textures);
  if (!readable(code, 35, module, true)) return "texture reload entry";
  void* const* place = manager_of(code);
  if (!place) return "texture reload layout";
  if (!readable(place, sizeof(void*), module) || !readable(*place, sizeof(void*))) return "texture manager";
  auto* const* table = *static_cast<void* const* const*>(*place);
  if (!readable(table, (kFirst + kCount) * sizeof(void*), module) ||
      queue_check::rtti_name(reinterpret_cast<std::uintptr_t>(table)) != ".?AVCTextureManager@@")
    return "texture manager type";
  for (std::size_t i = 0; i < kCount; ++i) {
    if (!readable(table[kFirst + i], 1, module, true)) return "texture manager entry";
    g_original[i] = reinterpret_cast<Call>(table[kFirst + i]);
  }
  g_manager = *place;
  return nullptr;
}

Held::Held() noexcept {
  constexpr Call quiet[kCount] = {nothing, nothing, nothing, nothing};
  if (!g_manager || std::memcmp(*static_cast<Call**>(g_manager) + kFirst, g_original, sizeof(g_original))) return;
  active_ = set(kFirst, kCount, quiet);
}

Held::~Held() {
  if (active_ && set(kFirst, kCount, g_original)) g_original[kUnused](g_manager);
}

}  // namespace nl::engine_guard::texture_keep
