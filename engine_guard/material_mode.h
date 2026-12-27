// Live Source material families. The menu copy owns all rendering hooks for the process.
#pragma once

#include <windows.h>

namespace nl::engine_guard::material_mode {

enum class Family : int { unavailable = -1, read = 0, fixed = 1, source = 2, probe = 3 };

// Called only by the server binary when the menu opens, before the first world loads.
const char* install() noexcept;

using Control = int (*)(int);
inline Family request(Family to = Family::read) noexcept {
  const auto mod = GetModuleHandleW(L"gmsv_nlengineguard_win64.dll");
  const auto call = mod ? reinterpret_cast<Control>(GetProcAddress(mod, "NativeLoaderSourceMaterialV1")) : nullptr;
  return call ? static_cast<Family>(call(static_cast<int>(to))) : Family::unavailable;
}

}  // namespace nl::engine_guard::material_mode
