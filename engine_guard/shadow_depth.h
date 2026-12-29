// Shadow depth passes that the path tracer never reads.
#pragma once

#include <windows.h>

namespace nl::engine_guard::shadow_depth {

// For each projected light with shadows (a map's own, a flashlight, an add-on's) Source draws the whole world and every
// model once more into a depth texture, up to eight times a frame. The device that RTX had before the switch had no
// such textures. The setting behind it cannot follow the renderer: a change of r_flashlightdepthtexture unloads every
// texture.
//
// The place in CClientShadowMgr's table that holds ComputeShadowDepthTextures, found by the class and by the name the
// function gives the game's profiler. nullptr when the client's code does not have it exactly once.
void** locate(HMODULE client, const char* type = ".?AVCClientShadowMgr@@") noexcept;

}  // namespace nl::engine_guard::shadow_depth
