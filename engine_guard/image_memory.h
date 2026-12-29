#pragma once
// Whether a stretch of memory can be read, asked before a look at the game's code and tables.
#include <windows.h>

#include <cstddef>
#include <cstdint>

namespace nl::engine_guard::image_memory {

// The entire read has to lie in one region: a span that crosses a protection boundary is declined even if its first
// byte is valid. With a module it has to lie in that image, and `code` asks for executable pages.
inline bool readable(const void* p, std::size_t size, HMODULE module = nullptr, bool code = false,
                     MEMORY_BASIC_INFORMATION* found = nullptr) noexcept {
  constexpr DWORD executable = PAGE_EXECUTE_READ | PAGE_EXECUTE_WRITECOPY | PAGE_EXECUTE_READWRITE;
  constexpr DWORD data = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY;
  MEMORY_BASIC_INFORMATION region{};
  if (!p || !VirtualQuery(p, &region, sizeof(region)) || region.State != MEM_COMMIT ||
      (region.Protect & PAGE_GUARD) || !(region.Protect & (code ? executable : executable | data))) return false;
  if (module && (region.AllocationBase != module || region.Type != MEM_IMAGE)) return false;
  if (found) *found = region;
  const auto offset = reinterpret_cast<std::uintptr_t>(p) - reinterpret_cast<std::uintptr_t>(region.BaseAddress);
  return offset < region.RegionSize && size <= region.RegionSize - offset;
}

}  // namespace nl::engine_guard::image_memory
