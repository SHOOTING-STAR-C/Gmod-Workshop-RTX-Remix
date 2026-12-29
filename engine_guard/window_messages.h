#pragma once
// This game and other copies of it that run beside it leave each other's resources alone.
//
// The shader API has a hidden window with a mark by which the copies of a Source game on one desktop find each other. A
// copy that starts has the others release all textures and buffers and make them again, and the reload of a renderer
// switch asks them for a part of that. The sender waits for each answer. That is from a time when a graphics card served
// one of them at a time. With RTX it cost a freeze of a second or two and what Lua had painted, ended the other game when
// it had just loaded a map, and held a switch for 71 seconds while the other one was starting (29 December 2026).
//
// The two messages of a start are seconds apart. A game that got the first and not the second goes on without its
// resources: the engine then writes the light of its props over its own data, and the game ends while it loads the map.
#include <windows.h>

#include "slot_hooks.h"

namespace nl::engine_guard::window_messages {

// Takes the mark off this process's windows, so that no other copy finds them. A release that is already on its way is not
// followed, and one from before is taken back. How many windows had the mark. The module stays loaded from then on.
int leave() noexcept;

// Where the module (the shader API) keeps the address of user32's EnumWindows, by which it finds the windows. Null for a
// build that does not import it: then a switch waits as before.
void** find(HMODULE module) noexcept;

// While this lives the module finds no window.
class Silent {
 public:
  explicit Silent(void** place) noexcept;
  ~Silent();
  Silent(const Silent&) = delete;
  Silent& operator=(const Silent&) = delete;

 private:
  slot_hooks::Hook hook_;
  bool active_;
};

}  // namespace nl::engine_guard::window_messages
