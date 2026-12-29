#pragma once

#include <cstdint>
#include <windows.h>

namespace nl::engine_guard::raster {

// The loader owns the runtime. Never load a library here. An older package has no switch.
// NativeLoaderRasterV1 also suspends a request between maps without losing the choice. Its return value
// holds flags in the low word followed by the two 16-bit input dimensions.
constexpr std::uint32_t read = 0, request_rtx = 1, request_source = 2, leave_map = 3;
constexpr std::uint32_t prefer_rtx = 4, prefer_source = 5;
// Source's materials follow a request in this session: until they are there the runtime shows no picture made with RTX's
// (runtime patch 0245). An older runtime takes this for a question.
constexpr std::uint32_t materials_follow = 6;
constexpr std::uint64_t active = 1, dlss = 2, fsr = 4, dlfg = 8, fsr_fg = 16, requested = 32, preferred = 64;
// Reported only after a world draw with both 3.0 programs in this visit (runtime patch 0214).
constexpr std::uint64_t observed_sm3 = 128;
using Control = std::uint64_t(__cdecl*)(std::uint32_t);
inline Control control() noexcept {
  const auto library = GetModuleHandleW(L"d3d9.dll");
  return library ? reinterpret_cast<Control>(GetProcAddress(library, "NativeLoaderRasterV1")) : nullptr;
}

using Profile = std::uint32_t(__cdecl*)(std::uint32_t);
inline Profile profile() noexcept {
  const auto library = GetModuleHandleW(L"d3d9.dll");
  return library ? reinterpret_cast<Profile>(GetProcAddress(library, "NativeLoaderSourceProfileV1")) : nullptr;
}

}  // namespace nl::engine_guard::raster
