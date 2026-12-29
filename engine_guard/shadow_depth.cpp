// Shadow depth passes that the path tracer never reads. See shadow_depth.h.
#include "shadow_depth.h"

#include "image_memory.h"
#include "queue_check.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace nl::engine_guard::shadow_depth {
namespace {
using image_memory::readable;

constexpr char kName[] = "CClientShadowMgr::ComputeShadowDepthTextures";
constexpr std::size_t kEntries = 64;  // the class has 43 in the public, dev and x86-64 builds
constexpr std::size_t kHead = 0x90;   // the name is passed to the profiler in the function's first bytes

// Where the first bytes from `function` on have lea rdx, [name], or nullptr.
const std::uint8_t* names_itself(HMODULE client, const std::uint8_t* function) noexcept {
  if (!readable(function, kHead, client, true)) return nullptr;
  for (std::size_t i = 0; i + 7 <= kHead; ++i) {
    if (function[i] != 0x48 || function[i + 1] != 0x8d || function[i + 2] != 0x15) continue;
    std::int32_t offset = 0;
    std::memcpy(&offset, function + i + 3, sizeof(offset));
    const auto* text = function + i + 7 + offset;
    if (readable(text, sizeof(kName), client) && !std::memcmp(text, kName, sizeof(kName))) return function + i;
  }
  return nullptr;
}

}  // namespace

void** locate(HMODULE client, const char* type) noexcept {
  const auto* table = client ? queue_check::find_vtable(reinterpret_cast<const std::uint8_t*>(client),
                                                        reinterpret_cast<std::uintptr_t>(client), type)
                             : nullptr;
  const std::uintptr_t* found = nullptr;
  const std::uint8_t* place = nullptr;
  for (std::size_t i = 0; table && i < kEntries && readable(table + i, sizeof(*table), client); ++i) {
    const auto* function = reinterpret_cast<const std::uint8_t*>(table[i]);
    if (!readable(function, 1, client, true)) break;
    const auto* at = names_itself(client, function);
    if (!at) continue;
    if (found && (at != place || table[i] == *found)) return nullptr;
    // A short function just before reaches the same place. The nearest one is its owner.
    if (found && table[i] < *found) continue;
    found = table + i;
    place = at;
  }
  return reinterpret_cast<void**>(const_cast<std::uintptr_t*>(found));
}

}  // namespace nl::engine_guard::shadow_depth
