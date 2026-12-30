// What the game's material says about a draw, told to the Remix runtime.
//
// The runtime traces Source's fixed-function draws. Such a draw has a texture and a tint, but the runtime cannot see which
// texels the material wants tinted, nor how wide it opens the pupil of an EyeRefract eye. It used to take the texture's alpha
// for a mask everywhere, as a player's clothes want it ($blendtintbybasealpha), and tinted only spots of a model whose alpha
// means something else (GitHub issue 68). Now it asks (rtxmaterial_api.h, runtime patch 0252), and this module looks at the
// material that the shader API is drawing with.
#pragma once

#include "rtxmaterial_api.h"

#include <cstdint>
#include <string_view>

namespace nl::engine_guard::source_material {

// The game's objects, and where a material keeps its variables (target_check.h).
struct Game {
  void* api = nullptr;  // IShaderAPI
  std::uintptr_t material_table = 0, variable_table = 0;  // the virtual tables of CMaterial and CMaterialVar
  std::uint32_t count = 0, params = 0;
};

// Fills in what the bound material says. 0 when it cannot be told: no material, another class, or memory that is no material.
// On the thread that draws, inside a draw of Direct3D 9.
int describe(const Game& game, rtxmaterial_Draw* draw) noexcept;

// Check the getter bodies without executing game code. Empty or truncated views do not qualify.
struct VariableCode {
  std::string_view name, symbol, defined, integer, real;
};
bool returns_bound(std::string_view get, std::string_view bind) noexcept;
bool reads_variables(const VariableCode& code) noexcept;

// Finds the objects, only where every function that is used has the code it has in the game's three builds. Null when found.
const char* look(Game& to) noexcept;

// Answers the runtime from now on. "installed", or why not.
const char* install() noexcept;

}  // namespace nl::engine_guard::source_material
