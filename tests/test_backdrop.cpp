// g++ -std=gnu++20 -O2 test_backdrop.cpp && ./a.out [folder for wav files]
#include "../common/backdrop.h"
#include <cassert>
#include <cstdio>
#include <string>
using namespace fam;
static std::vector<int16_t> run(float seconds) {
  std::vector<int16_t> all; int16_t b[640];
  while (all.size() < seconds * OUT_RATE) { mixer.fill(b, 640); all.insert(all.end(), b, b + 640); }
  return all;
}
static int peak(const std::vector<int16_t> &v, float from = 0, float to = 1e9) { int m = 0; for (size_t i = from * OUT_RATE; i < v.size() && i < to * OUT_RATE; i++) m = std::max(m, abs(v[i])); return m; }
static float rms(const std::vector<int16_t> &v, float from, float to) { double s = 0; size_t n = 0; for (size_t i = from * OUT_RATE; i < v.size() && i < to * OUT_RATE; i++, n++) s += (double) v[i] * v[i]; return sqrt(s / n); }
static void wav(const char *dir, std::string name, const std::vector<int16_t> &v) {
  FILE *f = fopen((std::string(dir) + "/" + name + ".wav").c_str(), "wb");
  uint32_t n = v.size() * 2, r = OUT_RATE, h[] = {0x46464952, 36 + n, 0x45564157, 0x20746d66, 16, 0x10001, r, r * 2, 0x100002, 0x61746164, n};
  fwrite(h, 4, 11, f); fwrite(v.data(), 2, v.size(), f); fclose(f);
}
static double at_hz(const std::vector<int16_t> &v, double hz) { double a = 0, b = 0; for (size_t i = 0; i < v.size(); i++) { double w = .5 - .5 * cos(6.283185307 * i / v.size()); a += w * v[i] * cos(6.283185307 * hz * i / OUT_RATE); b += w * v[i] * sin(6.283185307 * hz * i / OUT_RATE); } return 4 * sqrt(a * a + b * b) / v.size(); }
// The station itself, if there is a recording: mono, 16 bits, 32000 Hz.
static void station(const char *file, const char *dir) {
  static FILE *f; f = fopen(file, "rb"); if (f == nullptr) return;
  backdrop.radio = [](int16_t *o, int n) { return (int) fread(o, 2, n, f); };
  for (int vol : {100, 80, 50, 40}) {
    rewind(f); backdrop.start(RADIO, vol, 0); auto v = run(40);
    printf("station at %d%%: average %.0f, peak %d\n", vol, rms(v, 5, 40), peak(v)); assert(peak(v) <= Player::LIMIT);
    if (vol == 100) wav(dir, "Station", v);
    backdrop.stop(true); run(1);
  }
}
int main(int argc, char **argv) {
  setbuf(stdout, nullptr);
  // The clock's own tones come out exactly as loud as before, with nothing added up high.
  for (int k = 0; k < ALARM + TONE_COUNT; k++) {
    Player p; p.start(k, 100); int was = 0; int16_t b[320]; while (p.busy()) { p.fill(b, 320); for (int16_t x : b) was = std::max(was, abs(x)); }
    player.start(k, 100); int is = peak(run(7));
    printf("tone %d: peak %d, was %d\n", k, is, was);
    assert(is > was * .97 && is < was * 1.03);
  }
  player.start(TAP, 100); auto tap = run(.9); double tone = at_hz(tap, 1175), ghost = at_hz(tap, 16000 - 1175);
  printf("ghost of the tap tone: %.0f dB\n", 20 * log10(ghost / tone)); assert(ghost < tone * .001);
  assert(!mixer.busy());
  for (int k = 0; k < RADIO; k++) {
    backdrop.start(k, 100, 0);
    auto v = run(60);
    float low = 1e9, high = 0; for (int s = 5; s < 60; s += 5) { float r = rms(v, s, s + 5); low = std::min(low, r); high = std::max(high, r); }
    printf("%s: peak %d, average %.0f (5 s blocks %.0f to %.0f), first %d\n", BACKDROPS[k], peak(v), rms(v, 5, 60), low, high, v[0]);
    if (argc > 1) wav(argv[1], BACKDROPS[k], std::vector<int16_t>(v.begin(), v.begin() + 25 * OUT_RATE));
    assert(peak(v) > 9000 && peak(v) <= Player::LIMIT && abs(v[0]) < 50);
    backdrop.stop(); auto end = run(3); assert(!backdrop.busy() && peak(end, 2) == 0);
  }
  if (argc > 2) station(argv[2], argv[1]);
  // Volume, timer and fade
  backdrop.start(FAN, 50, 3); auto v = run(200);
  printf("timer: %.0f at 60 s, %.0f at 140 s, %.0f at 170 s, busy after: %d\n", rms(v, 60, 80), rms(v, 135, 145), rms(v, 168, 172), backdrop.busy());
  assert(rms(v, 135, 145) < rms(v, 60, 80) * .6 && rms(v, 168, 172) < rms(v, 60, 80) * .1 && !backdrop.busy() && peak(v, 182) == 0);
  // The alarm silences it at once, whatever it was, and it stays gone.
  backdrop.start(RADIO, 100, 0); backdrop.radio = [](int16_t *o, int n) { for (int i = 0; i < n; i++) o[i] = i & 8 ? 32767 : -32768; return n; };
  auto loud = run(3); printf("loudest possible radio: %d\n", peak(loud)); assert(peak(loud) <= Player::LIMIT);
  player.start(ALARM, 80, true); run(.1f); assert(!backdrop.busy() && player.busy()); player.stop(); assert(peak(run(1), .1) == 0);
  // A radio with nothing to give is silence, not a hang.
  backdrop.radio = [](int16_t *, int) { return 0; }; backdrop.start(RADIO, 100, 0); assert(peak(run(2)) == 0 && backdrop.playing() == RADIO); backdrop.stop(true); assert(!mixer.busy());
  // Waking up to something else than a tone.
  auto good = [](int16_t *o, int n) { static int t; for (int i = 0; i < n; i++) o[i] = 9000 * sinf(t++ * .2f); return n; };
  static int runs_dry; static auto give = +good;
  backdrop.radio = good; backdrop.wake(RADIO, 80, 2, true); auto w = run(65);
  printf("radio alarm: %.0f at 3 s, %.0f at 60 s, still the radio: %d\n", rms(w, 2, 4), rms(w, 58, 62), backdrop.waking());
  assert(rms(w, 58, 62) > rms(w, 2, 4) * 4 && backdrop.waking() && !player.busy() && backdrop.playing() == -1);
  run(240); assert(!backdrop.busy() && player.repeating());        // five minutes: the tone takes over
  backdrop.stop(true); player.stop(); assert(!mixer.busy());
  backdrop.radio = [](int16_t *, int) { return 0; };                // no internet
  backdrop.wake(RADIO, 80, 2, false); run(5); assert(!player.busy()); run(1.5); assert(player.repeating()); backdrop.stop(true); player.stop();
  backdrop.radio = [](int16_t *o, int n) { for (int i = 0; i < n; i++) o[i] = i & 1 ? 40 : -40; return n; };      // connected, but dead air
  backdrop.wake(RADIO, 80, 2, false); run(6.6); assert(player.repeating()); backdrop.stop(true); player.stop();
  runs_dry = 20 * OUT_RATE; backdrop.radio = [](int16_t *o, int n) { return (runs_dry -= n) > 0 ? give(o, n) : 0; };       // drops after 20 s
  backdrop.wake(RADIO, 80, 2, false); run(29); assert(!player.busy()); run(2.5); assert(player.repeating()); backdrop.stop(true); player.stop();
  backdrop.wake(WAVES, 80, 2, false); run(200); assert(backdrop.waking()); backdrop.stop(true); player.stop(); assert(!mixer.busy() && peak(run(12), .1) == 0);
  // Changing from one to another goes through silence
  backdrop.start(RAIN, 60, 0); run(5); backdrop.start(FAN, 60, 0); assert(backdrop.playing() == FAN); auto c = run(6); assert(rms(c, 4, 6) > 300); backdrop.stop(true);
  // Rates: a tone keeps its pitch and level, and what can't be carried is gone.
  for (int rate : {44100, 48000, 22050}) for (double hz : {1000., 9000., 19000.}) {
    if (hz > rate / 2) continue;
    Resampler r; r.start(rate, 2); std::vector<int16_t> in, out; for (int i = 0; i < rate; i++) { int16_t s = 16000 * sin(6.283185307 * hz * i / rate); in.push_back(s); in.push_back(s); }
    for (int i = 0; i < rate; i += 1024) r.run(&in[2 * i], std::min(1024, rate - i), [&](int16_t s) { out.push_back(s); });
    double level = hz < 16000 ? at_hz(out, hz) : 0; int top = 0; for (size_t i = 100; i < out.size(); i++) top = std::max(top, abs(out[i]));
    printf("%d Hz in, tone %.0f: %zu out, level %.0f, peak %d\n", rate, hz, out.size(), level, top);
    assert(abs((int) out.size() - OUT_RATE) < 3 && (hz < 16000 ? level > 14500 && level < 16500 : top < 900));
  }
  puts("backdrop: all passed");
}
