// The material of a draw, on stand-ins of the game's shader API, materials and material variables.
#include "nl_test.h"
#include "source_material.h"

#include <array>
#include <cmath>
#include <cstring>
#include <deque>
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
};
int g_named = 0;
const char* name_of(const Variable* self) {
  ++g_named;
  return self->name;
}
int int_of(const Variable* self) { return self->whole; }
float float_of(const Variable* self) { return self->real; }
std::array<void*, 34> variable_table() {
  std::array<void*, 34> table{};
  table[1] = reinterpret_cast<void*>(&name_of);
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
Variable var(const char* name, int whole, float real = 0) { return {nullptr, name, whole, real}; }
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

TEST_CASE("source material: a process without the game or the runtime is left alone") {
  answers::Game game;
  CHECK(std::string(answers::look(game)) == "the game's shader API is not loaded");
  CHECK(std::string(answers::install()) == "this start's runtime does not ask");
}
