// The shader API's comparison of a mesh with its material, without its refusal. See mesh_fields.h.
#include "mesh_fields.h"

#include <cstring>
#include <string_view>

namespace nl::engine_guard::mesh_fields {
namespace {
using namespace std::literals;

// mov rcx, rdx; mov rax, r10; shr rcx, 11h; shr rax, 11h; and ecx, 7; and eax, 7; cmp cl, al; jb no
constexpr auto kPictures = "\x48\x8b\xca\x49\x8b\xc2\x48\xc1\xe9\x11\x48\xc1\xe8\x11\x83\xe1\x07\x83\xe0\x07\x3a\xc8\x0f\x82"sv;
// test r10b, r10b; je no; mov rcx, [shader API]
constexpr auto kOthers = "\x45\x84\xd2\x74\x2d\x48\x8b\x0d"sv;
// mov rax, [rcx]; call GetCurrentNumBones(), after the four bytes of the address
constexpr auto kBones = "\x48\x8b\x01\xff\x90\x10\x01\x00\x00"sv;
constexpr std::uint8_t kSame = 0xc9;  // cmp cl, cl: never below
constexpr std::uint8_t kNext = 0;     // the jump leads to the next instruction, taken or not

bool put(std::uint8_t* at, std::uint8_t value) noexcept {
  DWORD old = 0;
  if (!VirtualProtect(at, 1, PAGE_EXECUTE_READWRITE, &old)) return false;
  *const_cast<volatile std::uint8_t*>(at) = value;
  FlushInstructionCache(GetCurrentProcess(), at, 1);
  VirtualProtect(at, 1, old, &old);
  return true;
}
}  // namespace

Places locate(std::span<std::uint8_t> image, IsCode is_code, std::span<const RUNTIME_FUNCTION> functions) noexcept {
  const std::uint8_t *no_pictures = nullptr, *no_others = nullptr;
  Places found;
  for (std::size_t i = 0; i < functions.size(); ++i) {
    const DWORD start = functions[i].BeginAddress;
    DWORD end = functions[i].EndAddress;
    // This function comes in three pieces, each with an entry of its own, and the second one ends inside kOthers.
    while (i + 1 < functions.size() && functions[i + 1].BeginAddress == end) end = functions[++i].EndAddress;
    if (start >= end || end > image.size()) continue;
    auto* const begin = image.data() + start;
    const std::size_t size = end - start;
    if (!is_code(image.data(), begin, size)) continue;
    const std::string_view body(reinterpret_cast<const char*>(begin), size);
    if (const auto at = body.find(kPictures); at != body.npos && at + kPictures.size() + 4 <= size) {
      if (found.pictures || body.find(kPictures, at + 1) != body.npos) return {};
      const auto* const next = begin + at + kPictures.size() + 4;
      std::int32_t distance = 0;
      std::memcpy(&distance, next - 4, sizeof(distance));
      found.pictures = begin + at + kPictures.size() - 3;
      no_pictures = next + distance;
    }
    const auto bones = body.find(kBones);
    if (bones != body.npos && bones >= kOthers.size() + 4 && body.substr(bones - kOthers.size() - 4).starts_with(kOthers)) {
      const auto at = bones - kOthers.size() - 4;
      if (found.others) return {};
      found.others = begin + at + 4;
      no_others = begin + at + 5 + body[at + 4];
    }
  }
  return found && no_pictures == no_others ? found : Places{};
}

bool let_through(const Places& at) noexcept {
  if (!at) return false;
  const std::uint8_t before = *at.pictures;
  if (!put(at.pictures, kSame)) return false;
  if (put(at.others, kNext)) return true;
  put(at.pictures, before);
  return false;
}

}  // namespace nl::engine_guard::mesh_fields
