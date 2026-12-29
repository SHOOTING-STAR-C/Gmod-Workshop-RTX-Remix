// Decals keep the place of their light in the lightmaps. See decal_cache.h.
#include "decal_cache.h"

#include <cstddef>
#include <cstring>

namespace nl::engine_guard::decal_cache {
namespace {
constexpr int any = -1;

// R_DecalReSortMaterials, which the engine calls after a reload: for each decal of the pool, sort it by its material.
constexpr int kSort[] = {0x40, 0x57, 0x48, 0x83, 0xec, 0x20, 0xe8, any, any, any, any,  // push rdi; sub rsp, 20h; call
                         0x48, 0x63, 0x3d, any, any, any, any,                          // movsxd rdi, [count]
                         0x48, 0x85, 0xff, 0x7e, 0x2f, 0x48, 0x89, 0x5c, 0x24, 0x30, 0x33, 0xdb, 0x66, 0x90,
                         0x48, 0x8b, 0x05, any, any, any, any,                          // mov rax, [decals]
                         0x48, 0x8b, 0x0c, 0xd8, 0x48, 0x85, 0xc9, 0x74, 0x09,          // mov rcx, [rax + rbx * 8]
                         0x48, 0x8b, 0x51, 0x10, 0xe8, any, any, any, any, 0x48, 0xff, 0xc3, 0x48, 0x3b, 0xdf, 0x7c, 0xdf};
constexpr std::size_t kCount = 14, kDecals = 35;
constexpr DWORD kSortEntry = 0x17, kDropEntry = 0x19;  // what the table of functions says of their first part
// R_DecalUnlink's start: give the blocks of one decal back to the cache.
constexpr int kDrop[] = {0x48, 0x85, 0xc9, 0x0f, 0x84, any, any, any, any, 0x53, 0x48, 0x83, 0xec, 0x20,
                         0x44, 0x0f, 0xb7, 0x49, 0x64, 0x41, 0xb8, 0xff, 0xff, 0x00, 0x00,  // movzx r9d, word [decal + 64h]
                         0x48, 0x89, 0x74, 0x24, 0x30, 0x48, 0x8b, 0xd9, 0x45, 0x3b, 0xc8, 0x74, 0x48,
                         0x4c, 0x8d, 0x15, any, any, any, any, 0x0f, 0x1f, 0x00,            // lea r10, [cache]
                         0x49, 0x63, 0xd1, 0x48, 0xc1, 0xe2, 0x07, 0x42, 0x8b, 0x4c, 0x12, 0x2c,
                         0x42, 0xc7, 0x44, 0x12, 0x4c, 0x01, 0x00, 0x00, 0x00,
                         0x8b, 0x05, any, any, any, any,                                    // mov eax, [first free block]
                         0x42, 0x89, 0x44, 0x12, 0x2c, 0x42, 0xc7, 0x44, 0x12, 0x0c, 0xff, 0xff, 0xff, 0xff,
                         0xff, 0x05, any, any, any, any,                                    // inc [free blocks]
                         0x44, 0x89, 0x0d, any, any, any, any, 0x44, 0x8b, 0xc9, 0x41, 0x3b, 0xc8, 0x75, 0xc2,
                         0x48, 0x8b, 0x4b, 0x10, 0x33, 0xf6, 0xc7, 0x43, 0x62, 0x00, 0x00, 0xff, 0xff};
constexpr std::size_t kCache = 41, kFirst = 71, kFree = 91, kFirstAgain = 98;

// The cache: blocks of four vertices with a number in the unused place of each, and what is free behind the last one.
constexpr std::uint32_t kBlocks = 1024;
constexpr std::size_t kBlock = 128, kEnd = kBlocks * kBlock;
constexpr std::size_t kOwner = 0x0c, kNext = 0x2c, kUnused = 0x4c;
constexpr std::size_t kFreeBlocks = kEnd, kFirstFree = kEnd + 4;
// A decal: the number of its vertices and its first block, two halves of one number that is 0xffff0000 without any.
constexpr std::size_t kVertices = 0x62, kHandle = 0x64;
constexpr int kMostDecals = 65536;

template <std::size_t N>
bool same(const std::uint8_t* code, const int (&pattern)[N]) noexcept {
  for (std::size_t i = 0; i < N; ++i)
    if (pattern[i] != any && code[i] != pattern[i]) return false;
  return true;
}
template <class T>
T get(const std::uint8_t* at) noexcept {
  T value{};
  std::memcpy(&value, at, sizeof(value));
  return value;
}
template <class T>
void put(std::uint8_t* at, T value) noexcept {
  std::memcpy(at, &value, sizeof(value));
}
}  // namespace

Match locate(std::span<const std::uint8_t> image, IsCode is_code, std::span<const RUNTIME_FUNCTION> functions) noexcept {
  const auto target = [&](DWORD function, std::size_t operand) {
    return std::int64_t{function} + static_cast<std::int64_t>(operand) + 4 + get<std::int32_t>(image.data() + function + operand);
  };
  const auto data = [&](std::int64_t rva, std::size_t bytes) {
    return rva > 0 && bytes <= image.size() && rva <= static_cast<std::int64_t>(image.size() - bytes);
  };
  DWORD sort = 0, drop = 0;
  for (const auto& entry : functions) {
    const DWORD start = entry.BeginAddress, size = entry.EndAddress - start;
    const auto is = [&](DWORD first_part, const auto& pattern) {
      return size == first_part && data(start, std::size(pattern)) &&
             is_code(image.data(), image.data() + start, std::size(pattern)) && same(image.data() + start, pattern);
    };
    if (is(kSortEntry, kSort)) {
      if (sort) return {};
      sort = start;
    } else if (is(kDropEntry, kDrop)) {
      if (drop) return {};
      drop = start;
    }
  }
  if (!sort || !drop) return {};
  const auto cache = target(drop, kCache), decals = target(sort, kDecals), count = target(sort, kCount);
  if (!data(cache, kEnd + 8) || !data(decals, sizeof(void*)) || !data(count, sizeof(int)) ||
      target(drop, kFirst) != cache + static_cast<std::int64_t>(kFirstFree) ||
      target(drop, kFirstAgain) != cache + static_cast<std::int64_t>(kFirstFree) ||
      target(drop, kFree) != cache + static_cast<std::int64_t>(kFreeBlocks)) return {};
  return {static_cast<DWORD>(cache), static_cast<DWORD>(decals), static_cast<DWORD>(count)};
}

void forget(std::uint8_t* image, const Match& at) noexcept {
  if (!at.cache) return;
  std::uint8_t* const cache = image + at.cache;
  auto* const* const decals = get<std::uint8_t* const*>(image + at.decals);
  const int count = get<int>(image + at.count);
  if (!decals || count > kMostDecals) return;
  for (int i = 0; i < count; ++i) {
    std::uint8_t* const decal = decals[i];
    if (!decal) continue;
    std::uint32_t block = get<std::uint16_t>(decal + kHandle);
    for (std::uint32_t steps = 0; block < kBlocks && steps < kBlocks; ++steps) {
      std::uint8_t* const vertices = cache + block * kBlock;
      const auto next = get<std::uint32_t>(vertices + kNext);
      put(vertices + kUnused, 1);
      put(vertices + kNext, get<int>(cache + kFirstFree));
      put(vertices + kOwner, -1);
      put(cache + kFreeBlocks, get<int>(cache + kFreeBlocks) + 1);
      put(cache + kFirstFree, block);
      block = next;
    }
    put(decal + kVertices, std::uint32_t{0xffff0000});
  }
}

}  // namespace nl::engine_guard::decal_cache
