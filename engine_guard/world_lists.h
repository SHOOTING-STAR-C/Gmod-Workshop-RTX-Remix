#pragma once
// The game can reuse an idle world list without checking its material sort count. A whole
// material reload must retire those lists before the next frame checks one out.
#include <windows.h>

#include <cstdint>
#include <span>

namespace nl::engine_guard::world_lists {

struct Match {
  DWORD clear = 0;
  DWORD pool = 0;
};

// Each referenced function must have readable executable pages in the same image.
// Addresses in the exception table and result are image-relative.
using IsCode = bool (*)(const std::uint8_t* image, const std::uint8_t* p, std::size_t bytes);
Match locate(std::span<const std::uint8_t> image, IsCode is_code, std::span<const RUNTIME_FUNCTION> functions,
             DWORD factory_rva, bool extended) noexcept;

}  // namespace nl::engine_guard::world_lists
