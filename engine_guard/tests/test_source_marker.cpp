// The note that asks the next start for a device without shaders: its text, which the runtime reads too, and its file.
#include "nl_test.h"
#include "source_marker.h"

#include <windows.h>

#include <fstream>
#include <iterator>
#include <string>

namespace marker = nl::engine_guard::source_marker;
namespace {
const marker::Note kNote{"unknown shader system", {0x2138000, 0x6b11bac8}, {0xdf000, 0x6b11ba79}};
// The runtime (d3d9_source_marker.h) reads all of it.
const std::string kText =
    R"({"schema":1,"refused":true,"reason":"unknown shader system","files":{"materialsystem.dll":{"size":34832384,"timestamp":1796324040},)"
    R"("shaderapidx9.dll":{"size":913408,"timestamp":1796323961}}})" "\n";

std::string contents(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
}  // namespace

TEST_CASE("note to the next start: the text is what the runtime reads") {
  CHECK(marker::text(kNote) == kText);
  const auto read = marker::parse(kText);
  REQUIRE(read.has_value());
  CHECK(*read == kNote);
  auto quoted = kNote;
  quoted.reason = "a \"quoted\" reason\n";
  CHECK(marker::parse(marker::text(quoted)) == quoted);
}

TEST_CASE("note to the next start: anything else says nothing") {
  const auto without = [](std::string text, const std::string& part, const std::string& other) {
    text.replace(text.find(part), part.size(), other);
    return text;
  };
  for (const auto& text : {std::string(), std::string("{}"), kText.substr(0, 60), without(kText, "\"schema\":1", "\"schema\":2"),
                           without(kText, "true", "false"), without(kText, "materialsystem.dll", "other.dll"),
                           without(kText, "34832384", "-1"), without(kText, "34832384", "4294967296"),
                           without(kText, "34832384", "\"34832384\""), without(kText, "\"files\"", "\"modules\"")})
    CHECK(!marker::parse(text));
}

TEST_CASE("note to the next start: a loaded module names itself, other memory does not") {
  const auto* image = reinterpret_cast<const std::uint8_t*>(GetModuleHandleW(nullptr));
  const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image + reinterpret_cast<const IMAGE_DOS_HEADER*>(image)->e_lfanew);
  const auto id = marker::identify(image);
  REQUIRE(id.has_value());
  CHECK(id->size == nt->OptionalHeader.SizeOfImage && id->timestamp == nt->FileHeader.TimeDateStamp);
  const std::uint8_t zeros[4096]{};
  CHECK(!marker::identify(zeros));
  CHECK(!marker::identify(nullptr));
  CHECK(!marker::identify(reinterpret_cast<const void*>(std::uintptr_t{0x10000})));
}

TEST_CASE("note to the next start: written whole, left alone when it is for the same files, and removed") {
  const auto folder = nl::test::scratch_dir("source_marker");
  const auto file = folder / "data" / "native-loader" / "source-shaders.json";
  CHECK(marker::path(folder.native()) == file.native());
  CHECK(marker::path(L"").empty());
  std::filesystem::create_directory(folder / "data");  // the game's; the guard makes the folder in it
  CHECK(!marker::read(file.native()) && !marker::exists(file.native()) && !marker::exists(L""));
  CHECK(marker::write(file.native(), kNote));
  CHECK(contents(file) == kText && marker::exists(file.native()));
  CHECK(marker::read(file.native()) == kNote);

  const auto old = std::filesystem::last_write_time(file) - std::chrono::hours(1);
  std::filesystem::last_write_time(file, old);
  auto other = kNote;
  other.reason = "missing fixed shaders";
  CHECK(marker::write(file.native(), kNote) && marker::write(file.native(), other));
  CHECK(std::filesystem::last_write_time(file) == old);
  other.api.timestamp += 1;  // the game was updated
  CHECK(marker::write(file.native(), other));
  CHECK(marker::read(file.native()) == other);

  CHECK(marker::remove(file.native()));
  CHECK(!std::filesystem::exists(file));
  CHECK(marker::remove(file.native()));  // nothing left to remove
  CHECK(marker::remove(L""));
  CHECK(!marker::write(L"", kNote));
  nl::test::remove_scratch(folder);
}
