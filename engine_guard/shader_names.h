#pragma once
// Names that only Source's DX8 and DX9 shader libraries know. On the device without shaders that RTX had before the
// renderer switch those libraries were not loaded, and Remix path traces fixed-function draws only.
#include <string_view>

namespace nl::engine_guard::shader_names {

// Shader names differ only in letters, never in their case.
struct Less {
  using is_transparent = void;
  bool operator()(std::string_view a, std::string_view b) const noexcept;
};

// The name without the hardware level it was written for: "Refract" for "Refract_DX90". The whole name without one.
std::string_view base(std::string_view name) noexcept;

// A pass over the screen, or one of the engine's own helpers (depth, stencil, occlusion, video): it keeps its program,
// whose draws stay out of the traced picture. Every other name can belong to a surface of a model or of the world,
// which has to be traced.
bool helper(std::string_view name) noexcept;

}  // namespace nl::engine_guard::shader_names
