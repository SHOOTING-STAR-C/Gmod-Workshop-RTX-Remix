#pragma once
// A note to the next start. When this build of the game keeps the engine guard from selecting the fixed materials, a
// device with shaders leaves RTX nothing to trace. The runtime reads the note as it creates its device and then offers
// no shaders, as before the renderer switch: garrysmod/data/native-loader/source-shaders.json. The note counts for
// exactly the two DLLs it names, by the image size and the time stamp in their headers, so a game update ends it.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace nl::engine_guard::source_marker {

struct Identity {
  std::uint32_t size = 0;
  std::uint32_t timestamp = 0;
  bool operator==(const Identity&) const = default;
};
// A loaded module's, from its headers in memory. Nothing for memory that is no such module.
std::optional<Identity> identify(const void* module) noexcept;

struct Note {
  std::string reason;
  Identity materials;  // materialsystem.dll
  Identity api;        // shaderapidx9.dll
  bool operator==(const Note&) const = default;
};

std::wstring path(const std::wstring& garrysmod);  // empty for an empty folder
std::string text(const Note& note);
std::optional<Note> parse(std::string_view text) noexcept;

// The file as a whole, or nothing. write() leaves a note for the same two DLLs alone, whatever its reason.
std::optional<Note> read(const std::wstring& path) noexcept;
bool write(const std::wstring& path, const Note& note) noexcept;
bool exists(const std::wstring& path) noexcept;  // any file, also one that says nothing
bool remove(const std::wstring& path) noexcept;  // true when no file is left

}  // namespace nl::engine_guard::source_marker
