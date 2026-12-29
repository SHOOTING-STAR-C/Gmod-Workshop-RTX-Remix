#pragma once
// Source's two material families on the one device: the fixed-function materials that RTX traces, and the programmable
// ones of the game. One copy of this module owns all the hooks for the process: the first that opens in a start.
#include <windows.h>

#include <string>

namespace nl::engine_guard::material_mode {

// `own` asks this copy only; every other command goes to the copy that owns the hooks. `opened`: a game's client realm.
enum class Family : int { unavailable = -1, read = 0, fixed = 1, source = 2, probe = 3, own = 4, opened = 5 };

// What this start can do. "switchable": both families. "fixed": RTX has its materials, and Source's shaders are out of
// reach. "refused": this build of the game gives RTX no materials, so nothing is path traced until the next start.
struct Standing {
  const char* state = "fixed";
  const char* reason = "not asked yet";
};

// Every realm's open calls it on the main thread. The first stage gives path tracing its materials; the second adds the
// live switch and can be refused alone. True when there is something new to say about this start.
enum class Realm { menu, server, client };
bool install(Realm realm) noexcept;
Standing standing() noexcept;
Family request(Family to = Family::read) noexcept;

// Tests only: what the second stage takes from other files and from the engine, all of it tested by itself, and the
// path of the note to the next start.
struct StandIns {
  const char* (*queue)(void* system) = nullptr;  // why queued render calls cannot be run now, or nullptr
  bool (*flush)() = nullptr;
  bool (*(*threading)(void* system))(void*, bool, int) = nullptr;
  void (*(*world_lists)(bool extended))() = nullptr;
  std::wstring note;
};
void use_for_test(const StandIns& stand_ins);
void reset_for_test() noexcept;  // the game's tables as they were, and nothing installed

}  // namespace nl::engine_guard::material_mode
