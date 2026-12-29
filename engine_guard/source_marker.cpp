// The note that asks the next start for a device without shaders; see source_marker.h.
#include "source_marker.h"

#include "load_eta.h"
#include "nl/json.h"

#include <windows.h>

#include <limits>

namespace nl::engine_guard::source_marker {
namespace {

std::string numbers(const Identity& id) {
  return "\"size\":" + std::to_string(id.size) + ",\"timestamp\":" + std::to_string(id.timestamp) + "}";
}

const json::Value& member(const json::Value& object, std::string_view name) {
  const auto* value = object.find(name);
  if (!value) throw json::Error("missing member");
  return *value;
}
std::uint32_t number(const json::Value& object, std::string_view name) {
  const auto value = member(object, name).as_int(name);
  if (value < 0 || value > std::numeric_limits<std::uint32_t>::max()) throw json::Error("number out of range");
  return static_cast<std::uint32_t>(value);
}
Identity identity(const json::Value& object, std::string_view name) {
  const auto& value = member(object, name);
  return {number(value, "size"), number(value, "timestamp")};
}

}  // namespace

std::optional<Identity> identify(const void* module) noexcept {
  __try {
    const auto* image = static_cast<const std::uint8_t*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
    if (!image || dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 4096) return std::nullopt;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
      return std::nullopt;
    return Identity{nt->OptionalHeader.SizeOfImage, nt->FileHeader.TimeDateStamp};
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return std::nullopt;
  }
}

std::wstring path(const std::wstring& garrysmod) {
  return garrysmod.empty() ? std::wstring() : garrysmod + L"\\data\\native-loader\\source-shaders.json";
}

std::string text(const Note& note) {
  return "{\"schema\":1,\"refused\":true,\"reason\":" + json::quote(note.reason) + ",\"files\":{\"materialsystem.dll\":{" +
         numbers(note.materials) + ",\"shaderapidx9.dll\":{" + numbers(note.api) + "}}\n";
}

std::optional<Note> parse(std::string_view text) noexcept {
  try {
    const auto file = json::parse(text);
    if (member(file, "schema").as_int() != 1 || !member(file, "refused").as_bool()) return std::nullopt;
    const auto& files = member(file, "files");
    return Note{member(file, "reason").as_string(), identity(files, "materialsystem.dll"),
                identity(files, "shaderapidx9.dll")};
  } catch (...) {
    return std::nullopt;
  }
}

// The load history's reader and writer take any small text file: a whole one through a temporary file beside it.
std::optional<Note> read(const std::wstring& path) noexcept {
  try {
    const auto file = overlay::read_history(path);
    return file ? parse(*file) : std::nullopt;
  } catch (...) {
    return std::nullopt;
  }
}

bool write(const std::wstring& path, const Note& note) noexcept {
  try {
    const auto old = read(path);
    if (old && old->materials == note.materials && old->api == note.api) return true;
    return overlay::write_history(path, text(note));
  } catch (...) {
    return false;
  }
}

bool exists(const std::wstring& path) noexcept { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool remove(const std::wstring& path) noexcept {
  if (path.empty() || DeleteFileW(path.c_str())) return true;
  const auto error = GetLastError();
  return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

}  // namespace nl::engine_guard::source_marker
