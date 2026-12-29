// A model file that is nothing but its header can lie right before memory that cannot be read. See model_files.h.
#include "model_files.h"

#include "image_memory.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace nl::engine_guard::model_files {
namespace {
using image_memory::readable;

// test rcx, rcx; je no; cmp dword ptr [rcx], 'LZMA'; jne no; mov al, 1; ret; no: xor al, al; ret; and the padding
constexpr std::uint8_t kLook[] = {0x48, 0x85, 0xc9, 0x74, 0x0b, 0x81, 0x39, 0x4c, 0x5a, 0x4d, 0x41, 0x75, 0x03, 0xb0, 0x01,
                                  0xc3, 0x32, 0xc0, 0xc3, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc};
// In the padding: test ecx, 0fffh; je no; jmp to the comparison. A null pointer goes to "no" as well.
constexpr std::size_t kPadding = 19;
constexpr std::uint8_t kFirst[] = {0xf7, 0xc1, 0xff, 0x0f, 0x00, 0x00, 0x74, 0xf5, 0xeb, 0xe8};
constexpr std::uint8_t kJump[] = {0xeb, 0x11};  // from the function's start to the padding
static_assert(sizeof(kLook) == kPadding + sizeof(kFirst));

bool original(const std::uint8_t* at) noexcept { return !std::memcmp(at, kLook, sizeof(kLook)); }
bool changed(const std::uint8_t* at) noexcept {
  return !std::memcmp(at, kJump, sizeof(kJump)) && !std::memcmp(at + sizeof(kJump), kLook + sizeof(kJump), kPadding - sizeof(kJump)) &&
         !std::memcmp(at + kPadding, kFirst, sizeof(kFirst));
}
}  // namespace

const char* install(HMODULE module) noexcept {
  const auto base = reinterpret_cast<std::uint8_t*>(module);
  const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
  if (!module || !readable(dos, sizeof(*dos), module) || dos->e_magic != IMAGE_DOS_SIGNATURE) return "no model cache";
  const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
  std::uint8_t* found = nullptr;
  bool done = false;
  const auto* section = IMAGE_FIRST_SECTION(nt);
  for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
    if (!(section->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
    std::uint8_t* const code = base + section->VirtualAddress;
    const std::size_t size = section->Misc.VirtualSize;
    // Functions begin at multiples of 16. Other corrections can have split the section into stretches.
    for (std::size_t at = 0; at + sizeof(kLook) <= size; at += 16) {
      if (at % 4096 == 0 && !readable(code + at, 1, module, true)) {
        at += 4096 - 16;
        continue;
      }
      if (code[at] != kLook[0] && code[at] != kJump[0]) continue;
      if (!readable(code + at, sizeof(kLook), module, true)) continue;
      const bool now = changed(code + at);
      if (!now && !original(code + at)) continue;
      if (found) return "two such looks in the model cache";
      found = code + at;
      done = now;
    }
  }
  if (!found) return "another model cache";
  if (done) return "installed by the other copy of this module";
  DWORD old = 0;
  if (!VirtualProtect(found, sizeof(kLook), PAGE_EXECUTE_READWRITE, &old)) return "the model cache could not be changed";
  // Nothing runs the padding yet. One store then sends the function there, so a thread inside it is not disturbed.
  std::memcpy(found + kPadding, kFirst, sizeof(kFirst));
  FlushInstructionCache(GetCurrentProcess(), found + kPadding, sizeof(kFirst));
  SHORT jump = 0;
  std::memcpy(&jump, kJump, sizeof(jump));
  InterlockedExchange16(reinterpret_cast<volatile SHORT*>(found), jump);
  VirtualProtect(found, sizeof(kLook), old, &old);
  FlushInstructionCache(GetCurrentProcess(), found, sizeof(kLook));
  return "installed";
}

}  // namespace nl::engine_guard::model_files
