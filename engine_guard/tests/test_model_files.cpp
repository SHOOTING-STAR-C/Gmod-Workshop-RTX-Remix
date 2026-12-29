// The look for compressed data behind a model file's header, with the game's code in this program.
#include "model_files.h"
#include "nl_test.h"

#include <cstdint>
#include <cstring>
#include <string_view>

#pragma section(".nlcode", execute, read)
namespace {
#define NL_LOOK 0x48, 0x85, 0xc9, 0x74, 0x0b, 0x81, 0x39, 0x4c, 0x5a, 0x4d, 0x41, 0x75, 0x03, 0xb0, 0x01, 0xc3, 0x32, 0xc0, 0xc3
#define NL_PADDING 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc
// The second one has another mark, and is made a second look below.
__declspec(allocate(".nlcode")) alignas(16) std::uint8_t g_code[] = {NL_LOOK, NL_PADDING, NL_LOOK, NL_PADDING};

using Look = bool (*)(const void*);
bool look(const void* data) { return reinterpret_cast<Look>(const_cast<std::uint8_t*>(g_code))(data); }
void put(std::size_t at, std::uint8_t value) {
  DWORD old = 0;
  CHECK(VirtualProtect(g_code + at, 1, PAGE_EXECUTE_READWRITE, &old));
  const_cast<volatile std::uint8_t*>(g_code)[at] = value;
  VirtualProtect(g_code + at, 1, old, &old);
}
}  // namespace

TEST_CASE("model files: nothing is read at the start of a page behind a header") {
  using nl::engine_guard::model_files::install;
  const auto said = [](const char* text, std::string_view expected) { return std::string_view(text) == expected; };
  auto* const pages = static_cast<char*>(VirtualAlloc(nullptr, 3 * 4096, MEM_RESERVE, PAGE_NOACCESS));
  CHECK(pages && VirtualAlloc(pages, 2 * 4096, MEM_COMMIT, PAGE_READWRITE));
  char* const mark = pages + 4096 + 64;
  std::memcpy(mark, "LZMA", 4);
  std::memcpy(pages + 4096, "LZMA", 4);
  CHECK(look(mark) && look(pages + 4096) && !look(mark + 4) && !look(nullptr));

  const auto self = GetModuleHandleW(nullptr);
  CHECK(said(install(self), "two such looks in the model cache"));
  CHECK(look(pages + 4096));
  put(32 + 7, 0x4d);
  // The function that follows begins at once: there is no room for the new test.
  for (const int at : {19, 28}) {
    put(at, 0x90);
    CHECK(said(install(self), "another model cache"));
    CHECK(look(pages + 4096));
    put(at, 0xcc);
  }
  CHECK(said(install(self), "installed"));
  CHECK(look(mark) && !look(mark + 4) && !look(nullptr));
  CHECK(!look(pages + 4096));      // the one price: compressed data that begins exactly there
  CHECK(!look(pages + 2 * 4096));  // no memory
  CHECK(!look(pages + 2 * 4096 - 4));
  CHECK(said(install(self), "installed by the other copy of this module"));
  CHECK(look(mark));
  CHECK(said(install(nullptr), "no model cache"));
  CHECK(said(install(GetModuleHandleW(L"kernel32.dll")), "another model cache"));
  VirtualFree(pages, 0, MEM_RELEASE);
}
