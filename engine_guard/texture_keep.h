// Textures stay on the card while a renderer switch rebuilds Source's materials.
#pragma once

#include <windows.h>

namespace nl::engine_guard::texture_keep {

// ReloadMaterials deletes every texture that no material holds for a moment, reads it from its file again,
// releases all of them once more for a lost device and reads them a second time. What Lua painted into a render
// target is black after that. A switch keeps the device, and a texture's name stands for the same picture in both
// renderers. `reload_textures` is IMaterialSystem::ReloadTextures, whose 35 bytes name the texture manager. Returns
// nullptr when it was recognised, or the reason; without it a switch reads the files as before.
const char* prepare(HMODULE material_dll, const void* reload_textures) noexcept;

// While it lives, the texture manager deletes, releases and restores nothing. It still loads what a material asks for
// under a new name. At its end the textures that no material uses any more go, as after any other reload. Only on the
// engine's own thread, with no work queued.
class Held {
 public:
  Held() noexcept;
  ~Held();
  Held(const Held&) = delete;
  Held& operator=(const Held&) = delete;
  bool active() const noexcept { return active_; }

 private:
  bool active_ = false;
};

}  // namespace nl::engine_guard::texture_keep
