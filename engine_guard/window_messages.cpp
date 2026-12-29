// Copies of the game that run side by side leave each other's resources alone. See window_messages.h.
#include "window_messages.h"

#include <cstdint>
#include <cstring>

namespace nl::engine_guard::window_messages {
namespace {
// The same in all builds: the window's user data, and what a WM_COPYDATA is for.
constexpr LONG kMark = static_cast<LONG>(0xfeeddead);
constexpr ULONG_PTR kRelease = 0x5e740de0, kTakeBack = 0x5e740de1, kDrop = 0x5e740de2;

WNDPROC g_original = nullptr;  // the shader API's, one for all its windows

LRESULT CALLBACK filter(HWND window, UINT message, WPARAM wide, LPARAM data) {
  if (message == WM_COPYDATA && data) {
    const auto what = reinterpret_cast<const COPYDATASTRUCT*>(data)->dwData;
    if (what == kRelease || what == kDrop) return 0;
  }
  return (IsWindowUnicode(window) ? CallWindowProcW : CallWindowProcA)(g_original, window, message, wide, data);
}

BOOL CALLBACK unmark(HWND window, LPARAM count) {
  DWORD process = 0;
  GetWindowThreadProcessId(window, &process);
  if (process != GetCurrentProcessId() || GetWindowLongW(window, GWLP_USERDATA) != kMark) return TRUE;
  SetWindowLongW(window, GWLP_USERDATA, 0);
  ++*reinterpret_cast<int*>(count);
  const bool unicode = IsWindowUnicode(window);
  const auto original = (unicode ? GetWindowLongPtrW : GetWindowLongPtrA)(window, GWLP_WNDPROC);
  HMODULE self = nullptr;
  if (!original || original == reinterpret_cast<LONG_PTR>(&filter) ||
      !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                          reinterpret_cast<LPCWSTR>(&filter), &self)) return TRUE;
  g_original = reinterpret_cast<WNDPROC>(original);
  (unicode ? SetWindowLongPtrW : SetWindowLongPtrA)(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&filter));
  // Without a release from before the engine finds nothing to do.
  COPYDATASTRUCT data{kTakeBack, 0, nullptr};
  SendMessageW(window, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&data));
  return TRUE;
}
BOOL CALLBACK unmark_all(HWND window, LPARAM count) {
  unmark(window, count);
  EnumChildWindows(window, &unmark, count);
  return TRUE;
}

BOOL WINAPI none(WNDENUMPROC, LPARAM) { return TRUE; }
}  // namespace

int leave() noexcept {
  int count = 0;
  EnumWindows(&unmark_all, reinterpret_cast<LPARAM>(&count));
  return count;
}

void** find(HMODULE module) noexcept {
  if (!module) return nullptr;
  auto* const base = reinterpret_cast<std::uint8_t*>(module);
  const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
  const auto* headers = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
  const auto& imports = headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
  if (!imports.VirtualAddress) return nullptr;
  for (const auto* library = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + imports.VirtualAddress); library->Name;
       ++library) {
    if (_stricmp(reinterpret_cast<const char*>(base + library->Name), "user32.dll") || !library->OriginalFirstThunk) continue;
    const auto* names = reinterpret_cast<const IMAGE_THUNK_DATA*>(base + library->OriginalFirstThunk);
    auto* const addresses = reinterpret_cast<IMAGE_THUNK_DATA*>(base + library->FirstThunk);
    for (std::size_t i = 0; names[i].u1.AddressOfData; ++i) {
      if (IMAGE_SNAP_BY_ORDINAL(names[i].u1.Ordinal)) continue;
      const auto* name = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + names[i].u1.AddressOfData);
      if (!std::strcmp(name->Name, "EnumWindows")) return reinterpret_cast<void**>(&addresses[i].u1.Function);
    }
  }
  return nullptr;
}

Silent::Silent(void** place) noexcept
    : hook_{place, place ? *place : nullptr, reinterpret_cast<void*>(&none)}, active_(place && hook_.swap(true)) {}

Silent::~Silent() {
  if (active_) hook_.swap(false);
}

}  // namespace nl::engine_guard::window_messages
