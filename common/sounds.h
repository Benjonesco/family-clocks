// The clock's sounds, made on the fly: soft bells with a fading echo. Plain C++, tested on a PC.
// One task asks for samples while another starts and stops sounds, hence the lock.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace fam {

// Sounds 3 and up are the alarm tones, from gentle to hard to sleep through.
enum Sound { TAP, NOTE, WELCOME, ALARM };
inline const char *const TONES[] = {"Sunrise", "Gentle bells", "Music box", "Birdsong", "Classic beep", "Wake up!"};
constexpr int TONE_COUNT = 6;

class Player {
 public:
  static constexpr int RATE = 16000;

  // Loudness 0 to 100, as set on the clock. An alarm repeats until stopped, either
  // climbing from soft to that loudness in about a minute, or there from the first note.
  void start(int what, int loudness, bool repeat = false, bool climb = true) {
    std::lock_guard<std::mutex> hold(this->lock_);
    this->tail_ = this->busy() ? this->last_ : 0;      // let what was playing fade instead of cutting it off
    const Tune &tune = tunes_()[std::max(0, std::min(ALARM + TONE_COUNT - 1, what))];
    float x = std::max(0, std::min(100, loudness)) / 100.0f;
    this->gain_ = x * x * tune.level;      // ears hear steps of the square as even
    this->soft_ = tune.soft;
    this->smooth_ = 0;
    this->quick_ = what == TAP;
    this->grow_ = repeat && climb ? tune.softest : 1.0f;
    this->step_ = (1 - tune.softest) * tune.seconds / 60;
    this->repeat_ = repeat;
    this->echo_mix_ = tune.echo;
    this->length_ = (int) (RATE * tune.seconds);
    this->now_ = 0;
    if (this->gain_ == 0) { this->length_ = 0; return; }
    this->voices_.clear();
    for (auto &b : tune.bells) this->voices_.push_back(Voice(b));
    if (this->line_.empty()) this->line_.assign(DELAY, 0.0f);
    if (what >= ALARM) std::fill(this->line_.begin(), this->line_.end(), 0.0f);
  }
  void stop() {
    std::lock_guard<std::mutex> hold(this->lock_);
    this->length_ = 0;
    std::fill(this->line_.begin(), this->line_.end(), 0.0f);
  }
  bool busy() const { return this->now_ < this->length_; }
  bool quick() const { return this->quick_; }      // a button chime: worth playing without waiting for the amplifier
  bool repeating() const { return this->busy() && this->repeat_; }

  // The next n samples. Silence once the sound is over.
  void fill(int16_t *out, size_t n) {
    std::lock_guard<std::mutex> hold(this->lock_);
    for (size_t i = 0; i < n; i++) {
      if (!this->busy()) { out[i] = 0; continue; }
      float s = 0;
      for (auto &v : this->voices_) s += v.next(this->now_);
      s *= this->gain_ * this->grow_;
      this->smooth_ += this->soft_ * (s - this->smooth_);    // takes the edge off the highs
      s = this->smooth_;
      // Echo: each bounce is quieter and duller than the last.
      float back = this->line_[this->at_];
      this->dull_ += 0.45f * (back - this->dull_);
      this->line_[this->at_] = s + 0.48f * this->dull_;
      this->at_ = (this->at_ + 1) % DELAY;
      s += this->echo_mix_ * back;
      int left = this->length_ - this->now_;
      if (left < RATE / 10 && !this->repeat_) s *= left / (RATE / 10.0f);
      this->last_ = s;
      this->tail_ *= 0.97f;
      s += this->tail_;
      out[i] = (int16_t) this->limit(s * SCALE);
      if (++this->now_ >= this->length_ && this->repeat_) {
        this->now_ = 0;
        this->grow_ = std::min(1.0f, this->grow_ + this->step_);
        for (auto &v : this->voices_) v.reset();
      }
    }
  }

  // Set by ear on the real clock. The sound chip turns this into its full output at 32767, with no gain of its own, and
  // cuts the wave flat beyond that. 100% stays about 4 dB below, and the tones are made to stay under LIMIT.
  static constexpr float SCALE = 107500;
  // If anything doesn't, the volume dips for a moment, which sounds natural, instead of the wave being cut flat.
  static constexpr float LIMIT = 21500;
  float limit(float x) {
    float tall = fabsf(x);
    this->tall_ = std::max(tall, this->tall_ * 0.9997f);      // recovers over about a fifth of a second
    if (this->tall_ > LIMIT) x *= LIMIT / this->tall_;
    return std::max(-LIMIT, std::min(LIMIT, x));
  }

 protected:
  static constexpr int DELAY = RATE * 17 / 100;   // 170 ms between bounces
  enum Kind { BELL, BEEP, BIRD };
  // Start second, pitch, level, and `ring`: for a bell the seconds to fade to a third, otherwise how long it lasts.
  // swell: seconds to reach full level. bend: how far a bird's pitch slides, as a multiple of where it began.
  struct Bell { float at, hz, level, ring; Kind kind = BELL; float swell = 0.008f, bend = 1; };
  // level: overall. soft: 1 leaves the highs alone, less dulls them. The button chime is right as it is; the rest are
  // set by ear and by test_sounds.cpp so that chimes match it and no alarm passes the limit.
  struct Tune { float seconds, echo, softest; std::vector<Bell> bells; float level = 1, soft = 1; };

  static const std::vector<Tune> &tunes_() {
    static const std::vector<Tune> all = [] {
      std::vector<Tune> t{
          {0.75f, .30f, 1, {{0, 1175, .22f, .045f}}, 1.3f},
          {1.7f, .42f, 1, {{0, 880, .30f, .30f, BELL, .015f}, {.17f, 1175, .30f, .40f, BELL, .015f}}, .50f, .6f},
          {4.0f, .42f, 1, {{0, 523, .24f, .55f, BELL, .12f}, {.30f, 659, .24f, .55f, BELL, .12f}, {.60f, 784, .24f, .60f, BELL, .12f}, {.95f, 1047, .22f, .85f, BELL, .12f}}, .15f, .6f},
          // Sunrise: slow notes that swell and overlap
          {6.4f, .40f, .30f, {{0, 523, .30f, 1.3f, BELL, .5f}, {1.4f, 784, .30f, 1.3f, BELL, .5f}, {2.8f, 659, .30f, 1.3f, BELL, .5f}, {4.2f, 1047, .30f, 1.1f, BELL, .5f}}, .60f, .6f},
          // Gentle bells
          {2.8f, .15f, .35f, {{0, 523, .5f, .35f, BELL, .02f}, {.22f, 659, .5f, .35f, BELL, .02f}, {.44f, 784, .5f, .35f, BELL, .02f}, {.66f, 1047, .5f, .6f, BELL, .02f}, {1.1f, 784, .45f, .35f, BELL, .02f}, {1.32f, 1047, .5f, .7f, BELL, .02f}}, .255f, .6f},
      };
      // Music box: a turning little tune, high and plucked
      Tune box{4.0f, .25f, .35f, {}, .37f, .55f};
      const float tune[] = {1319, 1047, 784, 1047, 1319, 1568, 1319, 1047, 1175, 988, 784, 988, 1175, 1047};
      for (int i = 0; i < 14; i++) box.bells.push_back({i * .23f, tune[i], .45f, i == 13 ? .45f : .20f, BELL, .012f});
      t.push_back(box);
      // Birdsong: two calls and an answer
      Tune bird{4.2f, .25f, .35f, {}, .35f, .6f};
      for (int i = 0; i < 3; i++) bird.bells.push_back({i * .20f, 1700, .5f, .13f, BIRD, .02f, 1.45f});
      bird.bells.push_back({.66f, 2400, .5f, .28f, BIRD, .02f, .70f});
      for (int i = 0; i < 7; i++) bird.bells.push_back({1.5f + i * .085f, 2100, .42f, .06f, BIRD, .012f, .80f});
      bird.bells.push_back({2.5f, 1500, .5f, .22f, BIRD, .03f, 1.5f});
      bird.bells.push_back({2.8f, 2200, .5f, .25f, BIRD, .03f, .75f});
      t.push_back(bird);
      // Classic beep: four and a rest
      Tune beep{1.2f, 0, .30f, {}, .25f, .5f};
      for (int i = 0; i < 4; i++) beep.bells.push_back({i * .16f, 1000, 1.05f, .10f, BEEP, .012f});
      t.push_back(beep);
      // Wake up!: two pitches in turn with no rest, and never very soft
      Tune wake{1.2f, 0, .45f, {}, .175f, .6f};
      for (int i = 0; i < 8; i++) wake.bells.push_back({i * .15f, i % 2 ? 1320.0f : 990.0f, 1.45f, .14f, BEEP, .010f});
      t.push_back(wake);
      return t;
    }();
    return all;
  }

  // Up to three sine waves, each turned by a small fixed angle per sample, which is much cheaper than calling sinf.
  struct Voice {
    explicit Voice(const Bell &b) : bell(b), first((int) (b.at * RATE)), swell(std::max(1, (int) (b.swell * RATE))) {
      const float times[3] = {1, b.kind == BEEP ? 3.0f : 2.0f, b.kind == BEEP ? 5.0f : 3.01f}, fade[3] = {1, 0.45f, 0.22f};
      waves = b.kind == BIRD ? 1 : 3;
      last = (int) (RATE * (b.kind == BELL ? b.swell + b.ring * 8 : b.ring));
      for (int k = 0; k < 3; k++) {
        turn[k] = 6.28318f * b.hz * times[k] / RATE;
        float keep = b.kind == BELL ? expf(-1.0f / (b.ring * fade[k] * RATE)) : 1.0f;
        c[k] = cosf(turn[k]) * keep; s[k] = sinf(turn[k]) * keep;
      }
      float slide = turn[0] * (b.bend - 1) / last;     // a bird's angle grows or shrinks by this each sample
      sc = cosf(slide); ss = sinf(slide);
      this->reset();
    }
    void reset() {
      const float ring[3] = {.78f, .16f, .06f}, beep[3] = {.86f, .11f, .03f};
      for (int k = 0; k < 3; k++) { re[k] = (bell.kind == BEEP ? beep : bell.kind == BIRD ? ONE : ring)[k] * bell.level; im[k] = 0; }
      c[0] = cosf(turn[0]) * (bell.kind == BELL ? expf(-1.0f / (bell.ring * RATE)) : 1.0f);
      s[0] = sinf(turn[0]) * (bell.kind == BELL ? expf(-1.0f / (bell.ring * RATE)) : 1.0f);
    }
    float next(int now) {
      int t = now - first;
      if (t < 0 || t >= last) return 0;
      float sum = 0;
      for (int k = 0; k < waves; k++) {
        float r = re[k] * c[k] - im[k] * s[k];
        im[k] = re[k] * s[k] + im[k] * c[k];
        re[k] = r;
        sum += im[k];
      }
      if (bell.kind == BIRD) { float x = c[0] * sc - s[0] * ss; s[0] = c[0] * ss + s[0] * sc; c[0] = x; }
      if (t < swell) sum *= t / (float) swell;                                        // no click at the start
      if (bell.kind != BELL && last - t < swell) sum *= (last - t) / (float) swell;   // nor at the end
      return sum;
    }
    static constexpr float ONE[3] = {1, 0, 0};
    Bell bell; int first, swell, last{0}, waves{3}; float turn[3], c[3], s[3], re[3], im[3], sc{1}, ss{0};
  };
  std::vector<Voice> voices_;
  std::vector<float> line_;
  float gain_{0}, grow_{1}, echo_mix_{0}, dull_{0}, step_{0}, last_{0}, tail_{0}, soft_{1}, smooth_{0}, tall_{0};
  int now_{0}, length_{0}, at_{0};
  bool repeat_{false}, quick_{false};
  std::mutex lock_;
};

inline Player player;

}  // namespace fam
