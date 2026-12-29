#include "world_lists.h"

#include <cstring>

namespace nl::engine_guard::world_lists {
namespace {
using Bytes = const std::uint8_t*;

// Work in signed 64-bit image offsets. A changed displacement must not wrap to another instruction.
std::int64_t target(Bytes fn, DWORD rva, unsigned operand) noexcept {
  std::int32_t displacement = 0;
  std::memcpy(&displacement, fn + operand, sizeof(displacement));
  return std::int64_t{rva} + operand + 4 + displacement;
}
}  // namespace

Match locate(std::span<const std::uint8_t> image, IsCode is_code, std::span<const RUNTIME_FUNCTION> functions,
             DWORD factory_rva, bool extended) noexcept {
  const auto contains = [&](std::int64_t rva, std::size_t bytes) {
    return is_code && rva > 0 && bytes <= image.size() && static_cast<std::size_t>(rva) <= image.size() - bytes &&
           is_code(image.data(), image.data() + rva, bytes);
  };
  // The factory gets a list from the pool. An initialised list skips BOTH queries of
  // IMaterialSystem::GetNumSortIDs. The two engine ABIs differ by four virtual functions.
  if (!contains(factory_rva, 0xb7)) return {};
  const auto factory = image.data() + factory_rva;
  const auto query = extended ? "\xff\x90\x08\x03\x00\x00" : "\xff\x90\xe8\x02\x00\x00";
  if (std::memcmp(factory + 0x1d, "\x48\x8d\x0d", 3) || factory[0x2f] != 0xe8 ||
      std::memcmp(factory + 0x59, "\x66\x83\xbb\x78\x05\x00\x00\x00\x0f\x85", 10) ||
      std::memcmp(factory + 0x71, query, 6) || std::memcmp(factory + 0x77, "\x48\x8d\x4b\x18", 4) ||
      std::memcmp(factory + 0xaa, query, 6) || std::memcmp(factory + 0xb0, "\x48\x8d\x8b\x20\x01\x00\x00", 7))
    return {};
  const auto pool = target(factory, factory_rva, 0x20);
  const auto pop = target(factory, factory_rva, 0x30);
  if (pool <= 0 || pool > MAXDWORD || static_cast<std::size_t>(pool) >= image.size() ||
      contains(pool, 1) || !contains(pop, 1)) return {};

  Match found;
  for (const auto& entry : functions) {
    const DWORD start = entry.BeginAddress;
    if (entry.EndAddress <= start || entry.EndAddress - start != 0x194 || !contains(start, 0x194)) continue;
    const auto fn = image.data() + start;
    // Require the same pool and pop operation, all four sort groups, then one virtual
    // destruction and a loop back to the next pop. Never guess from proximity or size.
    if (std::memcmp(fn, "\x48\x89\x5c\x24\x18\x48\x89\x6c\x24\x20\x56\x48\x83\xec\x20\x33\xed", 17) ||
        std::memcmp(fn + 0x20, "\x48\x8d\x0d", 3) || target(fn, start, 0x23) != pool ||
        fn[0x27] != 0xe8 || target(fn, start, 0x28) != pop ||
        std::memcmp(fn + 0x2c, "\x84\xc0\x0f\x84", 4) || target(fn, start, 0x30) != start + 0x17f ||
        std::memcmp(fn + 0x140, "\x48\x8d\x4f\x18\xe8", 5) ||
        std::memcmp(fn + 0x149, "\x48\x8d\x8f\x28\x02\x00\x00\xe8", 8) ||
        std::memcmp(fn + 0x155, "\x48\x8d\x8f\x20\x01\x00\x00\xe8", 8) ||
        std::memcmp(fn + 0x161, "\x48\x8d\x8f\x30\x03\x00\x00\xe8", 8) ||
        std::memcmp(fn + 0x16d, "\x48\x8b\x47\x08\x48\x8d\x4f\x08\x8d\x56\x01\xff\x10\xe9", 14) ||
        target(fn, start, 0x17b) != start + 0x16 || fn[0x193] != 0xc3) continue;
    const auto release = target(fn, start, 0x145);
    if (!contains(release, 1) || target(fn, start, 0x151) != release || target(fn, start, 0x15d) != release ||
        target(fn, start, 0x169) != release) continue;
    if (found.clear) return {};
    found = {start, static_cast<DWORD>(pool)};
  }
  return found;
}

}  // namespace nl::engine_guard::world_lists
