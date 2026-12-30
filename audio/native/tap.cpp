#include "tap.h"

#include "loudness.h"

#include <initguid.h>
#include <mmdeviceapi.h>
#include <xmmintrin.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace nl::audio {
namespace {

using namespace device;
constexpr int kTaken[] = {kDsp, kClear, kListener, kMixBegin, kMix8, kMix8Stereo, kMix16, kMix16Stereo, kTransfer};
Tap* g_tap = nullptr;  // the one whose functions are in the table

bool swap(void** place, void* to, void* expected) {
  DWORD old = 0;
  if (!VirtualProtect(place, sizeof(void*), PAGE_READWRITE, &old)) return false;
  const bool done = InterlockedCompareExchangePointer(place, to, expected) == expected;
  VirtualProtect(place, sizeof(void*), old, &old);
  return done;
}
template <class R, class... A>
R call(void* object, int slot, A... a) {
  return reinterpret_cast<R (*)(void*, A...)>((*static_cast<void***>(object))[slot])(object, a...);
}

// What Windows plays on by default: something on the head, or loudspeakers.
int endpoint() {
  int kind = 0;
  IMMDeviceEnumerator* list = nullptr;
  if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&list)))) return 0;
  IMMDevice* it = nullptr;
  if (SUCCEEDED(list->GetDefaultAudioEndpoint(eRender, eConsole, &it))) {
    IPropertyStore* store = nullptr;
    if (SUCCEEDED(it->OpenPropertyStore(STGM_READ, &store))) {
      PROPVARIANT value;
      PropVariantInit(&value);
      if (SUCCEEDED(store->GetValue(PKEY_AudioEndpoint_FormFactor, &value)) && value.vt == VT_UI4)
        kind = value.uintVal == Headphones || value.uintVal == Headset || value.uintVal == Handset ? 2 : 1;
      PropVariantClear(&value);
      store->Release();
    }
    it->Release();
  }
  list->Release();
  return kind;
}

const char* name_of(const Channel& c) { return c.sound ? call<const char*>(c.sound, 0) : nullptr; }
void* source_of(const Channel& c) { return c.sound ? static_cast<void**>(c.sound)[1] : nullptr; }

// Tiny numbers cost a processor a hundred times what others do; a tail that dies away is full of them.
struct Flush {
  unsigned was = _mm_getcsr();
  Flush() { _mm_setcsr(was | 0x8040); }
  ~Flush() { _mm_setcsr(was); }
};

}  // namespace

Kind kind_of(std::string_view name, int entity_channel) {
  while (!name.empty() && !((name[0] | 32) >= 'a' && (name[0] | 32) <= 'z') && !(name[0] >= '0' && name[0] <= '9')) name.remove_prefix(1);
  std::string low(name);
  std::ranges::transform(low, low.begin(), [](char c) { return c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; });
  const auto has = [&](std::string_view t) { return low.find(t) != std::string::npos; };
  if (entity_channel == 2 || entity_channel == 7 || low.starts_with("vo/") || has("/vo/") || low.starts_with("nlsounds/v")) return kVoicesKind;
  if (has("footstep") || has("/step") || has("/foot") || has("body_") || low.starts_with("physics/body") || low.starts_with("physics/flesh")) return kSteps;
  if (entity_channel == 1 || has("weapon") || has("explo") || has("gunfire") || has("/fire")) return kWeapons;
  if (low.starts_with("ambient") || has("ambien") || has("thunder") || has("wind") || has("rain")) return kAmbience;
  return kObjects;
}

Tap::Tap(bool with_thread) {
  if (with_thread) thread_ = std::jthread([this](const std::stop_token& stop) { work(stop); });
}
Tap::~Tap() {
  remove();
  if (thread_.joinable()) thread_.request_stop(), thread_.join();
}

void Tap::work(const std::stop_token& stop) {
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
  SetThreadDescription(GetCurrentThread(), L"nlaudio rays");
  const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
  auto last = std::chrono::steady_clock::now();
  auto asked = last - std::chrono::hours(1);
  while (!stop.stop_requested()) {
    const auto now = std::chrono::steady_clock::now();
    if (com && now - asked > std::chrono::seconds(4)) endpoint_ = endpoint(), asked = now;
    const float seconds = std::chrono::duration<float>(now - last).count();
    last = now;
    if (wanted_) acoustics_.round(std::min(seconds, .5f));
    constexpr int period[3] = {80, 50, 33};
    std::this_thread::sleep_until(now + std::chrono::milliseconds(wanted_ ? period[std::clamp(quality_.load(), 0, 2)] : 200));
  }
  if (com) CoUninitialize();
}

bool Tap::install(const Device& device, std::string& reason) {
  if (installed_) return true;
  if (g_tap) {
    reason = "the sound device is in use already";
    return false;
  }
  device_ = device;
  void* mine[kSlots]{};
  mine[kDsp] = reinterpret_cast<void*>(&on_dsp);
  mine[kClear] = reinterpret_cast<void*>(&on_clear);
  mine[kListener] = reinterpret_cast<void*>(&on_listener);
  mine[kMixBegin] = reinterpret_cast<void*>(&on_begin);
  mine[kMix8] = reinterpret_cast<void*>(&on_mix8);
  mine[kMix8Stereo] = reinterpret_cast<void*>(&on_mix8_stereo);
  mine[kMix16] = reinterpret_cast<void*>(&on_mix16);
  mine[kMix16Stereo] = reinterpret_cast<void*>(&on_mix16_stereo);
  mine[kTransfer] = reinterpret_cast<void*>(&on_transfer);
  std::copy(device.table, device.table + kSlots, original_);
  g_tap = this;
  for (std::size_t i = 0; i < std::size(kTaken); ++i) {
    if (swap(device.table + kTaken[i], mine[kTaken[i]], original_[kTaken[i]])) continue;
    while (i-- > 0) swap(device.table + kTaken[i], original_[kTaken[i]], mine[kTaken[i]]);
    g_tap = nullptr;
    reason = "the sound device's table cannot be written";
    return false;
  }
  installed_ = true;
  wanted_ = options_.on;
  return true;
}
void Tap::remove() {
  if (!installed_) return;
  for (const int s : kTaken) {
    void* const now = device_.table[s];
    swap(device_.table + s, original_[s], now);
  }
  installed_ = false;
  wanted_ = false;
  g_tap = nullptr;
}

void Tap::options(const Options& options) {
  const bool stopped = options_.on && !options.on;
  options_ = options;
  acoustics_.settings({options.quality, options.walls, options.room});
  quality_ = options.quality;
  wanted_ = installed_ && options.on && !broken_;
  if (stopped) {
    for (Track& t : tracks_) end(t);
    test(false);
  }
}

// ---- the game's calls -------------------------------------------------------------------------------------------------------------------------------

void Tap::on_mix8(void* s, Channel* c, const void* d, int o, int i, int r, int n, int t) { g_tap->mix(kMix8, s, c, d, o, i, r, n, t); }
void Tap::on_mix8_stereo(void* s, Channel* c, const void* d, int o, int i, int r, int n, int t) { g_tap->mix(kMix8Stereo, s, c, d, o, i, r, n, t); }
void Tap::on_mix16(void* s, Channel* c, const void* d, int o, int i, int r, int n, int t) { g_tap->mix(kMix16, s, c, d, o, i, r, n, t); }
void Tap::on_mix16_stereo(void* s, Channel* c, const void* d, int o, int i, int r, int n, int t) { g_tap->mix(kMix16Stereo, s, c, d, o, i, r, n, t); }

void Tap::mix(int slot, void* self, Channel* channel, const void* data, int output_offset, int input_offset, int rate, int count, int compress) {
  if (options_.on && open_ && !broken_ && channel && data && count > 0 && !compress &&
      take_guarded(slot, *channel, data, output_offset, input_offset, rate, count))
    return;
  reinterpret_cast<MixFn>(original_[slot])(self, channel, data, output_offset, input_offset, rate, count, compress);
}
bool Tap::take_guarded(int slot, Channel& channel, const void* data, int output_offset, int input_offset, int rate, int count) {
  __try {
    return take(slot, channel, data, output_offset, input_offset, rate, count);
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    broken_ = true;
    return false;
  }
}

void Tap::on_listener(void* self, const float* p, const float* f, const float* r, const float* u) {
  Tap& t = *g_tap;
  Listener l{{p[0], p[1], p[2]}, {f[0], f[1], f[2]}, {-r[0], -r[1], -r[2]}, {u[0], u[1], u[2]}};
  const auto one = [](V3 v) { return std::abs(v.dot(v) - 1) < .01f; };
  if (l.position.finite() && one(l.ahead) && one(l.left) && one(l.up)) t.listener_ = l;
  reinterpret_cast<ListenerFn>(t.original_[kListener])(self, p, f, r, u);
}
void Tap::on_clear(void* self) {
  Tap& t = *g_tap;
  reinterpret_cast<ClearFn>(t.original_[kClear])(self);
  t.renderer_.clear();
  for (Track& track : t.tracks_) track.voice = -1, track.id = 0;
  t.test_.voice = -1;
}
void Tap::on_begin(void* self, int samples) {
  Tap& t = *g_tap;
  reinterpret_cast<MixBeginFn>(t.original_[kMixBegin])(self, samples);
  t.samples_ = std::clamp(samples, 0, kMaxBlock);
  if (!t.options_.on || t.broken_ || samples <= 0 || samples > kMaxBlock || call<int>(self, kRateOut) != static_cast<int>(kRate)) {
    t.open_ = false;
    return;
  }
  t.open_ = true;
  t.begun_ = 0;
  t.other_ = nullptr;
  ++t.block_;
  ++t.counts_.blocks;
  t.choose_output(self);
  t.renderer_.begin(samples);
}
void Tap::on_dsp(void* self, int preset, Pair* front, Pair* rear, Pair* centre, int samples) {
  Tap& t = *g_tap;
  t.last_front_ = front, t.last_rear_ = rear, t.last_centre_ = centre;
  if (t.open_ && front && front == t.paint_) {
    // The first look at the finished mix: ours goes in now, so that what the game does to all of it (ears that ring, water) it does to ours too.
    if (t.other_ && t.other_ == t.room_) t.room_sure_ = std::min(t.room_sure_ + 1, 8);
    else t.room_ = t.other_, t.room_sure_ = 0;
    t.open_ = false;
    t.finish_guarded(front, rear, centre, samples);
  } else if (t.open_) {
    t.other_ = front;
    // The bus of the game's own reverb is the last one before the mix. With our room on, what goes through it stays dry.
    if (front == t.room_ && t.room_sure_ >= 3 && t.options_.room > 0) return;
  }
  reinterpret_cast<DspFn>(t.original_[kDsp])(self, preset, front, rear, centre, samples);
}
void Tap::on_transfer(void* self, std::int64_t end) {
  Tap& t = *g_tap;
  // The last buffer the game worked on is the one it hands over.
  t.paint_ = t.last_front_, t.paint_rear_ = t.last_rear_, t.paint_centre_ = t.last_centre_;
  if (t.open_ && t.paint_) t.finish_guarded(t.paint_, t.paint_rear_, t.paint_centre_, t.samples_);
  t.open_ = false;
  for (int i = 0; i < t.samples_ && t.record_left_ && t.paint_; ++i, --t.record_left_) {
    t.record_.push_back(static_cast<std::int16_t>(std::clamp(t.paint_[i].left, -32768, 32767)));
    t.record_.push_back(static_cast<std::int16_t>(std::clamp(t.paint_[i].right, -32768, 32767)));
  }
  reinterpret_cast<TransferFn>(t.original_[kTransfer])(self, end);
}
bool Tap::finish_guarded(Pair* front, Pair* rear, Pair* centre, int samples) {
  __try {
    finish(front, rear, centre, samples);
    return true;
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    broken_ = true;
    return false;
  }
}

void Tap::choose_output(void* self) {
  Output output = Output::headphones;
  if (options_.output != 1) {
    const bool around = call<bool>(self, kSurround), centre = call<bool>(self, kCentre);
    if (around) output = centre ? Output::five : Output::quad;
    else if (options_.output == 2 || endpoint_ == 1) output = Output::stereo;
    if (options_.output == 0 && call<bool>(self, kHeadphones)) output = Output::headphones;
  }
  renderer_.setup(output, options_.head, options_.size);
}

// ---- a sound ----------------------------------------------------------------------------------------------------------------------------------------

Tap::Track& Tap::track(const Channel* channel) {
  // The game has one array of them for its whole life: every channel finds its place once.
  auto i = (reinterpret_cast<std::uintptr_t>(channel) / sizeof(Channel)) * 7 % tracks_.size();
  for (std::size_t n = 0; n < tracks_.size(); ++n, i = (i + 1) % tracks_.size())
    if (tracks_[i].channel == channel || !tracks_[i].channel) {
      tracks_[i].channel = channel;
      return tracks_[i];
    }
  return tracks_[0];
}
void Tap::end(Track& t) {
  if (t.voice >= 0) renderer_.close(t.voice);
  t.voice = -1;
  t.id = 0;
}

Tap::Fate Tap::judge(const Channel& c, Track& t) {
  ++counts_.sounds;
  const char* const name = name_of(c);
  t.name = name ? std::string(name, strnlen(name, 260)) : std::string();
  void* const source = source_of(c);
  if (c.flags & kDry) return ++counts_.music, Fate::game;
  if (!source || (c.flags & kSpeaker) || c.special_dsp != 0 || c.kind == '>' || c.kind == '(') return ++counts_.effect, Fate::game;
  if (call<bool>(source, 6)) return ++counts_.chat, Fate::game;
  const int rate = call<int>(source, 5);
  const V3 origin{c.origin[0], c.origin[1], c.origin[2]};
  if ((rate != 11025 && rate != 22050 && rate != 44100) || !origin.finite() || !(c.distance >= 0) || !(c.pitch > 0 && c.pitch < 16) || !(c.loudness >= 0))
    return ++counts_.odd, Fate::game;
  if (c.distance <= 0 || c.entity == -2) return ++counts_.everywhere, Fate::game;
  if (!(options_.kinds & kind_of(t.name, c.entity_channel))) return ++counts_.kept, Fate::game;
  if (first_person_ && std::ranges::find(own_, c.entity) != own_.end()) return ++counts_.own, Fate::own;
  return ++counts_.taken, Fate::ours;
}

// What the game says of a sound now. Asked while its samples come by: at the end of the block a sound that ended is gone.
void Tap::look(const Channel& c, Track& t) {
  // The game's own share for ducking, the volume of effects and its fades: what is left of a full volume on a bus that asks for nothing.
  alignas(16) unsigned char bus[512]{};
  bus[1] = 1;
  Channel probe = c;
  std::fill(probe.volume, probe.volume + 12, 255.0f);
  std::int32_t volume[12]{};
  const bool heard = device_.scale(bus, &probe, volume, 1);
  const float share = heard ? static_cast<float>(std::clamp(volume[0], 0, 255)) / 255 : 0;
  const bool own = t.fate == Fate::own;
  const float wall = !own && c.wall > .02f && c.wall <= 1 ? c.wall : 1.0f;
  V3 position{c.origin[0], c.origin[1], c.origin[2]};
  for (const Place& p : places_)
    if (p.entity == c.entity && (p.entity_channel < 0 || p.entity_channel == c.entity_channel)) {
      position = position + p.offset;
      break;
    }
  SoundState& s = t.state;
  s.own = own;
  s.position = position;
  s.gain = std::clamp(c.loudness / wall, 0.0f, 1.0f) * share;
  const float distance = (position - listener_.position).length();
  // Inside a large thing its sound is all around, as in the game.
  s.spread = c.radius > 0 && distance < c.radius ? std::clamp(2 - 2 * distance / c.radius, 0.0f, 1.0f) * .8f : 0;
  t.query = {t.serial, position, std::clamp(c.radius > 0 ? c.radius * .3f : 10.0f, 6.0f, 40.0f), c.distance, c.entity > 0 ? static_cast<unsigned>(c.entity) : 0u, own};
}

bool Tap::take(int slot, Channel& c, const void* data, int output_offset, int input_offset, int rate, int count) {
  Track& t = track(&c);
  if (t.id != c.id || t.sound != c.sound) {
    end(t);
    t.id = c.id, t.sound = c.sound, t.entity = c.entity, t.entity_channel = c.entity_channel;
    t.data = nullptr, t.block = 0;
    t.fate = judge(c, t);
  }
  if (t.fate == Fate::game) return false;
  if (t.voice < 0) {
    t.voice = renderer_.open();
    if (t.voice < 0) {
      ++counts_.full;
      return false;
    }
    t.serial = ++serial_;
    t.block = 0;
    look(c, t);
    t.first = begun_++ < 12 ? acoustics_.begin(listener_.position, t.query) : SoundAnswer{};
  }
  if (t.block != block_) {
    t.block = block_;
    t.offset = -1;
    t.silent = 0;
    look(c, t);
  }
  const bool again = t.data == data && t.offset == output_offset && t.count == count;
  if (!again) {
    t.data = data, t.offset = output_offset, t.count = count;
    // The game paints 11 and 22 kHz sounds at their own rate and doubles the bus afterwards.
    const int own_rate = call<int>(source_of(c), 5);
    const int up = own_rate > 0 ? 44100 / own_rate : 1;
    const int at = output_offset * up, n = std::min(count * up, samples_ - at);
    const double from = (input_offset & 0x0fffffff) / 268435456.0, step = rate / 268435456.0;
    const int fresh = std::clamp(static_cast<int>(from + step * count), 0, Resampler::kMost - 64);
    const bool stereo = slot == kMix8Stereo || slot == kMix16Stereo;
    // Two tracks in one file mean near and far, front and back, or simply left and right; here they become the one sound of one place.
    float a = .5f, b = .5f;
    if (c.kind == '^') a = 1 - std::clamp(c.far_share, 0.0f, 1.0f), b = 1 - a;
    else if (c.kind == '<') a = std::clamp((c.facing + 1) / 2, 0.0f, 1.0f), b = 1 - a;
    if (slot == kMix16 || slot == kMix16Stereo) {
      const auto* const x = static_cast<const std::int16_t*>(data);
      if (stereo) for (int i = 0; i < fresh; ++i) work_[i] = static_cast<float>(x[2 * i]) * a + static_cast<float>(x[2 * i + 1]) * b;
      else for (int i = 0; i < fresh; ++i) work_[i] = static_cast<float>(x[i]);
    } else {
      const auto* const x = static_cast<const signed char*>(data);
      if (stereo) for (int i = 0; i < fresh; ++i) work_[i] = (static_cast<float>(x[2 * i]) * a + static_cast<float>(x[2 * i + 1]) * b) * 256;
      else for (int i = 0; i < fresh; ++i) work_[i] = static_cast<float>(x[i]) * 256;
    }
    if (n > 0 && at >= 0) renderer_.resampler(t.voice).run(work_, fresh, from, step / up, renderer_.input(t.voice) + at, n);
  }
  return t.fate == Fate::ours;
}

void Tap::finish(Pair* front, Pair* rear, Pair* centre, int samples) {
  const auto start = std::chrono::steady_clock::now();
  const Flush flush;
  queries_.clear();
  const auto answers = acoustics_.answers();
  const auto answer = [&](unsigned serial, const SoundAnswer& first) {
    const auto& list = answers->sounds;
    const auto it = std::lower_bound(list.begin(), list.end(), serial, [](const auto& p, unsigned v) { return p.first < v; });
    return it != list.end() && it->first == serial ? it->second : first;
  };
  for (Track& t : tracks_) {
    if (t.voice < 0) continue;
    if (t.block != block_) {
      // Nothing for this block: the sound is over, or the game holds it. A quarter of a second decides.
      t.silent += samples;
      if (t.silent > 11025) end(t);
      else queries_.push_back(t.query);
      continue;
    }
    const SoundAnswer a = answer(t.serial, t.first);
    t.seen = a.seen;
    renderer_.sound(t.voice, t.state, a);
    queries_.push_back(t.query);
  }
  if (test_.voice >= 0) {
    sound_test(queries_);
    if (test_.voice >= 0) {
      SoundState s;
      s.position = test_.query.position;
      s.gain = .5f;
      renderer_.sound(test_.voice, s, answer(test_.serial, test_.first));
    }
  }
  acoustics_.ask(listener_.position, queries_);
  renderer_.room(answers->room);

  for (auto& o : out_) std::memset(o, 0, static_cast<std::size_t>(samples) * sizeof(float));
  float* const out[5] = {out_[0], out_[1], rear ? out_[2] : nullptr, rear ? out_[3] : nullptr, centre ? out_[4] : nullptr};
  renderer_.render(listener_, out);

  // Into the game's mix, turned down for a moment where both together would not fit into sixteen bits.
  constexpr int kPiece = 64;
  const auto room_for = [&](int from) {
    float fits = 1;
    for (int i = from; i < std::min(from + kPiece, samples); ++i)
      for (const auto& [have, mine] : {std::pair(front[i].left, out_[0][i]), std::pair(front[i].right, out_[1][i])}) {
        const float whole = std::abs(static_cast<float>(have) + mine);
        if (whole > 32000 && std::abs(mine) > 1) fits = std::min(fits, std::max(32000 - std::abs(static_cast<float>(have)), 0.0f) / std::abs(mine));
      }
    return fits;
  };
  float next = room_for(0);
  for (int at = 0; at < samples; at += kPiece) {
    const float now = next;
    next = at + kPiece < samples ? room_for(at + kPiece) : 1.0f;
    const float to = std::min({now, next, limit_ + .01f});
    const int n = std::min(kPiece, samples - at);
    for (int i = 0; i < n; ++i) {
      const float g = std::min(limit_ + (to - limit_) * static_cast<float>(i + 1) / static_cast<float>(n), now);
      const int k = at + i;
      front[k].left += static_cast<std::int32_t>(std::lrint(out_[0][k] * g));
      front[k].right += static_cast<std::int32_t>(std::lrint(out_[1][k] * g));
      if (rear) rear[k].left += static_cast<std::int32_t>(std::lrint(out_[2][k] * g)), rear[k].right += static_cast<std::int32_t>(std::lrint(out_[3][k] * g));
      if (centre) centre[k].left += static_cast<std::int32_t>(std::lrint(out_[4][k] * g));
    }
    limit_ = to;
  }
  const float took = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - start).count();
  milliseconds_ += (took - milliseconds_) * .05f;
}

void Tap::record(float seconds) {
  record_.clear();
  record_left_ = static_cast<std::size_t>(std::clamp(seconds, 0.0f, 60.0f) * kRate);
  record_.reserve(record_left_ * 2);
}

std::vector<Playing> Tap::playing() const {
  std::vector<Playing> out;
  for (const Track& t : tracks_)
    if (t.voice >= 0) out.push_back({t.name, t.entity, t.entity_channel, t.state.position, t.state.gain, t.seen, t.fate == Fate::own});
  return out;
}

// ---- the sound that goes round ----------------------------------------------------------------------------------------------------------------------

void Tap::test(bool on) {
  if (!on) {
    if (test_.voice >= 0) renderer_.close(test_.voice);
    test_.voice = -1;
    return;
  }
  if (test_.voice >= 0) return;
  test_ = {};
  test_.voice = renderer_.open();
  test_.serial = ++serial_;
}
void Tap::sound_test(std::vector<SourceQuery>& queries) {
  // Once round the head in ten seconds, clockwise from the front, then up over it to the back and down again; short breaths of noise, for the ear finds
  // these best.
  constexpr double kRound = 10, kOver = 6;
  if (test_.time > kRound + kOver) return test(false);
  float* const to = renderer_.input(test_.voice);
  for (int i = 0; i < samples_; ++i) {
    test_.noise = test_.noise * 1664525u + 1013904223u;
    const float white = static_cast<float>(static_cast<std::int32_t>(test_.noise)) * (1 / 2147483648.0f);
    test_.low += (white - test_.low) * .25f;
    const double beat = std::fmod(test_.time + i / 44100.0, .25);
    const float shape = beat < .12 ? static_cast<float>(std::min(beat / .004, 1.0) * std::exp(-beat / .035)) : 0;
    to[i] = (white * .5f + test_.low) * shape * 12000;
  }
  test_.time += samples_ / 44100.0;
  constexpr float turn = 6.2831853f, reach = 1.6f / kMetres;
  V3 d;
  if (test_.time < kRound) {
    const float a = static_cast<float>(test_.time / kRound) * turn;
    d = {std::cos(a), -std::sin(a), 0};
    test_.angle = a * 360 / turn;
  } else {
    const float a = std::sin(static_cast<float>((test_.time - kRound) / kOver) * turn / 2) * turn / 2;
    d = {std::cos(a), 0, std::sin(a)};
    test_.angle = 360 + a * 360 / turn;
  }
  const bool first = test_.query.serial == 0;
  test_.query = {test_.serial, listener_.position + (listener_.ahead * d.x + listener_.left * d.y + listener_.up * d.z) * reach, 6, multiplier_of(75), 0, false};
  if (first) test_.first = acoustics_.begin(listener_.position, test_.query);
  queries.push_back(test_.query);
}

}  // namespace nl::audio
