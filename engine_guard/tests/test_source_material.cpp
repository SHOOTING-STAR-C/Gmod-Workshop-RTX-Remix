// The material of a draw, on stand-ins of the game's shader API, materials and material variables.
#include "nl_test.h"
#include "queue_check.h"
#include "source_material.h"

#include <windows.h>

#include <array>
#include <cmath>
#include <cstring>
#include <deque>
#include <filesystem>
#include <string>
#include <vector>

namespace {
namespace answers = nl::engine_guard::source_material;

// CMaterialVar: a table of functions, a name with its symbol, and a value.
struct Variable {
  void* const* table;
  const char* name;
  int whole;
  float real;
  std::uint16_t symbol;
  bool defined = true;
};
int g_named = 0;
const char* name_of(const Variable* self) {
  ++g_named;
  return self->name;
}
int int_of(const Variable* self) { return self->whole; }
float float_of(const Variable* self) { return self->real; }
std::uint16_t symbol_of(const Variable* self) { return self->symbol; }
bool defined_of(const Variable* self) { return self->defined; }
std::array<void*, 34> variable_table() {
  std::array<void*, 34> table{};
  table[1] = reinterpret_cast<void*>(&name_of);
  table[2] = reinterpret_cast<void*>(&symbol_of);
  table[17] = reinterpret_cast<void*>(&defined_of);
  table[26] = reinterpret_cast<void*>(&int_of);
  table[27] = reinterpret_cast<void*>(&float_of);
  return table;
}
const auto g_variable_table = variable_table();
const std::array<void*, 1> g_material_table{}, g_other_table{};

// CMaterial: its count of variables is one byte.
struct Material {
  const void* table = g_material_table.data();
  std::uint8_t between[0x18]{};
  Variable** params = nullptr;
  std::uint8_t more[0x0b]{};
  std::uint8_t count = 0;
};
struct Api {
  void* const* table;
  void* bound = nullptr;
};
void* bound_of(const Api* self) { return self->bound; }
const auto g_api_table = [] {
  std::vector<void*> table(289);
  table[274] = reinterpret_cast<void*>(&bound_of);
  return table;
}();

struct Scene {
  Api api{g_api_table.data()};
  std::deque<Variable> variables;
  std::vector<Variable*> params;
  Material material;
  answers::Game game{&api, reinterpret_cast<std::uintptr_t>(g_material_table.data()),
                     reinterpret_cast<std::uintptr_t>(g_variable_table.data()), offsetof(Material, count), offsetof(Material, params)};
  explicit Scene(std::initializer_list<Variable> of) {
    for (const auto& variable : of) {
      variables.push_back(variable);
      variables.back().table = g_variable_table.data();
      params.push_back(&variables.back());
    }
    material.params = params.data();
    material.count = static_cast<std::uint8_t>(params.size());
    api.bound = &material;
  }
  int ask(rtxmaterial_Draw& draw) const {
    draw = {sizeof(draw), 77, -1.0f};
    return answers::describe(game, &draw);
  }
  std::uint32_t tint() const {
    rtxmaterial_Draw draw;
    return ask(draw) ? draw.tint : 99;
  }
};
Variable var(const char* name, int whole, float real = 0) {
  static std::uint16_t next = 0;
  return {g_variable_table.data(), name, whole, real, next++};
}
}  // namespace

TEST_CASE("source material: a tint is the whole model's, unless the material gives it to the alpha or to nothing") {
  const auto flags = var("$flags", 0), color = var("$color2", 0);
  CHECK(Scene({flags, color}).tint() == RTXMATERIAL_TINT_ALL);
  CHECK(Scene({flags, color, var("$blendtintbybasealpha", 1)}).tint() == RTXMATERIAL_TINT_BY_ALPHA);
  CHECK(Scene({flags, var("$BlendTintByBaseAlpha", 1), color}).tint() == RTXMATERIAL_TINT_BY_ALPHA);
  CHECK(Scene({flags, color, var("$blendtintbybasealpha", 0)}).tint() == RTXMATERIAL_TINT_ALL);
  CHECK(Scene({flags, var("$allowdiffusemodulation", 0), var("$blendtintbybasealpha", 1)}).tint() == RTXMATERIAL_TINT_NONE);
  CHECK(Scene({flags, var("$allowdiffusemodulation", 1)}).tint() == RTXMATERIAL_TINT_ALL);
  CHECK(Scene({flags, var("$notint", 1)}).tint() == RTXMATERIAL_TINT_NONE);
}

TEST_CASE("source material: the pupil is as wide as the material says, and left alone without a word") {
  rtxmaterial_Draw draw;
  CHECK(Scene({var("$flags", 0), var("$dilation", 1, 0.75f)}).ask(draw) == 1);
  CHECK(draw.pupilDilation == 0.75f);
  CHECK(Scene({var("$flags", 0)}).ask(draw) == 1);
  CHECK(draw.pupilDilation == -1.0f);
}

TEST_CASE("source material: the names are read once, the values each time") {
  Scene scene({var("$flags", 0), var("$blendtintbybasealpha", 1), var("$dilation", 0, 0.25f)});
  g_named = 0;
  CHECK(scene.tint() == RTXMATERIAL_TINT_BY_ALPHA && g_named == 3);
  scene.variables[1].whole = 0;
  scene.variables[2].real = 0.5f;
  rtxmaterial_Draw draw;
  CHECK(scene.ask(draw) == 1 && draw.tint == RTXMATERIAL_TINT_ALL && draw.pupilDilation == 0.5f && g_named == 3);
  // The material was made again: other variables in another place.
  Scene again({var("$notint", 1), var("$flags", 0)});
  scene.material.params = again.params.data();
  scene.material.count = 2;
  CHECK(scene.tint() == RTXMATERIAL_TINT_NONE && g_named == 5);
}

TEST_CASE("source material: undefined variables keep the defaults even when their storage is reused") {
  Scene scene({var("$allowdiffusemodulation", 0), var("$dilation", 0), var("$blendtintbybasealpha", 1), var("$notint", 1)});
  rtxmaterial_Draw draw;
  CHECK(scene.ask(draw) == 1 && draw.tint == RTXMATERIAL_TINT_NONE && draw.pupilDilation == 0.0f);
  for (auto& v : scene.variables) v.defined = false;
  draw = {sizeof(draw), RTXMATERIAL_TINT_BY_ALPHA, 0.5f};
  CHECK(answers::describe(scene.game, &draw) == 1 && draw.tint == RTXMATERIAL_TINT_ALL && draw.pupilDilation == 0.5f);
  scene.variables[2].defined = true;
  CHECK(scene.tint() == RTXMATERIAL_TINT_BY_ALPHA);
  scene.variables[0].defined = true;
  CHECK(scene.tint() == RTXMATERIAL_TINT_NONE);
}

TEST_CASE("source material: what is no material of the known kind gets no answer") {
  Scene scene({var("$flags", 0), var("$notint", 1)});
  rtxmaterial_Draw draw;
  scene.api.bound = nullptr;
  CHECK(scene.ask(draw) == 0 && draw.tint == 77 && draw.pupilDilation == -1.0f);
  scene.api.bound = &scene.material;
  scene.material.table = g_other_table.data();
  CHECK(scene.ask(draw) == 0 && draw.tint == 77);
  scene.material.table = g_material_table.data();
  scene.material.count = 0;
  CHECK(scene.ask(draw) == 0);
  scene.material.count = 2;
  scene.params[1] = nullptr;
  CHECK(scene.ask(draw) == 0);
  scene.params[1] = reinterpret_cast<Variable*>(std::uintptr_t{0x10});  // memory that is not there
  CHECK(scene.ask(draw) == 0);
  scene.material.params = nullptr;
  CHECK(scene.ask(draw) == 0);
  CHECK(answers::describe(scene.game, nullptr) == 0);
  Scene good({var("$flags", 0)});
  draw = {sizeof(draw) - 4, 77, -1.0f};
  CHECK(answers::describe(good.game, &draw) == 0 && draw.tint == 77);
}

TEST_CASE("source material: a material rebuilt at the same addresses gets the new tint and pupil") {
  Scene scene({var("$flags", 0), var("$notint", 1), var("$color2", 0)});
  CHECK(scene.tint() == RTXMATERIAL_TINT_NONE);
  scene.variables[1] = var("$dilation", 0, 0.75f);
  rtxmaterial_Draw draw;
  CHECK(scene.ask(draw) == 1);
  CHECK(draw.tint == RTXMATERIAL_TINT_ALL && draw.pupilDilation == 0.75f);
  // A failed read of a later parameter must leave the whole answer untouched.
  scene.params[1] = nullptr;
  CHECK(scene.ask(draw) == 0 && draw.tint == 77 && draw.pupilDilation == -1.0f);
}

TEST_CASE("source material: a process without the game or the runtime is left alone") {
  answers::Game game;
  CHECK(std::string(answers::look(game)) == "the game's shader API is not loaded");
  CHECK(std::string(answers::install()) == "this start's runtime does not ask");
}

TEST_CASE("source material: the getter and both uses in Bind must refer to the same field") {
  using namespace std::string_view_literals;
  const auto get = "\x48\x8b\x81\x10\x2d\x00\x00\xc3"sv;
  std::string bind(0xae, '\0');
  bind.replace(0x10, 7, "\x48\x8b\x89\x10\x2d\x00\x00"sv);
  bind.replace(0x9c, 7, "\x48\x89\xbe\x10\x2d\x00\x00"sv);
  CHECK(answers::returns_bound(get, bind));
  for (std::size_t i = 0; i < get.size(); ++i) {
    CHECK(!answers::returns_bound(get.substr(0, i), bind));
    std::string changed(get);
    changed[i] ^= 1;
    CHECK(!answers::returns_bound(changed, bind));
  }
  CHECK(!answers::returns_bound(get, bind.substr(0, 0xa2)));
  for (int i : {0x10, 0x13, 0x9c, 0x9f}) {
    auto changed = bind;
    changed[i] ^= 1;
    CHECK(!answers::returns_bound(get, changed));
  }
}

TEST_CASE("source material: every variable getter is checked before it can be called") {
  using namespace std::string_view_literals;
  const answers::VariableCode good{
      "\x40\x53\x48\x83\xec\x20\x0f\xb7\x59\x26\xb8\xff\xff\0\0\x66\x3b\xd8"sv,
      "\x0f\xb7\x41\x26\xc3"sv, "\x0f\xb6\x41\x24\x24\x0f\x3c\x06\x0f\x95\xc0\xc3"sv,
      "\x8b\x43\x10\x48\x83\xc4\x20\x5b\xc3"sv, "\xf3\x0f\x10\x43\x14\x48\x83\xc4\x20\x5b\xc3"sv};
  CHECK(answers::reads_variables(good));
  using Code = answers::VariableCode;
  for (auto member : {&Code::name, &Code::symbol, &Code::defined, &Code::integer, &Code::real}) {
    auto sample = good;
    for (std::size_t i = 0; i < (good.*member).size(); ++i) {
      sample.*member = (good.*member).substr(0, i);
      CHECK(!answers::reads_variables(sample));
      std::string changed(good.*member);
      changed[i] ^= 1;
      sample.*member = changed;
      CHECK(!answers::reads_variables(sample));
    }
  }
}

// NL_ENGINE_DLL also selects the sibling modules. Map their files as data, without executing game code.
TEST_CASE("source material: the installed shader and material libraries match the checked getters") {
  wchar_t path[MAX_PATH]{};
  const auto length = GetEnvironmentVariableW(L"NL_ENGINE_DLL", path, MAX_PATH);
  if (!length) return;
  REQUIRE(length < MAX_PATH);
  const auto folder = std::filesystem::path(path).parent_path();
  const auto matches = [&](const wchar_t* file, std::string_view name, bool shader) {
    const auto handle = LoadLibraryExW((folder / file).c_str(), nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE | LOAD_LIBRARY_AS_DATAFILE);
    if (!handle) return false;
    const auto* image = reinterpret_cast<const std::uint8_t*>(reinterpret_cast<std::uintptr_t>(handle) & ~std::uintptr_t{3});
    const auto& nt = *reinterpret_cast<const IMAGE_NT_HEADERS64*>(image + reinterpret_cast<const IMAGE_DOS_HEADER*>(image)->e_lfanew);
    const auto base = nt.OptionalHeader.ImageBase;
    const auto size = nt.OptionalHeader.SizeOfImage;
    const auto* table = nl::engine_guard::queue_check::find_vtable(image, base, name);
    // The interface returned by ShaderApi030 uses the second vtable, 42 pointer widths after
    // the primary one in all three test images. The live code gets it from CreateInterface.
    if (shader && table) table += 42;
    const auto code = [&](std::size_t slot, std::size_t bytes) -> std::string_view {
      if (!table || reinterpret_cast<const std::uint8_t*>(table + slot + 1) > image + size) return {};
      const auto offset = table[slot] - base;
      if (offset >= size || bytes > size - offset) return {};
      return {reinterpret_cast<const char*>(image + offset), bytes};
    };
    const bool ok = shader ? answers::returns_bound(code(274, 8), code(114, 0xae))
                           : answers::reads_variables({code(1, 0x12), code(2, 5), code(17, 12), code(26, 0x48), code(27, 0x48)});
    FreeLibrary(handle);
    return ok;
  };
  CHECK(matches(L"shaderapidx9.dll", ".?AVCShaderAPIDx8@@", true));
  CHECK(matches(L"materialsystem.dll", ".?AVCMaterialVar@@", false));
}
