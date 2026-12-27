// The renderer keeps the one D3D9 device. Only Source's material selection changes between frames.
// Use the shader objects the engine already registered. Never load or unload a shader library here.
#include "material_mode.h"

#include "queue_check.h"
#include "raster_mode.h"
#include "render_recipes.h"
#include "world_lists.h"

#include <atomic>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>

namespace nl::engine_guard::material_mode {
namespace {

using Factory = void* (*)(const char*, int*);
using Int = int (*)(void*);
using Query = bool (*)(void*);
using Find = void* (*)(void*, const char*);
using Begin = void (*)(void*, float);
using ClearLists = void (*)();
using Refresh = void (*)(void*, const char*);
using Log = void (*)(const char*, ...);

struct IgnoreCase {
  bool operator()(const char* a, const char* b) const noexcept { return _stricmp(a, b) < 0; }
};
struct State {
  // Both the names and the IShader instances live in the two pinned shader DLLs.
  std::map<const char*, void*, IgnoreCase> bindings;
  void* hardware = nullptr;
  void* materials = nullptr;
  void* shaders = nullptr;
  Find find = nullptr;
  Int compression = nullptr;
  Query programs = nullptr;
  Query in_frame = nullptr;
  Refresh refresh = nullptr;
  Begin begin = nullptr;
  Log log = nullptr;
  ClearLists clear_lists = nullptr;
  DWORD thread = 0;
  bool can_switch = false;
  bool pending_fixed = true;
  bool changing = false;
  std::atomic<bool> installed{false};
  std::atomic<bool> fixed{false};
};
State g;

void* from(HMODULE dll, const char* version) noexcept {
  const auto factory = dll ? reinterpret_cast<Factory>(GetProcAddress(dll, "CreateInterface")) : nullptr;
  return factory ? factory(version, nullptr) : nullptr;
}

template <class Fn>
Fn slot(void* object, std::size_t index) noexcept {
  return reinterpret_cast<Fn>((*static_cast<void***>(object))[index]);
}

// Check the entire read. A span crossing a protection boundary is declined even
// if its first byte is valid. The interface objects themselves can live on the heap.
bool readable(const void* p, std::size_t size, HMODULE module = nullptr, bool code = false) noexcept {
  constexpr DWORD executable = PAGE_EXECUTE_READ | PAGE_EXECUTE_WRITECOPY | PAGE_EXECUTE_READWRITE;
  constexpr DWORD data = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY;
  MEMORY_BASIC_INFORMATION region{};
  if (!p || !VirtualQuery(p, &region, sizeof(region)) || region.State != MEM_COMMIT ||
      (region.Protect & PAGE_GUARD) || !(region.Protect & (code ? executable : executable | data))) return false;
  if (module && (region.AllocationBase != module || region.Type != MEM_IMAGE)) return false;
  const auto offset = reinterpret_cast<std::uintptr_t>(p) - reinterpret_cast<std::uintptr_t>(region.BaseAddress);
  return offset < region.RegionSize && size <= region.RegionSize - offset;
}
bool in_module(const void* p, HMODULE module, bool code = true, std::size_t size = 1) noexcept {
  return module && readable(p, size, module, code);
}

bool table(void* object, HMODULE dll, const char* type, std::size_t last) {
  if (!readable(object, sizeof(void*))) return false;
  const auto* v = *static_cast<void***>(object);
  return in_module(v, dll, false, (last + 1) * sizeof(void*)) &&
         (!type || queue_check::rtti_name(reinterpret_cast<std::uintptr_t>(v)) == type);
}

bool pin(const void* address) noexcept {
  HMODULE module = nullptr;
  return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                            static_cast<LPCWSTR>(address), &module) != 0;
}

// ShaderDLL004 exposes count and index. DX7 takes precedence over DX6, as in Source's ordinary
// last-library-first walk. Everything without a fixed implementation (including the game's own
// screen filters and depth-write helpers) still resolves with Source's complete stock registry.
bool collect(const wchar_t* name) {
  const auto module = GetModuleHandleW(name);
  auto* library = from(module, "ShaderDLL004");
  if (!table(library, module, ".?AVCShaderDLL@@", 3) || !in_module(slot<void*>(library, 2), module) ||
      !in_module(slot<void*>(library, 3), module) || !pin(module)) return false;
  const int count = slot<Int>(library, 2)(library);
  if (count < 1 || count > 1024) return false;
  const auto at = slot<void* (*)(void*, int)>(library, 3);
  for (int i = 0; i < count; ++i) {
    auto* shader = at(library, i);
    if (!table(shader, module, nullptr, 0) || !in_module(slot<void*>(shader, 0), module)) return false;
    const auto* key = slot<const char* (*)(void*)>(shader, 0)(shader);
    if (!in_module(key, module, false, 256) || !*key || strnlen_s(key, 256) == 256) return false;
    g.bindings[key] = shader;
  }
  return true;
}

void* find_shader(void* self, const char* name) {
  if (self == g.shaders && g.fixed.load(std::memory_order_acquire) && name) {
    const auto& bindings = g.bindings;
    const auto it = bindings.find(name);
    if (it != bindings.end()) return it->second;
  }
  return g.find(self, name);
}

// A model's cached vertex buffers must work with either family. DX7 cannot decode compressed
// vertices. Keep the full device limits, HDR mode and map lightmap allocations across the switch.
int compression(void* self) {
  return self == g.hardware && g.installed.load() ? 0 : g.compression(self);
}
bool supports_programs(void* self) {
  return !(self == g.hardware && g.fixed.load()) && g.programs(self);
}

using Bytes = const std::uint8_t*;
Bytes relative(Bytes operand) noexcept {
  std::int32_t offset = 0;
  std::memcpy(&offset, operand, sizeof(offset));
  const auto next = reinterpret_cast<std::uintptr_t>(operand) + sizeof(offset);
  return reinterpret_cast<Bytes>(next + static_cast<std::uintptr_t>(offset));
}

// Start at IVRenderView::CreateWorldList. Its wrapper calls the current renderer's
// factory. Find the engine's own cleanup for exactly that factory's free-list pool.
ClearLists world_list_cleanup(bool extended) {
  const auto refused = [](const char* part) -> ClearLists {
    if (g.log) g.log("[NativeLoader] World-list check failed at %s\n", part);
    return nullptr;
  };
  const auto engine = GetModuleHandleW(L"engine.dll");
  auto* view = from(engine, "VEngineRenderView014");
  if (!table(view, engine, ".?AVCVRenderView@@", 11)) return refused("render view");
  const auto wrapper = slot<Bytes>(view, 11);
  if (!in_module(wrapper, engine, true, 14) || std::memcmp(wrapper, "\x48\x8b\x0d", 3) ||
      std::memcmp(wrapper + 7, "\x48\x8b\x01\x48\xff\x60\x30", 7)) return refused("world-list entry");
  const auto global = relative(wrapper + 3);
  void* renderer = nullptr;
  if (!in_module(global, engine, false, sizeof(renderer))) return refused("renderer pointer");
  std::memcpy(&renderer, global, sizeof(renderer));
  if (!in_module(renderer, engine, false, sizeof(void*)) || !table(renderer, engine, nullptr, 6)) return refused("renderer interface");
  const auto jump = slot<Bytes>(renderer, 6);
  if (!in_module(jump, engine, true, 5) || *jump != 0xe9) return refused("list factory entry");
  const auto factory = relative(jump + 1);
  if (!in_module(factory, engine)) return refused("list factory");

  const auto image = reinterpret_cast<Bytes>(engine);
  const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
  if (!in_module(dos, engine, false, sizeof(*dos)) || dos->e_magic != IMAGE_DOS_SIGNATURE ||
      dos->e_lfanew < static_cast<LONG>(sizeof(*dos)) || dos->e_lfanew > 0x10000) return refused("image header");
  const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image + dos->e_lfanew);
  if (!in_module(nt, engine, false, sizeof(*nt)) || nt->Signature != IMAGE_NT_SIGNATURE ||
      nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 || nt->FileHeader.SizeOfOptionalHeader < sizeof(nt->OptionalHeader) ||
      nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
      nt->OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_EXCEPTION) return refused("image layout");
  const auto size = nt->OptionalHeader.SizeOfImage;
  const auto dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
  if (!dir.VirtualAddress || !dir.Size || dir.Size % sizeof(RUNTIME_FUNCTION) || dir.VirtualAddress % alignof(RUNTIME_FUNCTION) ||
      dir.Size > size || dir.VirtualAddress > size - dir.Size || !in_module(image + dir.VirtualAddress, engine, false, dir.Size))
    return refused("function directory");
  const auto entries = reinterpret_cast<const RUNTIME_FUNCTION*>(image + dir.VirtualAddress);
  // The pool, its factory, and the cleanup can be on separate mappings. Never
  // assume that a VirtualQuery on the factory describes all of the engine's code.
  const auto executable = [](Bytes base, Bytes p, std::size_t bytes) {
    return in_module(p, reinterpret_cast<HMODULE>(const_cast<std::uint8_t*>(base)), true, bytes);
  };
  const auto match = world_lists::locate({image, size}, executable,
      {entries, dir.Size / sizeof(*entries)}, static_cast<DWORD>(factory - image), extended);
  if (!match.clear || match.pool > size - sizeof(void*) || !in_module(image + match.pool, engine, false, sizeof(void*))) {
    return refused("pool and cleanup");
  }
  return reinterpret_cast<ClearLists>(const_cast<std::uint8_t*>(image + match.clear));
}

void begin_frame(void* self, float time) {
  if (g.installed.load() && g.clear_lists && self == g.materials && g.thread == GetCurrentThreadId() && !g.changing &&
      g.fixed.load() != g.pending_fixed && !g.in_frame(self)) {
    // Only the owner thread before BeginFrame may change material layouts. Do not rebuild from
    // Lua, a draw, a cvar callback or the menu's first in-frame load of this module.
    g.changing = true;
    const auto allow = queue_check::checked_threading(self);
    if (allow && queue_check::flush().ok) {
      const bool fixed = g.pending_fixed;
      const auto start = GetTickCount64();
      const bool threaded = allow(self, false, -1);
      g.fixed.store(fixed, std::memory_order_release);
      // ReloadMaterials(nullptr) uses the engine's release/restore notifications, including
      // MATERIAL_RESTORE_VERTEX_FORMAT_CHANGED. Collision meshes and the map remain live.
      g.refresh(self, nullptr);
      // Idle lists still have the previous lightmap layout. Retire them while the
      // queue is drained, before any worker can reuse one with the new sort IDs.
      g.clear_lists();
      if (threaded) allow(self, true, -1);
      if (g.log) g.log("[NativeLoader] %s materials ready in %llu ms\n",
          fixed ? "Fixed-function RTX" : "Source DX9", GetTickCount64() - start);
    }
    g.changing = false;
  }
  g.begin(self, time);
}

struct Hook {
  void** address;
  void* original;
  void* replacement;
  bool swap(bool install) const noexcept {
    DWORD old = 0;
    if (!VirtualProtect(address, sizeof(void*), PAGE_READWRITE, &old)) return false;
    auto* expected = install ? original : replacement;
    const auto changed = InterlockedCompareExchangePointer(address, install ? replacement : original, expected);
    DWORD ignored = 0;
    VirtualProtect(address, sizeof(void*), old, &ignored);
    return changed == expected;
  }
};
Hook hook(void* object, std::size_t index, void* replacement) noexcept {
  auto* address = *static_cast<void***>(object) + index;
  return {address, *address, replacement};
}

const char* prepare() {
  const auto engine = GetModuleHandleW(L"materialsystem.dll");
  const auto api = GetModuleHandleW(L"shaderapidx9.dll");
  const auto vars = GetModuleHandleW(L"vstdlib.dll");
  const bool modern = from(vars, "VEngineCvar007") != nullptr;
  const auto delta = modern ? 4u : 0u;  // the four extra IAppSystem members on x86-64
  if (!modern && !from(vars, "VEngineCvar004")) return "unsupported engine";
  const auto queue = queue_check::status();
  if (!queue.installed || !queue.queue_flush || !queue.run_check || queue.no_flush) return "queue check unavailable";
  g.log = reinterpret_cast<Log>(GetProcAddress(GetModuleHandleW(L"tier0.dll"), "Msg"));
  g.materials = from(engine, "VMaterialSystem080");
  if (!table(g.materials, engine, ".?AVCMaterialSystem@@", 115 + delta)) return "missing material system";
  if (!queue_check::checked_threading(g.materials)) return "material threading wrapper unavailable";
  const auto pub = from(engine, "ShaderSystem002");
  // ShaderSystem002 is the second interface on this class in both supported ABIs.
  if (!pub || !in_module(pub, engine, false)) return "missing shader system";
  g.shaders = static_cast<unsigned char*>(pub) - sizeof(void*);
  if (!table(g.shaders, engine, ".?AVCShaderSystem@@", 9) || !in_module(slot<void*>(g.shaders, 9), engine))
    return "unknown shader system";
  for (auto i : {14u, 37u, 69u, 115u}) {
    if (!in_module(slot<void*>(g.materials, i + delta), engine)) return "unknown material system";
  }
  // Validate BeginFrame's IsInFrame call and the reload's single-threaded entry on both lines.
  const auto* begin = slot<const unsigned char*>(g.materials, 37 + delta);
  const auto* reload = slot<const unsigned char*>(g.materials, 69 + delta);
  if (!in_module(begin, engine, true, 43) || !in_module(reload, engine, true, 37) ||
      std::memcmp(begin + 14, "\x0f\x28\xf1\xff\x15", 5) ||
      std::memcmp(begin + 37, modern ? "\xff\x90\xb8\x03\x00\x00" : "\xff\x90\x98\x03\x00\x00", 6) ||
      std::memcmp(reload + (modern ? 24 : 31), modern ? "\xff\x90\x08\x04\x00\x00" : "\xff\x90\xe8\x03\x00\x00", 6))
    return "material frame layout changed";
  g.hardware = slot<void* (*)(void*, const char*, int*)>(g.materials, 14 + delta)(
      g.materials, "MaterialSystemHardwareConfig012", nullptr);
  if (!table(g.hardware, api, ".?AVCHardwareConfig@@", 64)) return "missing hardware config";
  for (auto i : {6u, 8u, 32u, 64u}) {
    if (!in_module(slot<void*>(g.hardware, i), api)) return "unknown hardware config";
  }
  // A player can select level 90 on a fully programmable device. Source still
  // allocates HDR lightmaps there. Let the game's DX9 shaders decode them at the
  // chosen level. Never change mat_dxlevel or the player's launch arguments.
  const int level = slot<Int>(g.hardware, 32)(g.hardware);
  const bool dx9 = slot<Query>(g.hardware, 8)(g.hardware);
  const bool sm3 = slot<Query>(g.hardware, 64)(g.hardware);
  g.can_switch = level >= 90 && dx9 && (level < 95 || sm3);
  if (g.log) g.log("[NativeLoader] Source level %d, programmable %d, SM3 %d\n", level, dx9, sm3);
  if (!collect(L"stdshader_dx6.dll") || !collect(L"stdshader_dx7.dll")) return "missing fixed shaders";
  for (const char* name : {"LightmappedGeneric", "VertexLitGeneric", "UnlitGeneric", "Water", "VertexLitGeneric_DX7"}) {
    if (!g.bindings.contains(name)) return "incomplete fixed shader catalog";
  }
  // The painted sky has a baked base texture for capture and a SkyPaint proxy for Source.
  // Only the fixed family needs the baked equivalent of the game's programmable sky.
  g.bindings["g_sky"] = g.bindings.at("UnlitGeneric");
  // Chromium supplies the menu as one transparent texture. Its programmable
  // material has no entry in the fixed catalogs, so it would otherwise be drawn
  // with the stock program while the rest of VGUI uses fixed-function draws.
  g.bindings["g_premultiplied"] = g.bindings.at("UnlitGeneric");
  if (!pin(reinterpret_cast<const void*>(&begin_frame))) return "cannot pin the menu module";
  g.clear_lists = world_list_cleanup(modern);
  if (!g.clear_lists) g.can_switch = false;
  g.find = slot<Find>(g.shaders, 9);
  g.compression = slot<Int>(g.hardware, 6);
  g.programs = slot<Query>(g.hardware, 8);
  g.begin = slot<Begin>(g.materials, 37 + delta);
  g.in_frame = slot<Query>(g.materials, 115 + delta);
  g.refresh = slot<Refresh>(g.materials, 69 + delta);
  g.thread = GetCurrentThreadId();
  const Hook hooks[] = {
      hook(g.hardware, 6, reinterpret_cast<void*>(&compression)),
      hook(g.hardware, 8, reinterpret_cast<void*>(&supports_programs)),
      hook(g.shaders, 9, reinterpret_cast<void*>(&find_shader)),
      hook(g.materials, 37 + delta, reinterpret_cast<void*>(&begin_frame)),
  };
  std::size_t done = 0;
  for (const auto& item : hooks) {
    if (!item.swap(true)) {
      while (done) hooks[--done].swap(false);
      return "could not register renderer callbacks";
    }
    ++done;
  }
  // Without the cache barrier choose fixed shaders for newly loaded materials from
  // the outset. Even the first frame must not attempt a live reload in that case.
  if (!g.clear_lists) g.fixed.store(true);
  g.installed.store(true);
  if (!g.clear_lists) return "fixed materials only: unrecognised world-list cache";
  if (!g.can_switch) return "legacy fixed materials at the selected DirectX level";
  return level >= 95 ? "fixed and SM3 materials available" : "fixed and DX9 materials at the selected DirectX level";
}
}  // namespace

const char* install() noexcept {
  if (g.installed.load()) return "already active";
  try {
    const auto outcome = render_recipes::shader_constants(GetModuleHandleW(L"shaderapidx9.dll"));
    if (outcome != render_recipes::Outcome::applied && outcome != render_recipes::Outcome::already)
      return "shader constant uploads unavailable";
    return prepare();
  } catch (...) {
    return "cannot build shader catalog";
  }
}

// No path, resource, address or arbitrary console command crosses this boundary.
// A request only schedules work for a normal top-level frame on the owning thread.
extern "C" __declspec(dllexport) int NativeLoaderSourceMaterialV1(int command) {
  if (!g.installed.load()) return static_cast<int>(Family::unavailable);
  // Consumers of the live family, including the Model Hotloader, still need the
  // fixed result. Suppress the switch binding itself on a lower-level device.
  if (!g.can_switch && command != static_cast<int>(Family::read)) return static_cast<int>(Family::unavailable);
  if (GetCurrentThreadId() == g.thread) {
    if (command == static_cast<int>(Family::fixed)) g.pending_fixed = true;
    if (command == static_cast<int>(Family::source)) {
      const auto control = raster::control();
      constexpr auto ready = raster::active | raster::requested;
      if (control && (control(raster::read) & ready) == ready) g.pending_fixed = false;
    }
  }
  return static_cast<int>(g.fixed.load() ? Family::fixed : Family::source);
}

}  // namespace nl::engine_guard::material_mode
