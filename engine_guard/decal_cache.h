// Decals keep the place of their light in the lightmaps.
//
// The engine clips a decal to its surface once and keeps the finished vertices, each with its place in the lightmaps, in a
// cache of 1,024 blocks. A reload of all materials lays the lightmaps out anew: with Source's shaders a wall with a bump
// map has four of them, with the fixed ones it has one. The engine renews its overlays then, and not this cache. So after a
// switch the map's own graffiti and posters and every mark from before it had the light of some other place, mostly none.
#pragma once

#include <windows.h>

#include <cstdint>
#include <span>

namespace nl::engine_guard::decal_cache {

// Image offsets in engine.dll: the cache, the pointer to the array of all decals, and their number. 0 when the two functions
// that use them are not there exactly once, or do not agree with each other. The same code in the public, dev and x86-64
// builds.
struct Match {
  DWORD cache = 0, decals = 0, count = 0;
};
using IsCode = bool (*)(const std::uint8_t* image, const std::uint8_t* p, std::size_t bytes);
Match locate(std::span<const std::uint8_t> image, IsCode is_code, std::span<const RUNTIME_FUNCTION> functions) noexcept;

// Drops the finished vertices of every decal, by the steps with which the engine removes one from the cache. It makes them
// again at the next draw. Between two frames, on the thread that draws.
void forget(std::uint8_t* image, const Match& at) noexcept;

}  // namespace nl::engine_guard::decal_cache
