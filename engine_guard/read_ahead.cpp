// What a renderer switch reads again from a packed map is unpacked ahead, by several threads. See read_ahead.h.
#include "read_ahead.h"

#include "image_memory.h"
#include "queue_check.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <vector>

namespace nl::engine_guard::read_ahead {
namespace {
using namespace std::chrono_literals;
using namespace std::string_view_literals;
using Clock = std::chrono::steady_clock;
using Data = std::shared_ptr<char[]>;
using image_memory::readable;

// CZipPackFile, the archive: read at a place that belongs to one of its files, and the name of a file.
using Read = int (*)(void* archive, int file, void* to, int room, int bytes, std::int64_t at);
using Name = bool (*)(void* archive, int file, char* to, int room);
constexpr std::size_t kRead = 7, kName = 8, kFunctions = 12;

// IBaseFileSystem, the same in the public, dev and x86-64 builds.
constexpr std::size_t kReadFile = 0, kOpen = 2, kClose = 3, kSize = 7, kLast = 7;

// A file in the archive's list. The method is the one of the ZIP format.
struct Packed {
  std::uint32_t start, size, packed, hash;
  std::uint16_t preload, unknown, method, unused;
  std::uint64_t name;
};
static_assert(sizeof(Packed) == 32);
constexpr std::uint16_t kLzma = 14;

constexpr std::uint32_t kWorth = 64 << 10;             // a texture below this is not worth a thread
constexpr auto kPatience = 10s;

enum class Is : std::uint8_t { packed, in_work, ready, done };
struct File {
  int at = 0;  // its place in the archive
  std::uint32_t size = 0;
  int kind = 0;
  Is is = Is::packed;
  std::string name;
  Data data;
};
// Files that the engine reads in one go: vertices, each sort of mesh files, light with and without HDR, textures.
struct Kind {
  std::string what;
  bool wanted = false;
};
struct Texture {
  int at = 0;
  std::uint32_t hash = 0;
};

struct State {
  std::size_t hold = std::size_t{128} << 20;  // what may lie ready
  Clock::duration linger = 1500ms;            // after the reload and the last question
  // Found once.
  Read* place = nullptr;  // the archive's read function in its table
  Read read = nullptr;
  Name name = nullptr;
  std::uint32_t base = 0, list = 0;  // offsets in the archive: where its files begin, and its list of them
  void* files_of_game = nullptr;     // IBaseFileSystem

  // What the last reload of each renderer read, by which the next one is known better.
  std::vector<Texture> textures[2];
  std::vector<std::string> wanted;

  std::mutex lock;
  std::condition_variable changed;
  bool running = false, over = false, stop = false;
  bool fixed = false;
  DWORD owner = 0;
  void* archive = nullptr;
  std::vector<File> files;  // in the order in which the engine is expected to ask
  std::vector<int> index;   // for each file of the archive its place in `files`, or -1
  std::vector<Kind> kinds;
  std::vector<Texture> seen;
  std::size_t lights = 0;            // where the light begins in `files`: another thread asks for it
  std::size_t first[2]{}, held = 0;  // what can still be asked for, before `lights` and from there on
  unsigned round = 0;                // a new one with each list of files
  unsigned threads = 0;
  int part = -1;  // the last other file that was read in pieces
  Data part_data;
  Clock::time_point last;
  Clock::duration waited{};
  Counts counts;
};
State& g = *new State;  // never destroyed: threads can be at work when the game ends

// Set on the threads that read ahead: whose file the file system read for them.
struct Own {
  void* archive = nullptr;
  int file = -1;
};
thread_local Own* t_own = nullptr;

template <class Fn>
Fn slot(void* object, std::size_t index) noexcept {
  return reinterpret_cast<Fn>((*static_cast<void***>(object))[index]);
}
std::int64_t base_of(void* archive) noexcept {
  std::int64_t value = 0;
  std::memcpy(&value, static_cast<const char*>(archive) + g.base, sizeof(value));
  return value;
}
std::span<const Packed> list_of(void* archive) noexcept {
  const Packed* first = nullptr;
  int count = 0;
  std::memcpy(&first, static_cast<const char*>(archive) + g.list, sizeof(first));
  std::memcpy(&count, static_cast<const char*>(archive) + g.list + 16, sizeof(count));
  return {first, first && count > 0 ? static_cast<std::size_t>(count) : 0};
}

int kind_of(std::string_view what) {
  const auto found = std::ranges::find(g.kinds, what, &Kind::what);
  if (found != g.kinds.end()) return static_cast<int>(found - g.kinds.begin());
  g.kinds.push_back({std::string(what), std::ranges::find(g.wanted, what) != g.wanted.end()});
  return static_cast<int>(g.kinds.size()) - 1;
}

void add(int at, const Packed& file, int kind, std::string name) {
  if (g.index[at] >= 0) return;
  g.index[at] = static_cast<int>(g.files.size());
  g.files.push_back({at, file.size, kind, Is::packed, std::move(name), nullptr});
}

// Everything in the archive that the reload can ask for, in the order in which it does. The model cache goes through its
// dictionary, which is sorted by the models' names, and reads the vertices before the mesh. Props come from the last to
// the first. Textures that were not here before are not known in advance.
void plan(void* archive, std::span<const Packed> all) {
  struct Found {
    int part, rank;
    std::string order, name;
    int at, kind;
  };
  std::vector<Found> found;
  g.archive = archive;
  g.index.assign(all.size(), -1);
  const int vertices = kind_of("vvd"sv);
  g.kinds[vertices].wanted = true;
  char text[1024];
  const auto name_of = [&](std::size_t i) -> std::string {
    text[0] = 0;
    if (!g.name(archive, static_cast<int>(i), text, sizeof(text))) return {};
    text[sizeof(text) - 1] = 0;
    return text;
  };
  for (const auto& texture : g.textures[g.fixed]) {
    const auto i = static_cast<std::size_t>(texture.at);
    if (i >= all.size() || all[i].hash != texture.hash || all[i].method != kLzma) continue;
    if (auto name = name_of(i); !name.empty()) add(texture.at, all[i], kind_of("texture"sv), std::move(name));
  }
  if (!g.files.empty()) g.kinds[kind_of("texture"sv)].wanted = true;
  for (std::size_t i = 0; i < all.size(); ++i) {
    if (all[i].method != kLzma || g.index[i] >= 0) continue;
    std::string name = name_of(i), low = name;
    for (char& c : low) c = c == '\\' ? '/' : static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const auto folder = low.rfind('/');
    const std::string_view file = std::string_view(low).substr(folder == low.npos ? 0 : folder + 1);
    const auto dot = file.rfind('.');
    if (dot == file.npos) continue;
    std::string_view ending = file.substr(dot + 1);
    const int at = static_cast<int>(i);
    if (ending == "vvd"sv || ending == "vtx"sv) {
      const bool mesh = ending == "vtx"sv;
      // "dx90.vtx", "sw.vtx" and others, or just "vtx".
      if (const auto sort = mesh && dot ? file.rfind('.', dot - 1) : file.npos; sort != file.npos) ending = file.substr(sort + 1);
      found.push_back({0, mesh, low.substr(0, low.size() - ending.size()) + "mdl", std::move(name), at, kind_of(ending)});
    } else if (ending == "vhv"sv && file.starts_with("sp_"sv)) {
      const auto kind = file.starts_with("sp_hdr_"sv) ? "sp_hdr_"sv : "sp_"sv;
      int prop = -1;
      std::from_chars(file.data() + kind.size(), file.data() + dot, prop);
      if (prop >= 0) found.push_back({1, -prop, std::string(kind), std::move(name), at, kind_of(kind)});
    }
  }
  std::ranges::sort(found, [](const Found& a, const Found& b) {
    return std::tie(a.part, a.order, a.rank) < std::tie(b.part, b.order, b.rank);
  });
  const auto models = std::ranges::count(found, 0, &Found::part);
  g.first[0] = 0;
  g.first[1] = g.lights = g.files.size() + static_cast<std::size_t>(models);
  for (auto& item : found) add(item.at, all[item.at], item.kind, std::move(item.name));
  // An archive can bring the meshes for several sorts of devices. With one there is no question which.
  Kind* mesh = nullptr;
  int meshes = 0;
  for (auto& kind : g.kinds)
    if (kind.what.ends_with("vtx"sv)) mesh = &kind, ++meshes;
  if (meshes == 1) mesh->wanted = true;
}

// A copy of one whole file, read as the engine reads it. Nothing when the file system took it from another place: a loose
// file or an add-on can carry the same name.
Data unpack(const std::string& name, std::uint32_t size, void* archive, int at) noexcept {
  Data data;
  Own own;
  try {
    data = std::make_shared_for_overwrite<char[]>(size);
  } catch (...) {
    return nullptr;
  }
  t_own = &own;
  auto* const system = g.files_of_game;
  if (void* const file = slot<void* (*)(void*, const char*, const char*, const char*)>(system, kOpen)(system, name.c_str(), "rb", "GAME")) {
    const bool good = slot<unsigned (*)(void*, void*)>(system, kSize)(system, file) == size &&
                      slot<int (*)(void*, void*, int, void*)>(system, kReadFile)(system, data.get(), static_cast<int>(size), file) ==
                          static_cast<int>(size) && own.archive == archive && own.file == at;
    slot<void (*)(void*, void*)>(system, kClose)(system, file);
    if (!good) data = nullptr;
  } else {
    data = nullptr;
  }
  t_own = nullptr;
  return data;
}

bool replace(Read from, Read to) noexcept {
  DWORD old = 0, ignored = 0;
  if (!VirtualProtect(g.place, sizeof(Read), PAGE_READWRITE, &old)) return false;
  const auto found = InterlockedCompareExchangePointer(reinterpret_cast<void**>(g.place), reinterpret_cast<void*>(to),
                                                       reinterpret_cast<void*>(from));
  VirtualProtect(g.place, sizeof(Read), old, &ignored);
  return found == reinterpret_cast<void*>(from);
}
int read(void* archive, int file, void* to, int room, int bytes, std::int64_t at);

// Everything below holds the lock.
void finish() noexcept {
  replace(&read, g.read);
  g.running = false;
  g.archive = nullptr;
  g.files = {};
  g.index = {};
  g.kinds = {};
  g.part = -1;
  g.part_data = nullptr;
  g.lights = g.first[0] = g.first[1] = g.held = 0;
  ++g.round;
  g.changed.notify_all();
}

void let_go(File& file) noexcept {
  if (file.is == Is::ready) {
    file.data = nullptr;
    g.held -= file.size;
  }
  file.is = Is::done;  // one in work goes as soon as its thread is through
}

// The next file worth a thread. Nothing while enough lies ready, but for one file that is larger than all that may.
File* next() noexcept {
  for (std::size_t i = g.first[0]; i < g.files.size(); ++i) {
    if (i == g.lights) i = g.first[1];
    if (i >= g.files.size()) break;
    File& file = g.files[i];
    if (file.is != Is::packed || !g.kinds[file.kind].wanted) continue;
    return g.held && g.held + file.size > g.hold ? nullptr : &file;
  }
  return nullptr;
}

void work() noexcept {
  std::unique_lock lock(g.lock);
  while (!g.stop && !(g.over && Clock::now() - g.last > g.linger)) {
    File* const file = next();
    if (!file) {
      g.changed.wait_for(lock, 50ms);
      continue;
    }
    file->is = Is::in_work;
    g.held += file->size;
    void* const archive = g.archive;
    lock.unlock();
    Data data = unpack(file->name, file->size, archive, file->at);
    lock.lock();
    if (file->is == Is::in_work && data) {
      file->data = std::move(data);
      file->is = Is::ready;
    } else {
      file->is = Is::done;
      g.held -= file->size;
    }
    g.changed.notify_all();
  }
  if (!--g.threads) finish();
}

void start_threads() {
  const unsigned count = std::clamp(std::thread::hardware_concurrency() / 2, 2u, 8u);
  for (unsigned i = 0; i < count; ++i) {
    ++g.threads;
    try {
      std::thread(work).detach();
    } catch (...) {
      --g.threads;
      return;
    }
  }
}

// One of the files that were foreseen. The engine is past what lies before it, but for its neighbour.
Data take(std::unique_lock<std::mutex>& lock, int index, bool last_piece) {
  File& file = g.files[index];
  g.kinds[file.kind].wanted = true;
  std::size_t& first = g.first[static_cast<std::size_t>(index) >= g.lights];
  for (; first + 1 < static_cast<std::size_t>(index); ++first) let_go(g.files[first]);
  if (file.is == Is::in_work) {
    const auto asked = Clock::now();
    const auto round = g.round;
    g.changed.wait_for(lock, kPatience, [&] { return g.round != round || file.is != Is::in_work; });
    if (g.round != round) return nullptr;  // the next switch has begun, and this list is gone
    g.waited += Clock::now() - asked;
  }
  Data data = file.is == Is::ready ? file.data : nullptr;
  if (data) ++g.counts.ahead;
  if (!data || last_piece) let_go(file);
  g.changed.notify_all();
  return data;
}

// A file that nobody unpacked ahead and that the engine reads in pieces: a texture's head, then the rest.
Data piece(std::unique_lock<std::mutex>& lock, void* archive, int at, const Packed& file, bool last_piece) {
  if (g.part != at) {
    g.part = -1;
    g.part_data = nullptr;
    lock.unlock();
    auto data = std::make_shared_for_overwrite<char[]>(file.size);
    const int size = static_cast<int>(file.size);
    const bool good = g.read(archive, at, data.get(), size, size, base_of(archive) + file.start) == size;
    lock.lock();
    if (!good) return nullptr;
    ++g.counts.asked;
    g.part = at;
    g.part_data = std::move(data);
  }
  Data data = g.part_data;
  if (last_piece) {
    g.part = -1;
    g.part_data = nullptr;
  }
  return data;
}

bool serve(void* archive, int at, void* to, int room, int bytes, std::int64_t place, int& got) {
  const auto all = list_of(archive);
  if (!to || bytes <= 0 || at < 0 || static_cast<std::size_t>(at) >= all.size() || all[at].method != kLzma) return false;
  const Packed file = all[at];
  const std::int64_t from = place - base_of(archive) - file.start;
  got = room < 0 ? bytes : (std::min)(bytes, room);
  if (from < 0 || !file.size || file.size > INT32_MAX || got > static_cast<std::int64_t>(file.size) - from) return false;
  const bool last_piece = from + got == file.size, whole = last_piece && !from;
  const bool here = GetCurrentThreadId() == g.owner;

  std::unique_lock lock(g.lock);
  if (!g.running) return false;
  if (!g.archive && !g.over) {
    plan(archive, all);
    start_threads();
  }
  if (g.archive != archive) return false;
  g.last = Clock::now();
  const int index = g.index[at];
  const bool other = index < 0 || g.kinds[g.files[index].kind].what == "texture"sv;
  if (other && here && !g.over && file.size >= kWorth && std::ranges::find(g.seen, at, &Texture::at) == g.seen.end())
    g.seen.push_back({at, file.hash});
  Data data = index < 0 ? nullptr : take(lock, index, last_piece);
  if (!data && !whole && here && !g.over && file.size >= kWorth) data = piece(lock, archive, at, file, last_piece);
  else if (!data) ++g.counts.asked;
  if (!data) return false;
  lock.unlock();
  std::memcpy(to, data.get() + from, static_cast<std::size_t>(got));
  return true;
}

int read(void* archive, int file, void* to, int room, int bytes, std::int64_t at) {
  int got = 0;
  if (Own* const own = t_own) {
    *own = {archive, file};
  } else {
    try {
      if (serve(archive, file, to, room, bytes, at, got)) return got;
    } catch (...) {
      // Out of memory. The engine's own way needs less.
    }
  }
  return g.read(archive, file, to, room, bytes, at);
}

// mov rax, [archive + list]; mov rcx, file; shl rcx, 5; cmp word ptr [rcx + rax + 14h], 14; jne; movups xmm1, [rcx + rax];
// movq rbx, xmm1; mov rcx, rbx; shr rcx, 20h: the start and the size of a file that is packed with LZMA.
constexpr int any = -1;
constexpr int kEntry[] = {0x48, 0x8b, 0x86, any,  any,  0x00, 0x00, 0x49, 0x8b, 0xce, 0x48, 0xc1, 0xe1, 0x05, 0x66,
                          0x83, 0x7c, 0x01, 0x14, 0x0e, 0x0f, 0x85, any,  any,  0x00, 0x00, 0x0f, 0x10, 0x0c, 0x01,
                          0x66, 0x48, 0x0f, 0x7e, 0xcb, 0x48, 0x8b, 0xcb, 0x48, 0xc1, 0xe9, 0x20};
constexpr std::size_t kListAt = 3;
// sub rbp, [rcx + base]; cmp qword ptr [rcx + preload], 0
constexpr int kBase[] = {0x48, 0x2b, 0x69, any, 0x48, 0x83, 0xb9, any, any, 0x00, 0x00, 0x00};
constexpr std::size_t kBaseAt = 3, kBaseWithin = 0x80;

// The one place in `bytes` bytes of code where the pattern is.
template <std::size_t N>
const std::uint8_t* only(const std::uint8_t* code, std::size_t bytes, const int (&pattern)[N]) noexcept {
  const std::uint8_t* found = nullptr;
  for (std::size_t i = 0; i + N <= bytes; ++i) {
    std::size_t k = 0;
    while (k < N && (pattern[k] == any || code[i + k] == pattern[k])) ++k;
    if (k < N) continue;
    if (found) return nullptr;
    found = code + i;
  }
  return found;
}
}  // namespace

Places places(std::span<const std::uint8_t> code) noexcept {
  const auto* const entry = only(code.data(), code.size(), kEntry);
  const auto* const base = only(code.data(), (std::min)(code.size(), kBaseWithin), kBase);
  Places found;
  if (entry && base) {
    std::memcpy(&found.list, entry + kListAt, sizeof(found.list));
    found.base = base[kBaseAt];
  }
  return found;
}

const char* prepare(HMODULE module) noexcept {
  const std::lock_guard lock(g.lock);
  g.place = nullptr;
  const auto* const image = reinterpret_cast<const std::uint8_t*>(module);
  if (!module || !readable(image, sizeof(IMAGE_DOS_HEADER), module)) return "no file system";
  const auto* table = queue_check::find_vtable(image, reinterpret_cast<std::uintptr_t>(image), ".?AVCZipPackFile@@");
  if (!table || !readable(table, kFunctions * sizeof(*table), module)) return "no archive of a map";
  for (std::size_t i = 0; i < kFunctions; ++i)
    if (!readable(reinterpret_cast<const void*>(table[i]), 1, module, true)) return "an unknown archive";
  const auto* const code = reinterpret_cast<const std::uint8_t*>(table[kRead]);
  if (!readable(code, kCode, module, true)) return "an unknown archive";
  const Places found = places({code, kCode});
  if (!found.list) return "another way to read an archive";
  const auto create = reinterpret_cast<void* (*)(const char*, int*)>(GetProcAddress(module, "CreateInterface"));
  void* const system = create ? create("VBaseFileSystem011", nullptr) : nullptr;
  if (!readable(system, sizeof(void*)) || !readable(*static_cast<void**>(system), (kLast + 1) * sizeof(void*), module))
    return "no way to open files";
  for (const auto i : {kReadFile, kOpen, kClose, kSize})
    if (!readable(slot<const void*>(system, i), 1, module, true)) return "an unknown file system";
  g.list = found.list;
  g.base = found.base;
  g.read = reinterpret_cast<Read>(table[kRead]);
  g.name = reinterpret_cast<Name>(table[kName]);
  g.files_of_game = system;
  g.place = reinterpret_cast<Read*>(const_cast<std::uintptr_t*>(table + kRead));
  return nullptr;
}

During::During(bool fixed) noexcept {
  std::unique_lock lock(g.lock);
  if (!g.place) return;
  // The light of the last switch can still be on its way.
  g.stop = true;
  g.changed.notify_all();
  g.changed.wait(lock, [] { return !g.threads; });
  if (g.running) finish();
  g.stop = g.over = false;
  g.fixed = fixed;
  g.owner = GetCurrentThreadId();
  g.last = Clock::now();
  g.counts = {};
  g.waited = {};
  g.seen.clear();
  g.running = replace(g.read, &read);
}

During::~During() {
  const std::lock_guard lock(g.lock);
  if (!g.running) return;
  g.over = true;
  g.last = Clock::now();
  try {
    if (g.archive) g.textures[g.fixed] = g.seen;
    std::vector<std::string> wanted;
    for (const auto& kind : g.kinds)
      if (kind.wanted) wanted.push_back(kind.what);
    if (!wanted.empty()) g.wanted = std::move(wanted);
  } catch (...) {
    // The next switch knows less.
  }
  g.part = -1;
  g.part_data = nullptr;
  if (!g.threads) finish();
}

Counts counts() noexcept {
  const std::lock_guard lock(g.lock);
  Counts counts = g.counts;
  counts.waited = static_cast<unsigned>(std::chrono::duration_cast<std::chrono::milliseconds>(g.waited).count());
  return counts;
}
bool idle() noexcept {
  const std::lock_guard lock(g.lock);
  return !g.running;
}
void limits_for_test(std::size_t hold, unsigned linger) noexcept {
  const std::lock_guard lock(g.lock);
  g.hold = hold;
  g.linger = std::chrono::milliseconds(linger);
}

}  // namespace nl::engine_guard::read_ahead
