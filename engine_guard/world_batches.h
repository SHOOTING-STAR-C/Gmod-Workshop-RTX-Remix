// Every surface of a map is drawn, however many share one material.
//
// The engine draws a map's surfaces in groups of one material on one lightmap page, each as one draw from an index buffer
// that holds 32,768 indices. When a single group needs more, Shader_DrawChainsStatic draws neither it nor any group after
// it: "Too many faces with the same material in scene!", a line for developers only. The same happens after 255 changes of
// the vertex buffer. The game stays below both, for it draws what the player can see. RTX has the whole map drawn, so in a
// map with a large area of one material parts of its floors, walls and ceilings were missing (GitHub issue 67).
//
// The one call of that function goes through draw() instead. A group that is too large is handed over in several, cut where
// one of the engine's blocks of 15 surfaces ends, and a long list of groups in several calls. The engine's own list is as it
// was when the call returns.
#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace nl::engine_guard::world_batches {

// CMSurfaceSortList, as Shader_DrawChainsStatic reads it. The same in the public, dev and x86-64 builds.
struct Block {
  std::int16_t next;                 // the group's next block, or -1
  std::int16_t count;                // surfaces in this one, at most 15
  std::uint32_t unused;
  const std::uint8_t* surfaces[15];  // each: flags in its first four bytes, the last of which is its number of vertices
};
struct Group {
  std::int16_t head, tail;  // blocks
  std::uint16_t vertices;
  std::int16_t place;
  std::uint16_t plain_vertices, plain_indices;
  std::uint16_t triangles, surfaces;
};
struct Groups {
  Group** items;
  int allocated, grow, count;
  Group** view;
};
static_assert(sizeof(Block) == 128 && sizeof(Group) == 16 && sizeof(Groups) == 32);
inline constexpr std::size_t kBlockCount = 0x10;  // in the list, whose first member is the pointer to its blocks
inline constexpr std::size_t kGroups = 0x60;      // four of them, one for each sort group
inline constexpr int kSortGroups = 4;
inline constexpr std::uint8_t kDynamic = 0x80;    // a surface that is drawn another way, one after the other

inline constexpr std::uint32_t kMostTriangles = 32768 / 3;
inline constexpr int kMostGroups = 250;
// The first face count at which a 16-bit triangle count can wrap. A face's vertex count is one byte.
inline constexpr std::uint16_t kManySurfaces = UINT16_MAX / (UINT8_MAX - 2) + 1;

// What the engine's function takes: the list, which of the four sort groups, a mode for the depth pass, a material or null.
using Draw = void (*)(void* list, int sort_group, int depth_mode, void* material);
// Draws a sort group with the engine's function, in as many calls as it needs. Returns how many groups were divided.
unsigned draw(Draw engine, void* list, int sort_group, int depth_mode, void* material) noexcept;

// In engine.dll, relative to the image: the one call of Shader_DrawChainsStatic, and the function itself. 0 unless the call,
// both of its messages and each of the places that say how the list is laid out are there exactly once.
struct Match {
  DWORD call = 0, function = 0;
};
using Holds = bool (*)(const std::uint8_t* image, const std::uint8_t* p, std::size_t bytes, bool code);
Match locate(std::span<const std::uint8_t> image, Holds holds, std::span<const RUNTIME_FUNCTION> functions) noexcept;

struct Status {
  bool installed = false;
  std::string reason = "not installed";
  std::uint64_t divided = 0;  // groups drawn in parts so far
};
// Only in a start with the Remix runtime, once for the process: the other copy of this module finds the first one's.
Status install() noexcept;
Status status() noexcept;

}  // namespace nl::engine_guard::world_batches
