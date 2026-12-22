// g++ -std=gnu++20 -I ../common test_sounds.cpp && ./a.out [folder for wav files]
#include "../common/sounds.h"
#include <cassert>
#include <cstdio>
#include <string>
using namespace fam;
static std::vector<int16_t> run(Player &p, int most) {
  std::vector<int16_t> all;
  while (p.busy() && (int) all.size() < most) { int16_t b[320]; p.fill(b, 320); all.insert(all.end(), b, b + 320); }
  return all;
}
static int peak(const std::vector<int16_t> &v, size_t from = 0, size_t to = SIZE_MAX) { int m = 0; for (size_t i = from; i < std::min(to, v.size()); i++) m = std::max(m, abs(v[i])); return m; }
// How loud it seems: the loudest tenth of a second, counting low notes less, as ears and small speakers do.
static float loud(const std::vector<int16_t> &v) {
  double most = 0, sum = 0; std::vector<double> e(v.size());
  for (size_t i = 0; i < v.size(); i++) {
    double d = i ? (v[i] - v[i - 1]) * 1.9 : 0, s = 0.6 * v[i] + 0.4 * d;   // about level at 1 kHz and up, less below
    e[i] = s * s; sum += e[i]; if (i >= 1600) sum -= e[i - 1600];
    most = std::max(most, sum / 1600);
  }
  return sqrt(most);
}
int main(int argc, char **argv) {
  setbuf(stdout, nullptr);
  const char *names[] = {"button", "message", "welcome", "alarm-1-sunrise", "alarm-2-gentle-bells", "alarm-3-music-box", "alarm-4-birdsong", "alarm-5-classic-beep", "alarm-6-wake-up"};
  static_assert(ALARM + TONE_COUNT == 9);
  for (int k = 0; k < 9; k++) {
    Player p;
    p.start(k, 100);
    auto v = run(p, 200000);
    int jump = 0;
    for (size_t i = 1; i < v.size(); i++) jump = std::max(jump, abs(v[i] - v[i - 1]));
    printf("%s: %.2f s, peak %d, first %d, last %d, biggest step %d\n", names[k], v.size() / 16000.0, peak(v), v[0], v.back(), jump);
    assert(!p.busy() && abs(v[0]) < 50 && abs(v.back()) < 50);
    if (k == WELCOME) assert(peak(v) > 5000 && peak(v) < 7000);          // the quietest: nobody asked for it
    else if (k < ALARM) assert(peak(v) > 13000 && peak(v) < 21300);
    else assert(peak(v) > 16800 && peak(v) < 21300);                     // never at the limit, where it would distort
    if (argc > 1) {
      FILE *f = fopen((std::string(argv[1]) + "/" + names[k] + ".wav").c_str(), "wb");
      uint32_t n = v.size() * 2, r = 16000, h[] = {0x46464952, 36 + n, 0x45564157, 0x20746d66, 16, 0x10001, r, r * 2, 0x100002, 0x61746164, n};
      fwrite(h, 4, 11, f); fwrite(v.data(), 2, v.size(), f); fclose(f);
    }
  }
  float level[3];
  for (int k = 0; k < 3; k++) { Player q; q.start(k, 100); level[k] = 20 * log10(loud(run(q, 99999))); }
  printf("loudness against the button chime: message %+.1f dB, welcome %+.1f dB\n", level[1] - level[0], level[2] - level[0]);
  assert(level[1] <= level[0] + 0.5f && level[2] <= level[0] - 9);
  Player p;
  p.start(WELCOME, 0); assert(!p.busy());                    // off means off
  p.start(TAP, 50); int half = peak(run(p, 99999)); p.start(TAP, 100); assert(half * 3 < peak(run(p, 99999)));
  for (int tone = 0; tone < TONE_COUNT; tone++) {
    p.stop();
    p.start(ALARM + tone, 80, true);
    auto a = run(p, 16000 * 90);
    int early = peak(a, 0, 16000 * 1), late = peak(a, 16000 * 80);
    double power = 0; for (size_t i = 16000 * 70; i < a.size(); i++) power += (double) a[i] * a[i];
    printf("%s grows from %d to %d, average %.0f\n", TONES[tone], early, late, sqrt(power / (a.size() - 16000 * 70)));
    p.stop();
    p.start(ALARM + tone, 80, true, false);
    int flat = peak(run(p, 16000 * 5));
    printf("  without the climb: %d\n", flat);
    assert(flat > late * 0.9);
    assert(p.repeating() && late > early * 3 / 2 && late < Player::LIMIT && early > 500);
  }
  // Everything at once at full volume still stays under the limit, and isn't simply cut flat.
  int flat_tops = 0, top = 0; int16_t was = 0;
  for (int i = 0; i < 400; i++) {
    if (i % 3 == 0) p.start(ALARM + i % TONE_COUNT, 100, true, false);
    int16_t b[320]; p.fill(b, 320);
    for (int16_t v : b) { top = std::max(top, abs(v)); flat_tops += abs(v) >= Player::LIMIT - 1 && v == was; was = v; }
  }
  printf("worst case peak %d, flat tops %d\n", top, flat_tops);
  assert(top <= Player::LIMIT && flat_tops < 5);
  // A tone three times too loud: held under the limit with its shape kept, not flattened.
  float over = 0; int stuck = 0; float last = 0;
  for (int i = 0; i < 16000; i++) { float v = p.limit(64000 * sinf(i * 0.4f)); over = std::max(over, fabsf(v)); stuck += i > 100 && fabsf(v) > Player::LIMIT - 30 && v == last; last = v; }
  printf("too loud by three: peak %.0f, flattened %d\n", over, stuck);
  assert(over <= Player::LIMIT && stuck == 0);
  // Starting one tone over another doesn't click.
  p.start(ALARM + 5, 100); int16_t x[333], y[2]; p.fill(x, 333); p.start(ALARM, 100); p.fill(y, 2);
  assert(abs(y[0] - x[332]) < 5000);
  p.stop(); assert(!p.busy());
  puts("sounds: all passed");
}
