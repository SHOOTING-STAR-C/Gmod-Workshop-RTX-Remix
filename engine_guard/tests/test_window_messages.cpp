// Two copies of the game that do not find each other, with this program in the shader API's place.
#include "nl_test.h"
#include "window_messages.h"

namespace {
using namespace nl::engine_guard;

BOOL CALLBACK count(HWND, LPARAM number) {
  ++*reinterpret_cast<int*>(number);
  return TRUE;
}
int windows() {
  int number = 0;
  EnumWindows(&count, reinterpret_cast<LPARAM>(&number));
  return number;
}
}  // namespace

TEST_CASE("windows: the shader API finds no window while a switch reloads the materials") {
  // One window at least, also on an empty desktop.
  const HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, nullptr, nullptr);
  CHECK(window != nullptr);
  void** const place = window_messages::find(GetModuleHandleW(nullptr));
  CHECK(place != nullptr);
  CHECK(windows() > 0);
  {
    const window_messages::Silent quiet(place);
    CHECK(windows() == 0);
    const window_messages::Silent again(place);
    CHECK(windows() == 0);
  }
  CHECK(windows() > 0);
  DestroyWindow(window);
}

namespace {
// The shader API's window as far as the messages go.
struct Api {
  bool released = false;
  int drops = 0, others = 0;
} api;
LRESULT CALLBACK shader_api(HWND window, UINT message, WPARAM wide, LPARAM data) {
  if (message == WM_COPYDATA && data) {
    const auto what = reinterpret_cast<const COPYDATASTRUCT*>(data)->dwData;
    if (what == 0x5e740de0) api.released = true;
    else if (what == 0x5e740de1) api.released = false;
    else if (what == 0x5e740de2) ++api.drops;
    else ++api.others;
  }
  if (message == WM_APP) return 11;
  return DefWindowProcA(window, message, wide, data);
}
void say(HWND window, ULONG_PTR what) {
  COPYDATASTRUCT data{what, 0, nullptr};
  SendMessageW(window, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&data));
}
}  // namespace

TEST_CASE("windows: a release from before is taken back, and a late one is not followed") {
  WNDCLASSA kind{};
  kind.lpfnWndProc = &shader_api;
  kind.lpszClassName = "nl_test_shaderdx8";
  kind.hInstance = GetModuleHandleW(nullptr);
  CHECK(RegisterClassA(&kind) != 0);
  // A second one as after a change of the video mode.
  for (int i = 0; i < 2; ++i) {
    const HWND game = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, nullptr, nullptr);
    const HWND marked = CreateWindowExA(0, kind.lpszClassName, "", WS_CHILD, 0, 0, 1, 1, game, nullptr, kind.hInstance, nullptr);
    CHECK(game && marked);
    SetWindowLongW(marked, GWLP_USERDATA, static_cast<LONG>(0xfeeddead));
    api = {};
    say(marked, 0x5e740de0);
    CHECK(api.released);
    CHECK(window_messages::leave() == 1);
    CHECK(!api.released);
    say(marked, 0x5e740de0);
    say(marked, 0x5e740de2);
    CHECK(!api.released);
    CHECK(api.drops == 0);
    say(marked, 5);
    CHECK(api.others == 1);
    CHECK(SendMessageW(marked, WM_APP, 0, 0) == 11);
    CHECK(window_messages::leave() == 0);
    DestroyWindow(game);
  }
  UnregisterClassA(kind.lpszClassName, kind.hInstance);
}

TEST_CASE("windows: no other copy finds the shader API's window") {
  const HWND game = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, nullptr, nullptr);
  const HWND marked = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1, 1, game, nullptr, nullptr, nullptr);
  const HWND other = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 1, 1, game, nullptr, nullptr, nullptr);
  CHECK(game && marked && other);
  SetWindowLongW(marked, GWLP_USERDATA, static_cast<LONG>(0xfeeddead));
  SetWindowLongW(other, GWLP_USERDATA, 7);
  CHECK(window_messages::leave() == 1);
  CHECK(GetWindowLongW(marked, GWLP_USERDATA) == 0);
  CHECK(GetWindowLongW(other, GWLP_USERDATA) == 7);
  CHECK(window_messages::leave() == 0);
  DestroyWindow(game);
}

TEST_CASE("windows: a module that never looks for windows is left alone") {
  CHECK(window_messages::find(nullptr) == nullptr);
  CHECK(window_messages::find(GetModuleHandleW(L"ntdll.dll")) == nullptr);
  const window_messages::Silent quiet(nullptr);  // nothing to do, nothing to undo
}
