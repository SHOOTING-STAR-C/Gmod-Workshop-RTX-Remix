// The place between the game's mixer and ours, against a small mixer that calls as the game's does: what is taken, that nothing is lost or played twice,
// and that a fault leaves the game's own sound.
#include "nl_test.h"

#include "../loudness.h"
#include "../tap.h"

#include <cmath>
#include <cstring>

using namespace nl::audio;
using namespace nl::audio::device;

namespace {

constexpr int kBuses = 5;  // paint, room, facing, away, dry: as in the game, the mix is the first
Pair g_bus[kBuses][kMaxBlock];
int g_open = 0, g_mixed = 0, g_dsp = 0, g_room_dsp = 0;
bool g_fault = false;

struct Source {  // samples with the two functions the module asks for
  void** table;
  std::vector<std::int16_t> data;
  int rate = 44100;
  bool chat = false;
};
void* g_source_table[8]{};
struct Sound {
  void** table;
  Source* source;
  const char* name;
};
void* g_sound_table[1]{};
struct Object {
  void** table;
};

void mix16(void*, Channel* c, const void* data, int at, int, int, int count, int) {
  ++g_mixed;
  const auto* const x = static_cast<const std::int16_t*>(data);
  for (int i = 0; i < count; ++i) g_bus[g_open][at + i].left += x[i] / 2, g_bus[g_open][at + i].right += x[i] / 2;
  (void)c;
}
void begin(void*, int) {}
void dsp(void*, int, Pair* front, Pair*, Pair*, int) { ++g_dsp, g_room_dsp += front == g_bus[1]; }
void transfer(void*, std::int64_t) {}
void listener(void*, const float*, const float*, const float*, const float*) {}
void clear_buffer(void*) {}
bool never(void*) { return false; }
bool scale(void* bus, Channel*, std::int32_t volume[12], int) {
  if (g_fault) *static_cast<volatile int*>(nullptr) = 1;
  if (static_cast<unsigned char*>(bus)[1] != 1) return false;
  for (int i = 0; i < 12; ++i) volume[i] = 255;
  return true;
}

struct Game {
  void* table[kSlots]{};
  Object device{table};
  Channel channel[4]{};
  Source source[4];
  Sound sound[4];
  int place[4]{};
  std::int64_t time = 0;
  std::vector<float> left, right;

  Game() {
    table[kMix16] = table[kMix8] = table[kMix16Stereo] = table[kMix8Stereo] = reinterpret_cast<void*>(&mix16);
    table[kMixBegin] = reinterpret_cast<void*>(&begin);
    table[kDsp] = reinterpret_cast<void*>(&dsp);
    table[kTransfer] = reinterpret_cast<void*>(&transfer);
    table[kListener] = reinterpret_cast<void*>(&listener);
    table[kClear] = reinterpret_cast<void*>(&clear_buffer);
    table[kSurround] = table[kCentre] = table[kHeadphones] = reinterpret_cast<void*>(&never);
    table[kRateOut] = reinterpret_cast<void*>(+[](void*) { return 44100; });
    g_source_table[5] = reinterpret_cast<void*>(+[](void* s) { return static_cast<Source*>(s)->rate; });
    g_source_table[6] = reinterpret_cast<void*>(+[](void* s) { return static_cast<Source*>(s)->chat; });
    g_sound_table[0] = reinterpret_cast<void*>(+[](void* s) { return static_cast<Sound*>(s)->name; });
    g_mixed = g_dsp = g_room_dsp = 0;
    g_fault = false;
  }
  void start(int i, const char* name, V3 place_, float level, int entity = 5, std::uint8_t flags = 0) {
    static int id = 100;
    source[i].table = g_source_table;
    source[i].data.resize(60000);
    for (std::size_t k = 0; k < source[i].data.size(); ++k) source[i].data[k] = static_cast<std::int16_t>(4000 * std::sin(.3 * static_cast<double>(k) * (i + 1) / 2));
    sound[i] = {g_sound_table, &source[i], name};
    Channel& c = channel[i];
    c = {};
    c.id = ++id, c.sound = &sound[i], c.mixer = &source[i];
    c.entity = entity, c.pitch = 1, c.master = 255, c.flags = flags;
    c.origin[0] = place_.x, c.origin[1] = place_.y, c.origin[2] = place_.z;
    c.distance = multiplier_of(level), c.loudness = .5f, c.wall = .5f;
    place[i] = 0;
  }
  void block(int n) {
    std::memset(g_bus, 0, sizeof(g_bus));
    const float zero[3]{}, ahead[3] = {1, 0, 0}, right_[3] = {0, -1, 0}, up[3] = {0, 0, 1};
    void* self = &device;
    reinterpret_cast<ListenerFn>(table[kListener])(self, zero, ahead, right_, up);
    reinterpret_cast<MixBeginFn>(table[kMixBegin])(self, n);
    for (int i = 0; i < 4; ++i) {
      Channel& c = channel[i];
      if (!c.sound) continue;
      // Two pieces, each for both buses that are open: what the game does with a sound whose samples come in two reads.
      for (const auto& [at, count] : {std::pair(0, n / 3), std::pair(n / 3, n - n / 3)})
        for (const int bus : c.flags & kDry ? std::vector{4} : std::vector{1, 2}) {
          g_open = bus;
          reinterpret_cast<MixFn>(table[kMix16])(self, &c, source[i].data.data() + place[i] + at, at, 0, 1 << 28, count, 0);
        }
      place[i] += n;
    }
    const auto effect = [&](int bus) { reinterpret_cast<DspFn>(table[kDsp])(self, 1, g_bus[bus], nullptr, nullptr, n); };
    effect(1);
    for (int i = 0; i < n; ++i)
      for (const int b : {1, 2}) g_bus[0][i].left += g_bus[b][i].left, g_bus[0][i].right += g_bus[b][i].right;
    effect(0);
    for (int i = 0; i < n; ++i) g_bus[0][i].left += g_bus[4][i].left, g_bus[0][i].right += g_bus[4][i].right;
    time += n;
    reinterpret_cast<TransferFn>(table[kTransfer])(self, time);
    for (int i = 0; i < n; ++i) left.push_back(static_cast<float>(g_bus[0][i].left)), right.push_back(static_cast<float>(g_bus[0][i].right));
  }
  void run(int blocks) {
    for (int i = 0; i < blocks; ++i) block(300 + i * 37 % 700);
  }
};
double power(const std::vector<float>& x) {
  double s = 0;
  for (const float v : x) s += double(v) * v;
  return s / static_cast<double>(x.size());
}
Options headphones(bool on = true) {
  Options o;
  o.on = on, o.output = 1;
  return o;
}
bool install(Tap& tap, Game& game) {
  std::string reason;
  return tap.install({game.table, &scale}, reason);
}

}  // namespace

TEST_CASE("tap: switched off the game's sound is what it was, to the last bit, and its table comes back") {
  Game plain, watched;
  void* before[kSlots];
  std::copy(watched.table, watched.table + kSlots, before);
  Tap tap(false);
  REQUIRE(install(tap, watched));
  tap.options(headphones(false));
  for (Game* g : {&plain, &watched}) g->start(0, "weapons/shot.wav", {300, 100, 0}, 90), g->start(1, "#music/song.mp3", {}, 0, -1, kDry), g->run(20);
  CHECK(plain.left == watched.left && plain.right == watched.right);
  tap.remove();
  CHECK(std::equal(before, before + kSlots, watched.table));
}

TEST_CASE("tap: a sound with a place is played once and by us; music, sounds without a place and voice chat stay the game's") {
  Game g;
  Tap tap(false);
  REQUIRE(install(tap, g));
  tap.options(headphones());
  g.start(0, "weapons/shot.wav", {0, 300, 0}, 90);  // to the left
  g.run(20);
  CHECK(g_mixed == 0);
  CHECK(tap.counts().taken == 1 && tap.counts().sounds == 1);
  CHECK(power(g.left) > 2 * power(g.right));
  // As loud as the game wants it: its loudness without its own damping by walls, 0.5 / 0.5.
  const double wanted = 4000.0 * 4000 / 2 * kStereoPower;
  CHECK(std::abs(10 * std::log10((power(g.left) + power(g.right)) / wanted)) < 4);
  CHECK(g_room_dsp > 0 && g_room_dsp < 8);  // the game's own reverb runs until the module knows which bus it is, then no more

  g.start(1, "#music/song.mp3", {}, 0, -1, kDry);
  g.start(2, "ui/click.wav", {}, 0, -2);
  g.start(3, "voice", {200, 0, 0}, 80);
  g.source[3].chat = true;
  g_mixed = 0;
  g.run(10);
  const Counts& c = tap.counts();
  CHECK(c.music == 1 && c.everywhere == 1 && c.chat == 1 && c.taken == 1);
  CHECK(c.sounds == c.taken + c.own + c.everywhere + c.music + c.chat + c.effect + c.kept + c.odd);
  CHECK(g_mixed == 10 * 2 * (1 + 2 + 2));  // every piece of these three, on every bus it belongs to
}

TEST_CASE("tap: the player's own sounds stay the game's and get a room; a kind that is switched off stays too") {
  Game g;
  Tap tap(false);
  REQUIRE(install(tap, g));
  Options o = headphones();
  tap.options(o);
  tap.own({5}, true);
  g.start(0, "weapons/shot.wav", {0, 0, -60}, 140);
  g.run(5);
  CHECK(tap.counts().own == 1 && g_mixed == 5 * 2 * 2);
  REQUIRE(tap.playing().size() == 1);
  CHECK(tap.playing()[0].own);
  o.kinds = kAllKinds & ~kWeapons;
  tap.options(o);
  g.start(1, "weapons/other.wav", {100, 0, 0}, 90, 7);
  g.run(5);
  CHECK(tap.counts().kept == 1);
  CHECK(kind_of("npc/zombie/foot1.wav", 4) == kSteps && kind_of(")ambient/wind.wav", 6) == kAmbience && kind_of("vo/hi.wav", 0) == kVoicesKind);
}

TEST_CASE("tap: a sound that follows on the same channel begins anew, one that ends sounds out and is gone") {
  Game g;
  Tap tap(false);
  REQUIRE(install(tap, g));
  tap.options(headphones());
  g.start(0, "ambient/a.wav", {0, 300, 0}, 80);
  g.run(6);
  g.start(0, "ambient/b.wav", {0, -300, 0}, 80);
  g.left.clear(), g.right.clear();
  g.run(12);
  CHECK(tap.counts().taken == 2 && power(g.right) > 2 * power(g.left));
  g.channel[0].sound = nullptr;
  g.run(60);
  CHECK(tap.playing().empty());
  CHECK(g.left.back() == 0 && g.right.back() == 0);
}

TEST_CASE("tap: a fault in the module is caught, and the game goes on mixing alone") {
  Game g;
  Tap tap(false);
  REQUIRE(install(tap, g));
  tap.options(headphones());
  g_fault = true;
  g.start(0, "weapons/shot.wav", {0, 300, 0}, 90);
  g.run(3);
  CHECK(tap.broken());
  CHECK(g_mixed > 0);
  g_mixed = 0;
  g.run(3);
  CHECK(g_mixed == 3 * 2 * 2);
}

TEST_CASE("tap: another library is not taken for the engine") {
  Device device;
  std::string reason;
  CHECK(!find(GetModuleHandleW(L"kernel32.dll"), device, reason));
  CHECK(!reason.empty() && !device.table);
}
