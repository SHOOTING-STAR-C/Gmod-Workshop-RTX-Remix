// What the game's material says about a draw, told to the Remix runtime. See source_material.h.
#include "source_material.h"

#include "image_memory.h"
#include "queue_check.h"  // rtti_name
#include "target_check.h"

#include <windows.h>

#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <string_view>

namespace nl::engine_guard::source_material {
namespace {
using namespace std::string_view_literals;
using Bytes = const std::uint8_t*;

// IShaderAPI: Bind, and the material it keeps, which is also the one that buffered triangles are drawn with.
constexpr std::size_t kBind = 114, kBound = 274;
// IMaterialVar: GetName, GetNameAsSymbol, and the values as the drawing thread sees them.
constexpr std::size_t kName = 1, kSymbol = 2, kDefined = 17, kInt = 26, kFloat = 27;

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

// A material reload can reuse both the parameter array and its objects. Cache the meaning of a
// name's interned symbol, never a parameter's address or position. The draw callback cannot wait.
enum Variable : std::uint8_t { by_alpha, allow_tint, no_tint, dilation, variables, unknown };
constexpr std::array<const char*, variables> kNames{"$blendtintbybasealpha", "$allowdiffusemodulation", "$notint", "$dilation"};
static_assert(std::atomic<std::uint8_t>::is_always_lock_free);
std::array<std::atomic<std::uint8_t>, UINT16_MAX> g_symbols{};  // zero means unseen, 0xffff is not a symbol

Variable classify(const void* variable) noexcept {
  const auto symbol = slot<std::uint16_t (*)(const void*)>(variable, kSymbol)(variable);
  if (symbol == UINT16_MAX) return unknown;
  auto& entry = g_symbols[symbol];
  if (const auto known = entry.load(std::memory_order_relaxed)) return static_cast<Variable>(known - 1);
  const char* const name = slot<const char* (*)(const void*)>(variable, kName)(variable);
  if (!name) return unknown;
  auto kind = unknown;
  if (*name == '$') {
    for (std::size_t i = 0; i < kNames.size(); ++i)
      if (!_stricmp(name, kNames[i])) kind = static_cast<Variable>(i);
  }
  entry.store(static_cast<std::uint8_t>(kind + 1), std::memory_order_relaxed);
  return kind;
}

int answer(const Game& game, rtxmaterial_Draw& draw) noexcept {
  const auto* const material = slot<Bytes (*)(void*)>(game.api, kBound)(game.api);
  if (!material || at<std::uintptr_t>(material, 0) != game.material_table) return 0;
  auto* const params = at<void* const*>(material, game.params);
  const auto count = material[game.count];
  if (!params || !count || count == UINT8_MAX) return 0;
  std::array<const void*, variables> found{};
  for (unsigned i = 0; i < count; ++i) {
    const void* const p = params[i];
    if (!p || at<std::uintptr_t>(p, 0) != game.variable_table) return 0;
    const auto kind = classify(p);
    // SetUndefined leaves the variable in the list. Its old numeric storage no longer describes the material.
    if (kind != unknown && slot<bool (*)(const void*)>(p, kDefined)(p)) found[kind] = p;
  }
  const auto number = [&](Variable v, int without) noexcept {
    const void* const p = found[v];
    return p ? slot<int (*)(const void*)>(p, kInt)(p) : without;
  };
  // As the game's own shader for models chooses, compared in the game with plates of each kind.
  const auto tint = !number(allow_tint, 1) || number(no_tint, 0) ? RTXMATERIAL_TINT_NONE
      : number(by_alpha, 0) ? RTXMATERIAL_TINT_BY_ALPHA : RTXMATERIAL_TINT_ALL;
  // Finish every game read before publishing the answer, including in the exception path.
  if (const void* const p = found[dilation]) draw.pupilDilation = slot<float (*)(const void*)>(p, kFloat)(p);
  draw.tint = tint;
  return 1;
}

std::string_view code_of(std::uintptr_t table, std::size_t index, std::size_t size, HMODULE module) noexcept {
  const auto* const code = reinterpret_cast<const char* const*>(table)[index];
  return image_memory::readable(code, size, module, true) ? std::string_view(code, size) : std::string_view();
}

Game g_game;
int __cdecl describe_draw(rtxmaterial_Draw* draw) { return describe(g_game, draw); }
}  // namespace

// GetBoundMaterial() returns what Bind() keeps: mov rax, [rcx + place]; ret, and in Bind mov rcx, [rcx + place] first and
// mov [rsi + place], rdi last.
bool returns_bound(std::string_view get, std::string_view bind) noexcept {
  if (get.size() < 8 || bind.size() < 0xa3 || get.substr(0, 3) != "\x48\x8b\x81"sv || get[7] != '\xc3') return false;
  const auto place = get.substr(3, 4);
  return bind.substr(0x10, 3) == "\x48\x8b\x89"sv && bind.substr(0x13, 4) == place && bind.substr(0x9c, 3) == "\x48\x89\xbe"sv &&
         bind.substr(0x9f, 4) == place;
}
// The name's symbol, where GetName() and GetNameAsSymbol() read it, and the two values: mov eax, [rbx + ...] or
// movss xmm0, [rbx + ...] before the end of the function.
bool reads_variables(const VariableCode& code) noexcept {
  constexpr auto kEnd = "\x48\x83\xc4\x20\x5b\xc3"sv;  // add rsp, 20h; pop rbx; ret
  // IsDefined tests the low nibble of the type byte against MATERIAL_VAR_TYPE_UNDEFINED (6).
  constexpr auto kDefinedGetter = "\x0f\xb6\x41\x24\x24\x0f\x3c\x06\x0f\x95\xc0\xc3"sv;
  const auto name = code.name, symbol = code.symbol;
  if (!code.defined.starts_with(kDefinedGetter) || name.size() < 0x12 || symbol.size() < 5 ||
      symbol.substr(0, 3) != "\x0f\xb7\x41"sv || symbol[4] != '\xc3' ||
      name.substr(0, 9) != "\x40\x53\x48\x83\xec\x20\x0f\xb7\x59"sv || name[9] != symbol[3] ||
      name.substr(10, 8) != "\xb8\xff\xff\0\0\x66\x3b\xd8"sv) return false;
  const auto ends_with = [&](std::string_view body, std::string_view load) noexcept {
    const auto end = body.find(kEnd);
    return end != body.npos && end >= load.size() && body.substr(end - load.size(), load.size()) == load;
  };
  return ends_with(code.integer, "\x8b\x43\x10"sv) && ends_with(code.real, "\xf3\x0f\x10\x43\x14"sv);
}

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
      queue_check::rtti_name(table) != ".?AVCShaderAPIDx8@@" ||
      !returns_bound(code_of(table, kBound, 8, shaders), code_of(table, kBind, 0xae, shaders)))
    return "the shader API's bound material is not known here (another game build)";
  const auto layout = target_check::find_layout(reinterpret_cast<Bytes>(materials), reinterpret_cast<std::uintptr_t>(materials));
  const auto var = layout.variable_table;
  if (!layout.found() || !image_memory::readable(reinterpret_cast<const void*>(var), (kFloat + 1) * sizeof(void*), materials) ||
      !reads_variables({code_of(var, kName, 0x12, materials), code_of(var, kSymbol, 5, materials),
                        code_of(var, kDefined, 12, materials), code_of(var, kInt, 0x48, materials),
                        code_of(var, kFloat, 0x48, materials)}))
    return "the material's variables are not known here (another game build)";
  to.material_table = layout.material_table;
  to.variable_table = layout.variable_table;
  to.count = layout.count;
  to.params = layout.params;
  return nullptr;
}

const char* install() noexcept try {
  // Both module copies are reopened on later maps. Only retry an unsuccessful installation.
  static std::mutex lock;
  static const char* installed = nullptr;
  std::lock_guard guard(lock);
  if (installed) return installed;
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
    installed = "installed by the other copy of this module";
  } else {
    installed = "installed";
  }
  return installed;
} catch (...) {
  return "material callback registration failed";
}

}  // namespace nl::engine_guard::source_material
