// Every surface of a map is drawn, however many share one material. See world_batches.h.
#include "world_batches.h"

#include "guard.h"  // allocate_near
#include "image_memory.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <string_view>
#include <vector>

namespace nl::engine_guard::world_batches {
namespace {
using namespace std::string_view_literals;

// What a call changes in the engine's list, put back in the order it was changed.
struct Work {
  struct Cut {
    std::int16_t* next;
    std::int16_t was;
  };
  struct Divided {
    int at;  // in the list
    std::size_t first, count;
  };
  std::vector<Cut> cuts;
  std::vector<Group> parts;
  std::vector<Divided> divided;
  std::vector<Group*> order;
  void clear() noexcept {
    cuts.clear();
    parts.clear();
    divided.clear();
    order.clear();
  }
};

// Cuts one group into parts of at most kMostTriangles. The engine's numbers have to be those of the surfaces found.
bool divide(Block* blocks, int block_count, const Group& whole, Work& work) {
  const auto cuts = work.cuts.size(), parts = work.parts.size();
  std::uint32_t all_triangles = 0, all_surfaces = 0, here = 0, surfaces = 0;
  Group part = whole;
  const auto finish = [&] {
    // Each face has two more vertices than triangles. One part has at most 3 * kMostTriangles vertices.
    part.vertices = static_cast<std::uint16_t>(here + 2 * surfaces);
    part.triangles = static_cast<std::uint16_t>(here);
    part.surfaces = static_cast<std::uint16_t>(surfaces);
    work.parts.push_back(part);
    here = surfaces = 0;
  };
  Block* last = nullptr;
  bool sound = true;
  int steps = 0;
  for (int at = whole.head; at >= 0;) {
    if (at >= block_count || ++steps > block_count || blocks[at].count < 1 || blocks[at].count > 15) {
      sound = false;
      break;
    }
    Block& block = blocks[at];
    std::uint32_t more = 0;
    for (int i = 0; i < block.count; ++i) {
      const auto* face = block.surfaces[i];
      if (!face || face[3] < 3) {
        sound = false;
        break;
      }
      more += face[3] - 2u;
    }
    if (!sound) break;
    if (surfaces && here + more > kMostTriangles) {
      part.tail = static_cast<std::int16_t>(last - blocks);
      finish();
      work.cuts.push_back({&last->next, last->next});
      part.head = static_cast<std::int16_t>(at);
    }
    here += more;
    surfaces += static_cast<std::uint32_t>(block.count);
    all_triangles += more;
    all_surfaces += static_cast<std::uint32_t>(block.count);
    last = &block;
    at = block.next;
  }
  if (sound && last && last->next == -1 && last - blocks == whole.tail &&
      static_cast<std::uint16_t>(all_triangles) == whole.triangles &&
      static_cast<std::uint16_t>(all_surfaces) == whole.surfaces) {
    if (parts != work.parts.size()) {
      part.tail = whole.tail;
      finish();
    }
    return true;
  }
  work.cuts.resize(cuts);
  work.parts.resize(parts);
  return false;
}

bool prepare(void* list, const Groups& groups, Work& work) {
  auto* const blocks = *static_cast<Block**>(list);
  const int block_count = *reinterpret_cast<const int*>(static_cast<const std::uint8_t*>(list) + kBlockCount);
  if (!blocks || block_count <= 0) return false;
  for (int i = 0; i < groups.count; ++i) {
    if (!groups.items[i]) return false;
    const Group& group = *groups.items[i];
    if (group.triangles <= kMostTriangles && group.surfaces && group.surfaces < kManySurfaces) continue;
    if (group.head < 0 || group.head >= block_count || blocks[group.head].count < 1 ||
        !blocks[group.head].surfaces[0] || (blocks[group.head].surfaces[0][0] & kDynamic)) continue;
    const auto first = work.parts.size();
    if (!divide(blocks, block_count, group, work)) continue;
    const auto count = work.parts.size() - first;
    if (count > 1) work.divided.push_back({i, first, count});
    else work.parts.resize(first);
  }
  if (work.divided.empty() && groups.count <= kMostGroups) return false;
  work.order.reserve(static_cast<std::size_t>(groups.count) + work.parts.size());
  auto next = work.divided.begin();
  for (int i = 0; i < groups.count; ++i) {
    if (next == work.divided.end() || next->at != i) {
      work.order.push_back(groups.items[i]);
      continue;
    }
    for (std::size_t part = 0; part < next->count; ++part) work.order.push_back(&work.parts[next->first + part]);
    ++next;
  }
  return true;
}

// Only preparation reads unfamiliar lists. Keep SEH out of the vector-owning code and the engine call.
// The outer C++ handler remains responsible for allocation failures.
bool try_prepare(void* list, const Groups& groups, Work& work) {
  __try {
    return groups.items && groups.count > 0 && prepare(list, groups, work);
  } __except ((GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION || GetExceptionCode() == EXCEPTION_IN_PAGE_ERROR)
                  ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
    return false;
  }
}

Work g_work;
std::atomic_flag g_working;  // one thread draws the world; a call inside another one goes to the engine as it is
}  // namespace

unsigned draw(Draw engine, void* list, int sort_group, int depth_mode, void* material) noexcept {
  if (!list || sort_group < 0 || sort_group >= kSortGroups || g_working.test_and_set(std::memory_order_acquire)) {
    engine(list, sort_group, depth_mode, material);
    return 0;
  }
  auto& groups = reinterpret_cast<Groups*>(static_cast<std::uint8_t*>(list) + kGroups)[sort_group];
  bool in_parts = false;
  g_work.clear();
  try {
    in_parts = try_prepare(list, groups, g_work);
  } catch (...) {
  }
  unsigned divided = 0;
  if (!in_parts) {
    engine(list, sort_group, depth_mode, material);
  } else {
    divided = static_cast<unsigned>(g_work.divided.size());
    const Groups was = groups;
    for (const auto& cut : g_work.cuts) *cut.next = -1;
    for (std::size_t at = 0; at < g_work.order.size(); at += kMostGroups) {
      groups.items = g_work.order.data() + at;
      groups.count = static_cast<int>(std::min<std::size_t>(kMostGroups, g_work.order.size() - at));
      engine(list, sort_group, depth_mode, material);
    }
    groups = was;
    for (const auto& cut : g_work.cuts) *cut.next = cut.was;
  }
  g_working.clear(std::memory_order_release);
  return divided;
}

namespace {
constexpr int any = -1;
// mov rax, [rcx]; lea rdx, "Shader_DrawChainsStatic"; call [rax + 10h]; add r14, 18h; mov r9, r12; mov rcx, r14;
// mov r8d, ebp; mov edx, r13d; call Shader_DrawChainsStatic
constexpr int kCall[] = {0x48, 0x8b, 0x01, 0x48, 0x8d, 0x15, any, any, any, any, 0xff, 0x50, 0x10, 0x49, 0x83, 0xc6, 0x18,
                         0x4d, 0x8b, 0xcc, 0x49, 0x8b, 0xce, 0x44, 0x8b, 0xc5, 0x41, 0x8b, 0xd5, 0xe8, any, any, any, any};
constexpr std::size_t kName = 6, kTarget = 30;
constexpr auto kDrawStatic = "Shader_DrawChainsStatic\0"sv;
constexpr auto kFaces = "Too many faces with the same material in scene!\n\0"sv;
constexpr auto kChanges = "Too many vertex format changes in frame, whole world not rendered\n\0"sv;
// The group's triangles, times three: movzx eax, word ptr [group + 0ch]; lea r12d, [rax + rax * 2]
constexpr int kTriangles[] = {0x41, 0x0f, 0xb7, any, 0x0c, 0x44, 0x8d, 0x24, 0x40};
// The first surface's flags: mov rsi, rax; test byte ptr [rax], 80h
constexpr int kFlags[] = {0x48, 0x8b, 0xf0, 0xf6, 0x00, 0x80};
// A surface's indices are written by a function of its own: movzx r11d, byte ptr [surface + 3]; ...; sub r11d, 2
constexpr int kIndices[] = {0x44, 0x0f, 0xb6, 0x5a, 0x03, 0x44, 0x0f, 0xb7, 0x4a, 0x18, 0x41, 0x83, 0xeb, 0x02};
// The first surface of a group: ...; shl rcx, 7; mov rax, [rcx + rax + 8]; ret
constexpr int kFirst[] = {0x48, 0xc1, 0xe1, 0x07, 0x48, 0x8b, 0x44, 0x01, 0x08, 0xc3};
constexpr std::size_t kFirstReach = 0x20;

template <std::size_t N>
bool same(const std::uint8_t* code, const int (&pattern)[N]) noexcept {
  for (std::size_t i = 0; i < N; ++i)
    if (pattern[i] != any && code[i] != pattern[i]) return false;
  return true;
}
template <std::size_t N>
int times(std::span<const std::uint8_t> code, const int (&pattern)[N]) noexcept {
  int found = 0;
  for (std::size_t i = 0; i + N <= code.size(); ++i) found += same(code.data() + i, pattern);
  return found;
}
}  // namespace

Match locate(std::span<const std::uint8_t> image, Holds holds, std::span<const RUNTIME_FUNCTION> functions) noexcept {
  const auto inside = [&](std::int64_t rva, std::size_t bytes, bool code) {
    return rva > 0 && bytes <= image.size() && rva <= static_cast<std::int64_t>(image.size() - bytes) &&
           holds(image.data(), image.data() + rva, bytes, code);
  };
  const auto target = [&](std::size_t operand) {  // of a call, or an address relative to the next instruction
    std::int32_t distance = 0;
    std::memcpy(&distance, image.data() + operand, sizeof(distance));
    return static_cast<std::int64_t>(operand) + 4 + distance;
  };
  const auto is_text = [&](std::int64_t rva, std::string_view text) {
    return inside(rva, text.size(), false) && !std::memcmp(image.data() + rva, text.data(), text.size());
  };
  const auto body = [&](const RUNTIME_FUNCTION& entry) -> std::span<const std::uint8_t> {
    const DWORD start = entry.BeginAddress;
    if (entry.EndAddress <= start || !inside(start, entry.EndAddress - start, true)) return {};
    return image.subspan(start, entry.EndAddress - start);
  };

  Match found;
  for (const auto& entry : functions) {
    const auto code = body(entry);
    for (std::size_t i = 0; i + std::size(kCall) <= code.size(); ++i) {
      const std::size_t at = entry.BeginAddress + i;
      if (!same(code.data() + i, kCall) || !is_text(target(at + kName), kDrawStatic)) continue;
      const auto function = target(at + kTarget);
      if (found.call || function <= 0 || function > MAXDWORD) return {};
      found = {static_cast<DWORD>(at + kTarget - 1), static_cast<DWORD>(function)};
    }
  }
  const auto entry = std::ranges::find(functions, found.function, &RUNTIME_FUNCTION::BeginAddress);
  if (!found.call || entry == functions.end()) return {};
  const auto code = body(*entry);
  if (times(code, kTriangles) != 1 || times(code, kFlags) != 1) return {};
  int faces = 0, changes = 0, indices = 0, first = 0;
  bool sort_groups = false;
  for (std::size_t i = 0; i + 7 <= code.size(); ++i) {
    const std::size_t at = found.function + i;
    if (code[i] == 0x48 && code[i + 1] == 0x8d && code[i + 2] == 0x0d) {  // lea rcx, ...
      const auto text = target(at + 3);
      faces += is_text(text, kFaces);
      changes += is_text(text, kChanges);
    } else if (code[i] == 0xe8) {
      const auto called = target(at + 1);
      if (inside(called, std::size(kIndices), true)) indices += same(image.data() + called, kIndices);
      if (inside(called, kFirstReach, true)) {
        const auto start = image.subspan(static_cast<std::size_t>(called), kFirstReach);
        first += times(start, kFirst) == 1 && start[start[0] == 0x48 ? 3 : 2] == 0x02;  // movsx, word ptr [rdx]
      }
    } else if ((code[i] & 0xfe) == 0x48 && code[i + 1] == 0x83 && (code[i + 2] & 0xf8) == 0xc0 && code[i + 3] == 3) {
      // The sort group's place in the list: add register, 3; ...; shl register, 5
      const std::uint8_t shift[] = {code[i], 0xc1, static_cast<std::uint8_t>(code[i + 2] | 0x20), 5};
      const auto next = code.subspan(i, std::min<std::size_t>(code.size() - i, 0x30));
      sort_groups |= !std::ranges::search(next, shift).empty();
    }
  }
  return faces == 1 && changes == 1 && indices == 1 && first == 2 && sort_groups ? found : Match{};
}

namespace {
std::mutex g_install;
Status g_status;  // under g_install
std::atomic<std::uint64_t> g_divided{0};
std::atomic<bool> g_owns{false};
Draw g_engine = nullptr;  // set before the call changes
// The other copy's count, when it was first: the client and the server module are two images in one process.
using Owner = std::int64_t (*)();
Owner g_owner = nullptr;  // under g_install

using Msg = void (*)(const char*, ...);
void hook(void* list, int sort_group, int depth_mode, void* material) {
  const unsigned divided = draw(g_engine, list, sort_group, depth_mode, material);
  if (!divided || g_divided.fetch_add(divided, std::memory_order_relaxed)) return;
  const auto tier0 = GetModuleHandleW(L"tier0.dll");
  if (const auto msg = tier0 ? reinterpret_cast<Msg>(GetProcAddress(tier0, "Msg")) : nullptr)
    msg("[NativeLoader] This map has more surfaces of one material than the game draws at once. They are drawn in parts "
        "(engine guard, ADR 0662).\n");
}

HMODULE module_at(const void* address, DWORD flag) noexcept {
  HMODULE module = nullptr;
  flag |= GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS;
  return GetModuleHandleExW(flag, static_cast<LPCWSTR>(address), &module) ? module : nullptr;
}

Owner other_copy() noexcept {
  const auto self = module_at(reinterpret_cast<const void*>(&hook), GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT);
  for (const wchar_t* name : {L"gmcl_nlengineguard_win64.dll", L"gmsv_nlengineguard_win64.dll"}) {
    const auto module = GetModuleHandleW(name);
    if (!module || module == self) continue;
    const auto owner = reinterpret_cast<Owner>(GetProcAddress(module, "nl_engine_guard_world_batches_v1"));
    if (owner && owner() >= 0) return owner;
  }
  return nullptr;
}

bool in_module(const std::uint8_t* image, const std::uint8_t* p, std::size_t bytes, bool code) {
  return image_memory::readable(p, bytes, reinterpret_cast<HMODULE>(const_cast<std::uint8_t*>(image)), code);
}

// One store for the whole instruction, so another thread never sees half of it.
bool redirect(std::uint8_t* call, const void* to) noexcept {
  const auto at = reinterpret_cast<std::uintptr_t>(call), word = at & ~std::uintptr_t{7};
  const auto distance = reinterpret_cast<std::intptr_t>(to) - static_cast<std::intptr_t>(at + 5);
  if (at - word > 3 || distance < INT32_MIN || distance > INT32_MAX) return false;
  auto* const place = reinterpret_cast<volatile LONG64*>(word);
  DWORD old = 0;
  if (!VirtualProtect(reinterpret_cast<void*>(word), 8, PAGE_EXECUTE_READWRITE, &old)) return false;
  const LONG64 before = *place;
  LONG64 after = before;
  const auto relative = static_cast<std::int32_t>(distance);
  std::memcpy(reinterpret_cast<std::uint8_t*>(&after) + (at - word) + 1, &relative, sizeof(relative));
  const bool done = InterlockedCompareExchange64(place, after, before) == before;
  VirtualProtect(reinterpret_cast<void*>(word), 8, old, &old);
  FlushInstructionCache(GetCurrentProcess(), call, 5);
  return done;
}

const char* install_locked() {
  if (std::wcsstr(GetCommandLineW(), L"-nl_world_batches_off")) return "off for this start (-nl_world_batches_off)";
  const auto d3d9 = GetModuleHandleW(L"d3d9.dll");
  if (!d3d9 || !GetProcAddress(d3d9, "remixapi_InitializeLibrary")) return "not a Remix start";
  if ((g_owner = other_copy()) != nullptr) return nullptr;
  auto* const image = reinterpret_cast<std::uint8_t*>(GetModuleHandleW(L"engine.dll"));
  if (!image) return "engine.dll is not loaded";
  const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image + reinterpret_cast<const IMAGE_DOS_HEADER*>(image)->e_lfanew);
  const auto table = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
  const auto* functions = reinterpret_cast<const RUNTIME_FUNCTION*>(image + table.VirtualAddress);
  const auto match = locate({image, nt->OptionalHeader.SizeOfImage}, &in_module, {functions, table.Size / sizeof(*functions)});
  if (!match.call) return "the engine's drawing of the map is not known here (another game build)";
  // The call leads into this module for the rest of the process.
  if (!module_at(reinterpret_cast<const void*>(&hook), GET_MODULE_HANDLE_EX_FLAG_PIN)) return "this module could not be pinned";
  auto* const stub = static_cast<std::uint8_t*>(allocate_near(reinterpret_cast<std::uintptr_t>(image + match.call)));
  if (!stub) return "no memory within reach of engine.dll";
  g_engine = reinterpret_cast<Draw>(image + match.function);
  std::array<std::uint8_t, 12> jump{0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xe0};  // mov rax, hook; jmp rax
  const auto address = reinterpret_cast<std::uintptr_t>(&hook);
  std::memcpy(jump.data() + 2, &address, sizeof(address));
  std::memcpy(stub, jump.data(), jump.size());
  DWORD old = 0;
  if (!VirtualProtect(stub, 4096, PAGE_EXECUTE_READ, &old) || !FlushInstructionCache(GetCurrentProcess(), stub, jump.size()) ||
      !redirect(image + match.call, stub)) {
    VirtualFree(stub, 0, MEM_RELEASE);
    return "the engine's call could not be changed";
  }
  g_owns.store(true);
  return nullptr;
}

Status fill() {
  Status out = g_status;
  const std::int64_t other = g_owner ? g_owner() : 0;
  out.divided = g_owner ? static_cast<std::uint64_t>(std::max<std::int64_t>(other, 0)) : g_divided.load(std::memory_order_relaxed);
  return out;
}
}  // namespace

// For the other copy of this module: the groups divided so far, or -1 when this copy did not change the call.
extern "C" __declspec(dllexport) std::int64_t nl_engine_guard_world_batches_v1() noexcept {
  return g_owns.load() ? static_cast<std::int64_t>(g_divided.load(std::memory_order_relaxed)) : -1;
}

Status install() noexcept {
  try {
    std::lock_guard lock(g_install);
    if (!g_status.installed) {
      const char* const problem = install_locked();
      g_status.installed = !problem;
      g_status.reason = problem ? problem : g_owner ? "installed by the other copy of this module" : "installed";
    }
    return fill();
  } catch (...) {
    return {};
  }
}

Status status() noexcept {
  try {
    std::lock_guard lock(g_install);
    return fill();
  } catch (...) {
    return {};
  }
}

}  // namespace nl::engine_guard::world_batches
