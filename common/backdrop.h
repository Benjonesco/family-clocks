// What plays on its own for a while: sleep sounds, made on the fly so there is no loop to hear, and the radio.
// Plain C++, tested on a PC. `Mixer` puts the clock's tones on top and hands the lot to the speaker.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>
#include "sounds.h"

namespace fam {

inline const char *const BACKDROPS[] = {"Rain", "Ocean waves", "Stream", "Summer night", "Soft fan", "Radio"};
enum { RAIN, WAVES, STREAM, CRICKETS, FAN, RADIO, BACKDROP_COUNT };
constexpr int OUT_RATE = 32000;

// Building blocks.
struct Noise {
  uint32_t s{0x2545F491};
  float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (int32_t) s * 4.6566e-10f; }     // -1 to 1
  float chance() { return next() * .5f + .5f; }                                                    // 0 to 1
};
struct Filter {      // two poles: low, band and high at once
  float low{0}, band{0}, f{.1f}, q{.7f};
  void tune(float hz, float width = 1.2f) { f = 2 * sinf(3.14159f * std::min(hz, 5000.f) / OUT_RATE); q = width; }
  void run(float x) { low += f * band; float high = x - low - q * band; band += f * high; }
};
struct Pink {
  float a{0}, b{0}, c{0};
  float next(float w) { a = .99765f * a + w * .0990460f; b = .963f * b + w * .2965164f; c = .57f * c + w * 1.0526913f; return (a + b + c + w * .1848f) * .22f; }
};
// A short ping: a drop, a bubble or a cricket's click.
struct Ping {
  float re{0}, im{0}, c{1}, s{0}, keep{1}, bend{0}, turn{0}, up{1}; int left{0};
  void start(float hz, float ms, float level, float slide = 0) {
    turn = 6.28318f * hz / OUT_RATE; bend = slide * turn / (ms * OUT_RATE / 1000);
    keep = expf(-1000.f / (ms * OUT_RATE)); left = (int) (ms * 6 * OUT_RATE / 1000); re = level; im = 0; up = 0;
    c = cosf(turn); s = sinf(turn);
  }
  float next() {
    if (left <= 0) return 0;
    left--;
    if (bend != 0 && left % 16 == 0) { turn += bend * 16; c = cosf(turn); s = sinf(turn); }
    float r = (re * c - im * s) * keep; im = (re * s + im * c) * keep; re = r;
    up += (1 - up) * .03f;       // a millisecond to swell, so it doesn't click
    return im * up;
  }
};

class SleepSound {
 public:
  void start(int what) {
    what_ = what; t_ = 0; wander_ = 0; aim_ = 0;
    for (auto &p : pings_) p.left = 0;
    for (int i = 0; i < 3; i++) waves_[i] = {i == 0 ? 1.f : i * -4.3f, 9.5f + i, .8f};
    a_ = b_ = c_ = rumble_ = Filter{};
    rumble_.tune(130, 1.4f);
    if (what == RAIN) a_.tune(650), b_.tune(3800);
    if (what == STREAM) a_.tune(800, 1.6f), b_.tune(2200, 1.8f), c_.tune(3000);
    if (what == CRICKETS) a_.tune(380);
    if (what == FAN) a_.tune(900), b_.tune(1300);
    for (auto &w : chirp_) w = {noise_.chance() * 1.5f, 0};
  }
  float next() {
    float w = noise_.next(), p = pink_.next(w), out = 0;
    if ((t_++ & 1023) == 0) {        // slow change, so it never settles
      if (noise_.chance() < .02f) aim_ = noise_.next();
      wander_ += (aim_ - wander_) * .01f;
      slow_();
    }
    float ease = 1 + .16f * wander_;
    switch (what_) {
      case RAIN:
        a_.run(p), b_.run(p);
        out = (.55f * b_.low + .25f * a_.low) * ease;
        if (noise_.chance() < 60.f / OUT_RATE) ping_(1100 + 2600 * noise_.chance(), 2 + 5 * noise_.chance(), .02f + .11f * powf(noise_.chance(), 3), 0);
        break;
      case WAVES: a_.run(p), b_.run(p); out = level_ * b_.low * 1.1f + .10f * a_.low; level_ += (level_aim_ - level_) * .0004f; break;
      case STREAM:
        a_.run(p), b_.run(p);
        c_.run((.34f * a_.band + .26f * b_.band) * ease);
        out = c_.low;
        if (noise_.chance() < 26.f / OUT_RATE) ping_(420 + 1100 * noise_.chance(), 9 + 26 * noise_.chance(), .02f + .10f * powf(noise_.chance(), 2), .35f);
        break;
      case CRICKETS: a_.run(p); out = .16f * a_.low * ease + sing_(); break;
      default: a_.run(p), b_.run(a_.low); out = 1.15f * b_.low; break;
    }
    for (auto &g : pings_) out += g.next();
    rumble_.run(out);
    return out - rumble_.low;       // the lowest notes only wear out a small speaker
  }

 protected:
  struct Wave { float at, length, size; };
  struct Chirp { float at; int click; };
  void ping_(float hz, float ms, float level, float slide) { for (auto &g : pings_) if (g.left <= 0) { g.start(hz, ms, level, slide); return; } }
  void slow_() {       // 31 times a second
    const float step = 1024.f / OUT_RATE;
    if (what_ == WAVES) {
      float sum = .05f;
      for (auto &v : waves_) {        // each wave swells for a third of its time, then draws back
        v.at += step;
        if (v.at > v.length) v = {-1.5f * noise_.chance(), 8 + 5 * noise_.chance(), .45f + .5f * noise_.chance()};
        float x = v.at / v.length;
        if (x > 0) sum += v.size * (x < .36f ? powf(x / .36f, 2.2f) : powf((1 - x) / .64f, 1.8f));
      }
      level_aim_ = std::min(1.15f, sum);
      b_.tune(500 + 2900 * std::min(1.f, sum)), a_.tune(350);
    }
  }
  float sing_() {      // three crickets, each a carrier switched softly on and off
    static const float HZ[3] = {4150, 3620, 4530}, LOUD[3] = {.085f, .05f, .032f}, GAP[3] = {.62f, .95f, .37f};
    float out = 0;
    for (int i = 0; i < 3; i++) {
      auto &c = chirp_[i];
      c.at -= 1.f / OUT_RATE;
      if (c.at < -.105f) c.at = GAP[i] * (.8f + .5f * noise_.chance()) + (noise_.chance() < .08f ? 2.5f : 0);
      if (c.at >= 0) continue;
      float in = -c.at / .035f, gate = sinf((in - floorf(in)) * 3.14159f);      // three clicks of 35 ms
      turn_[i] += HZ[i] / OUT_RATE; turn_[i] -= floorf(turn_[i]);
      out += LOUD[i] * gate * gate * sinf(turn_[i] * 6.28318f);
    }
    return out;
  }
  Noise noise_; Pink pink_; Filter a_, b_, c_, rumble_; Ping pings_[10]; Wave waves_[3]; Chirp chirp_[3];
  float wander_{0}, aim_{0}, level_{0}, level_aim_{0}, turn_[3]{}; uint32_t t_{0}; int what_{RAIN};
};

// Turns any stereo or mono sound into this clock's rate, keeping out what that rate can't carry.
class Resampler {
 public:
  static constexpr int TAPS = 24, PHASES = 64;
  void start(int rate, int channels) {
    if (rate == rate_ && channels == channels_) return;
    rate_ = rate; channels_ = channels; at_ = 0; step_ = rate / (float) OUT_RATE;
    float cut = .92f * std::min(1.f, OUT_RATE / (float) rate);
    table_.resize((PHASES + 1) * TAPS);
    for (int p = 0; p <= PHASES; p++) {
      float sum = 0;
      for (int k = 0; k < TAPS; k++) {
        float x = k - TAPS / 2 + 1 - p / (float) PHASES, a = 3.14159265f * x * cut;
        float v = (fabsf(a) < 1e-4f ? 1 : sinf(a) / a) * (.5f + .5f * cosf(6.2831853f * x / TAPS));
        table_[p * TAPS + k] = v; sum += v;
      }
      for (int k = 0; k < TAPS; k++) table_[p * TAPS + k] /= sum;
    }
    for (auto &h : hist_) h = 0;
  }
  // Calls out(sample) for every finished sample, -32768 to 32767.
  template<typename F> void run(const int16_t *in, int frames, F &&out) {
    for (int i = 0; i < frames; i++) {
      float x = channels_ == 2 ? (in[2 * i] + in[2 * i + 1]) * .5f : in[i];
      pos_ = (pos_ + 1) % TAPS;
      hist_[pos_] = hist_[pos_ + TAPS] = x;
      for (; at_ < 1; at_ += step_) {
        const float *t = &table_[(int) (at_ * PHASES + .5f) * TAPS], *h = &hist_[pos_ + 1];
        float s = 0;
        for (int k = 0; k < TAPS; k++) s += h[k] * t[k];
        out((int16_t) std::max(-32768.f, std::min(32767.f, s)));
      }
      at_ -= 1;
    }
  }
 protected:
  std::vector<float> table_; float hist_[2 * TAPS]{}, at_{0}, step_{1}; int pos_{0}, rate_{0}, channels_{0};
};

// Holds peaks under the speaker's limit so the rest can be louder. It hears 3 ms ahead, so the level eases down before a
// peak instead of cutting its top off.
class Press {
 public:
  static constexpr int AHEAD = 96;
  float next(float x) {
    float tall = fabsf(x);
    if (tall >= hold_) hold_ = tall, age_ = 0;
    else if (++age_ > AHEAD) hold_ += (tall - hold_) * .0008f;        // about 40 ms to let go
    float goal = hold_ > TOP ? TOP / hold_ : 1;
    gain_ += (goal - gain_) * (goal < gain_ ? .05f : .0008f);
    float out = late_[at_] * gain_;
    late_[at_] = x;
    at_ = (at_ + 1) % AHEAD;
    return out;
  }
  void clear() { for (auto &l : late_) l = 0; hold_ = 0; gain_ = 1; }

 protected:
  static constexpr float TOP = Player::LIMIT * .97f;
  float late_[AHEAD]{}, hold_{0}, gain_{1}; int at_{0}, age_{0};
};

class Backdrop {
 public:
  // Where the radio's sound comes from; gives back how many samples there were.
  int (*radio)(int16_t *, int){nullptr};

  void start(int what, int loudness, int minutes) {
    std::lock_guard<std::mutex> hold(lock_);
    next_ = what; volume_ = loudness; count_ = minutes * 60LL * OUT_RATE; timed_ = minutes > 0;
    stop_ = false; waking_ = false;
  }
  // Instead of an alarm tone. The tone still comes if this makes no sound for a few seconds, whatever the reason, or if
  // nobody has answered after five minutes. That is decided here, by the speaker's own task: it needs neither the
  // internet nor the rest of the program.
  void wake(int what, int loudness, int tone, bool climb) {
    std::lock_guard<std::mutex> hold(lock_);
    what_ = -1; level_ = 0; next_ = what; volume_ = loudness; timed_ = false; stop_ = false;
    tone_ = tone; climb_ = climb; awake_ = quiet_ = window_ = 0; power_ = 0; heard_ = false; waking_ = true;
  }
  bool waking() const { return waking_; }
  void set_volume(int v) { volume_ = v; }
  void set_timer(int minutes) { std::lock_guard<std::mutex> hold(lock_); count_ = minutes * 60LL * OUT_RATE; timed_ = minutes > 0; }
  void stop(bool now = false) { std::lock_guard<std::mutex> hold(lock_); next_ = -1; stop_ = true; waking_ = false; if (now) what_ = -1, level_ = 0; }
  int playing() const { return stop_ || waking_ ? -1 : next_.load(); }           // what was chosen, or -1
  bool on_air() const { return !stop_ && next_ == RADIO; }     // needs the station, to listen or to wake
  bool busy() const { return what_ >= 0 || next_ >= 0; }
  int minutes_left() const { return timed_ ? (int) ((count_ + 60 * OUT_RATE - 1) / (60 * OUT_RATE)) : 0; }

  void add(float *out, int n) {
    std::lock_guard<std::mutex> hold(lock_);
    if (what_ < 0 && next_ < 0) return;
    if (waking_ && late_(n)) {
      player.start(ALARM + tone_, volume_, true, climb_);
      waking_ = false; what_ = -1; next_ = -1; stop_ = true;
      return;
    }
    if (what_ < 0) { what_ = next_.load(); level_ = 0; press_.clear(); deep_ = Filter{}; deep_.tune(150, 1.4f); if (what_ != RADIO) sleep_.start(what_); }
    float x = std::max(0, std::min(100, volume_.load())) / 100.f, goal = x * sqrtf(x);
    if (next_ != what_) goal = 0;                              // fading out, to change or to stop
    if (what_ == RADIO) {
      int16_t part[64];
      for (int i = 0; i < n; i += 64) {
        int want = std::min(64, n - i), got = radio == nullptr ? 0 : radio(part, want);
        for (int k = 0; k < want; k++) {
          float s = (k < got ? part[k] : 0) * (Player::LIMIT / 32768) * RADIO_LOUD;
          deep_.run(s);                 // the lowest notes don't come out of a small speaker, they only use up its strength
          out[i + k] += press_.next((s - deep_.low) * gain_(goal));
        }
        for (int k = 0; k < got; k++) power_ += (float) part[k] * part[k];
      }
    } else {
      for (int i = 0; i < n; i++) out[i] += press_.next(sleep_.next() * LOUD[what_] * gain_(goal));
      power_ += 1e6f * n;
    }
    if (goal == 0 && level_ < .0005f && next_ != what_) { what_ = -1; if (stop_) next_ = -1; }
    if (timed_ && next_ >= 0 && (count_ -= n) <= 0) { next_ = -1; stop_ = true; timed_ = false; }
  }

  static constexpr float FADE = 90;       // seconds the sleep timer takes to fade everything out

 protected:
  float gain_(float goal) {
    level_ += (goal - level_) * (goal > level_ ? .00004f : .00025f);      // about a second up, less down
    float end = timed_ ? std::min(1.f, count_ / (FADE * OUT_RATE)) : 1;
    if (waking_ && climb_) end = std::min(1.f, .3f + .7f * awake_ / (60.f * OUT_RATE));
    return level_ * end * end;
  }
  // While waking somebody: is it time for the tone after all?
  bool late_(int n) {
    awake_ += n; quiet_ += n; window_ += n;
    if (window_ >= OUT_RATE / 2) {
      if (power_ / window_ > 150.f * 150.f) quiet_ = 0, heard_ = true;
      window_ = 0; power_ = 0;
    }
    return quiet_ > (heard_ ? 10 : 6) * OUT_RATE || awake_ > 300LL * OUT_RATE;
  }
  // Brings each sound to about the same loudness at 100%; Press keeps the peaks in.
  static constexpr float LOUD[] = {33000, 28500, 100000, 115000, 28500}, RADIO_LOUD = 2.3f;
  Press press_;
  Filter deep_;
  SleepSound sleep_;
  std::atomic<int> what_{-1}, next_{-1}, volume_{50};
  std::atomic<bool> stop_{false}, timed_{false};
  std::atomic<int64_t> count_{0};
  float level_{0}, power_{0};
  std::atomic<bool> waking_{false};
  int tone_{0}, quiet_{0}, window_{0}; int64_t awake_{0}; bool climb_{true}, heard_{false};
  std::mutex lock_;
};
inline Backdrop backdrop;

// The clock's tones keep their own rate and are doubled here. While an alarm rings, nothing else is let through.
class Mixer {
 public:
  bool busy() const { return player.busy() || backdrop.busy(); }
  void fill(int16_t *out, int n) {       // n is even, 640 at most
    player.fill(half, n / 2);
    for (int i = 0; i < n / 2; i++) {
      float d = half[i];
      sum[2 * i] = b_;
      sum[2 * i + 1] = (9 * (b_ + c_) - a_ - d) * .0625f;
      a_ = b_, b_ = c_, c_ = d;
    }
    if (player.repeating()) backdrop.stop(true);
    else backdrop.add(sum, n);
    for (int i = 0; i < n; i++) {
      float tall = fabsf(sum[i]);
      tall_ = std::max(tall, tall_ * .99985f);
      if (tall_ > Player::LIMIT) sum[i] *= Player::LIMIT / tall_;
      out[i] = (int16_t) sum[i];
    }
  }
 protected:
  int16_t half[320]; float sum[640];      // not on the stack: the task that calls this has a small one
  float a_{0}, b_{0}, c_{0}, tall_{0};
};
inline Mixer mixer;

}  // namespace fam
