// What the game's material says about a draw, told to the Remix runtime. See source_material.h.
#include "source_material.h"

#include "image_memory.h"
#include "queue_check.h"  // rtti_name
#include "target_check.h"

#include <windows.h>

#include <array>
#include <atomic>
#include <cstring>
#include <string_view>

namespace nl::engine_guard::source_material {
namespace {
using namespace std::string_view_literals;
using Bytes = const std::uint8_t*;

// IShaderAPI: Bind, and the material it keeps, which is also the one that buffered triangles are drawn with.
constexpr std::size_t kBind = 114, kBound = 274;
// IMaterialVar: GetName, GetNameAsSymbol, and the values as the drawing thread sees them.
constexpr std::size_t kName = 1, kSymbol = 2, kInt = 26, kFloat = 27;

template <class Fn>
Fn slot(const void* object, std::size_t index) noexcept {
  return reinterpret_cast<Fn>((*static_cast<void* const* const*>(object))[index]);
}
template <class T>
T at(const void* object, std::size_t offset) noexcept {
  T value{};
  std::memcpy(&value, static_cast<Bytes>(object) + offset, sizeof(value));
  return value;
}

// Where a material's variables of interest are in its list, or none.
enum Variable : std::size_t { by_alpha, allow_tint, no_tint, dilation, variables };
constexpr std::array<const char*, variables> kNames{"$blendtintbybasealpha", "$allowdiffusemodulation", "$notint", "$dilation"};
constexpr std::uint8_t none = 0xff;
struct Known {
  const void* material = nullptr;
  void* const* params = nullptr;
  const void *first = nullptr, *last = nullptr;
  std::uint8_t count = 0;
  std::array<std::uint8_t, variables> places{};
  bool same(const Known& other) const noexcept {
    return material == other.material && params == other.params && first == other.first && last == other.last && count == other.count;
  }
};
// The names are compared once for a material. Its variables are made anew as a whole, and then the list is another one.
std::array<Known, 1024> g_known;
SRWLOCK g_lock = SRWLOCK_INIT;

bool find(const Game& game, Known& to) noexcept {
  to.places.fill(none);
  for (std::uint8_t i = 0; i < to.count; ++i) {
    const void* const variable = to.params[i];
    if (!variable || at<std::uintptr_t>(variable, 0) != game.variable_table) return false;
    const char* const name = slot<const char* (*)(const void*)>(variable, kName)(variable);
    if (!name || *name != '$') continue;
    for (std::size_t v = 0; v < variables; ++v)
      if (!_stricmp(name, kNames[v])) to.places[v] = i;
  }
  return true;
}

int answer(const Game& game, rtxmaterial_Draw& draw) noexcept {
  const auto* const material = slot<Bytes (*)(void*)>(game.api, kBound)(game.api);
  if (!material || at<std::uintptr_t>(material, 0) != game.material_table) return 0;
  Known now;
  now.material = material;
  now.params = at<void* const*>(material, game.params);
  now.count = material[game.count];
  if (!now.params || !now.count || now.count == none) return 0;
  now.first = now.params[0];
  now.last = now.params[now.count - 1];
  auto& known = g_known[(reinterpret_cast<std::uintptr_t>(material) >> 4) * 0x9e3779b97f4a7c15ull >> 54];
  AcquireSRWLockExclusive(&g_lock);
  const bool seen = known.same(now);
  if (seen) now.places = known.places;
  ReleaseSRWLockExclusive(&g_lock);
  if (!seen) {
    if (!find(game, now)) return 0;
    AcquireSRWLockExclusive(&g_lock);
    known = now;
    ReleaseSRWLockExclusive(&g_lock);
  }
  const auto variable = [&](Variable v) noexcept -> const void* {
    return now.places[v] == none ? nullptr : now.params[now.places[v]];
  };
  const auto number = [&](Variable v, int without) noexcept {
    const void* const p = variable(v);
    return p ? slot<int (*)(const void*)>(p, kInt)(p) : without;
  };
  // As the game's own shader for models chooses, compared in the game with plates of each kind.
  draw.tint = !number(allow_tint, 1) || number(no_tint, 0) ? RTXMATERIAL_TINT_NONE
      : number(by_alpha, 0) ? RTXMATERIAL_TINT_BY_ALPHA : RTXMATERIAL_TINT_ALL;
  if (const void* const p = variable(dilation)) draw.pupilDilation = slot<float (*)(const void*)>(p, kFloat)(p);
  return 1;
}

std::string_view code_of(const void* table_of, std::size_t index, std::size_t size, HMODULE module) noexcept {
  const auto* const code = slot<const char*>(table_of, index);
  return image_memory::readable(code, size, module, true) ? std::string_view(code, size) : std::string_view();
}

// GetBoundMaterial() returns what Bind() keeps: mov rax, [rcx + place]; ret, and in Bind mov rcx, [rcx + place] first and
// mov [rsi + place], rdi last.
bool returns_bound(void* api, HMODULE module) noexcept {
  const auto get = code_of(api, kBound, 8, module), bind = code_of(api, kBind, 0xae, module);
  if (get.empty() || bind.empty() || get.substr(0, 3) != "\x48\x8b\x81"sv || get[7] != '\xc3') return false;
  const auto place = get.substr(3, 4);
  return bind.substr(0x10, 3) == "\x48\x8b\x89"sv && bind.substr(0x13, 4) == place && bind.substr(0x9c, 3) == "\x48\x89\xbe"sv &&
         bind.substr(0x9f, 4) == place;
}
// The name's symbol, where GetName() and GetNameAsSymbol() read it, and the two values: mov eax, [rbx + ...] or
// movss xmm0, [rbx + ...] before the end of the function.
bool reads_variables(const void* table, HMODULE module) noexcept {
  constexpr auto kEnd = "\x48\x83\xc4\x20\x5b\xc3"sv;  // add rsp, 20h; pop rbx; ret
  const auto name = code_of(&table, kName, 0x12, module), symbol = code_of(&table, kSymbol, 5, module);
  if (name.empty() || symbol.empty() || symbol.substr(0, 3) != "\x0f\xb7\x41"sv || symbol[4] != '\xc3' ||
      name.substr(0, 9) != "\x40\x53\x48\x83\xec\x20\x0f\xb7\x59"sv || name[9] != symbol[3] ||
      name.substr(10, 8) != "\xb8\xff\xff\0\0\x66\x3b\xd8"sv) return false;
  const auto ends_with = [&](std::size_t index, std::string_view load) noexcept {
    const auto code = code_of(&table, index, 0x48, module);
    const auto end = code.find(kEnd);
    return end != code.npos && end > load.size() && code.substr(end - load.size() - 1, load.size()) == load;
  };
  return ends_with(kInt, "\x8b\x43"sv) && ends_with(kFloat, "\xf3\x0f\x10\x43"sv);
}

Game g_game;
int __cdecl describe_draw(rtxmaterial_Draw* draw) { return describe(g_game, draw); }
}  // namespace

int describe(const Game& game, rtxmaterial_Draw* draw) noexcept {
  __try {
    return draw && draw->structSize >= sizeof(*draw) ? answer(game, *draw) : 0;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return 0;
  }
}

const char* look(Game& to) noexcept {
  const auto shaders = GetModuleHandleW(L"shaderapidx9.dll"), materials = GetModuleHandleW(L"materialsystem.dll");
  if (!shaders || !materials) return "the game's shader API is not loaded";
  using Factory = void* (*)(const char*, int*);
  const auto factory = reinterpret_cast<Factory>(GetProcAddress(shaders, "CreateInterface"));
  to.api = factory ? factory("ShaderApi030", nullptr) : nullptr;
  if (!image_memory::readable(to.api, sizeof(void*))) return "the game has no shader API of this version";
  const auto table = at<std::uintptr_t>(to.api, 0);
  if (!image_memory::readable(reinterpret_cast<const void*>(table), (kBound + 1) * sizeof(void*), shaders) ||
      queue_check::rtti_name(table) != ".?AVCShaderAPIDx8@@" || !returns_bound(to.api, shaders))
    return "the shader API's bound material is not known here (another game build)";
  const auto layout = target_check::find_layout(reinterpret_cast<Bytes>(materials), reinterpret_cast<std::uintptr_t>(materials));
  if (!layout.found() || !reads_variables(reinterpret_cast<const void*>(layout.variable_table), materials))
    return "the material's variables are not known here (another game build)";
  to.material_table = layout.material_table;
  to.variable_table = layout.variable_table;
  to.count = layout.count;
  to.params = layout.params;
  return nullptr;
}

const char* install() noexcept {
  static std::atomic<bool> installed{false};
  if (installed.load()) return "installed";
  const auto runtime = GetModuleHandleW(L"d3d9.dll");
  const auto version = runtime ? reinterpret_cast<rtxmaterial_GetApiVersionFn>(GetProcAddress(runtime, "rtxmaterial_GetApiVersion")) : nullptr;
  const auto set = runtime ? reinterpret_cast<rtxmaterial_SetDescribeDrawFn>(GetProcAddress(runtime, "rtxmaterial_SetDescribeDraw")) : nullptr;
  if (!version || !set || version() != RTXMATERIAL_API_VERSION) return "this start's runtime does not ask";
  if (const char* const problem = look(g_game)) return problem;
  // The runtime calls into this module for the rest of the process.
  HMODULE self = nullptr;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                          reinterpret_cast<LPCWSTR>(&describe_draw), &self)) return "this module could not be pinned";
  if (const auto before = set(&describe_draw)) {
    set(before);
    return "installed by the other copy of this module";
  }
  installed.store(true);
  return "installed";
}

}  // namespace nl::engine_guard::source_material
