// Meshes that Lua made for a material are drawn by both renderers.
//
// Mesh(material) gives a mesh the vertex fields that the material reads at that moment. Before each draw the shader API
// compares the mesh with the bound material, and when a field is missing it draws nothing. RTX's shaders and Source's read
// different fields, so such a mesh would be gone after a switch: imported props, previews, and those of other add-ons. The
// runtime needs no comparison. It reads a missing field as zero, or as white in the fixed pipeline, and without tangents a
// normal map is flat. So from the first switch on only the bone weights are still compared, which the same function does.
#pragma once

#include <windows.h>

#include <cstdint>
#include <span>

namespace nl::engine_guard::mesh_fields {

// Two single bytes in shaderapidx9.dll. Both comparisons end in one place, which answers no. The same code in the public,
// dev and x86-64 builds.
struct Places {
  std::uint8_t* pictures = nullptr;  // the operand of cmp cl, al: the size of the first texture coordinates
  std::uint8_t* others = nullptr;    // the distance of the jump after all the other fields
  explicit operator bool() const noexcept { return pictures && others; }
};
using IsCode = bool (*)(const std::uint8_t* image, const std::uint8_t* p, std::size_t bytes);
// Nothing unless each place is there exactly once and both lead to the same answer.
Places locate(std::span<std::uint8_t> image, IsCode is_code, std::span<const RUNTIME_FUNCTION> functions) noexcept;

// From here on a missing field stops no mesh. Between two frames, on the thread that draws. False when nothing was changed.
bool let_through(const Places& at) noexcept;

}  // namespace nl::engine_guard::mesh_fields
