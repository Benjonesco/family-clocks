#include "../common/room.h"
#include <cassert>
#include <iostream>
using namespace fam;
static void pack(uint8_t *b, float c, float rh) {
  int t = lroundf((c + 45) / 175 * 65535), h = lroundf((rh + 6) / 125 * 65535);
  b[0] = t >> 8; b[1] = t; b[2] = Room::sum(b); b[3] = h >> 8; b[4] = h; b[5] = Room::sum(b + 3);
}
int main() {
  const uint8_t known[] = {0xBE, 0xEF};
  assert(Room::sum(known) == 0x92);      // the example in Sensirion's datasheet
  Room r;
  uint8_t b[6];
  assert(!r.ok(0) && r.address() == 0x44);
  pack(b, 21.67f, 45);      // 71 F
  assert(r.take(b, 1000) && r.ok(1000) && r.degrees(0) == 71 && r.humidity(0) == 45);
  assert(r.ok(1000 + Room::KEEP - 1) && !r.ok(1000 + Room::KEEP));
  b[1] ^= 1; assert(!r.take(b, 2000)); b[1] ^= 1;      // damaged on the way
  uint8_t none[6] = {255, 255, 255, 255, 255, 255}, zero[6] = {};
  assert(!r.take(none, 2000) && !r.take(zero, 2000));
  // 5 degrees too warm inside the stand: the room is cooler, and its humidity higher.
  Room w; pack(b, 24.44f, 40); w.take(b, 0);
  assert(w.degrees(0) == 76 && w.degrees(-5) == 71 && w.humidity(-5) == 47);
  // Hovering at the halfway point shows one steady number.
  Room s; int seen = -1, flips = 0;
  for (uint32_t i = 0; i < 200; i++) { pack(b, (71.5f + (i % 2 ? 0.15f : -0.15f) - 32) / 1.8f, 45); s.take(b, i * 10000); int d = s.degrees(0); flips += seen >= 0 && d != seen; seen = d; }
  assert(flips == 0);
  // Tries the other addresses while nothing answers, and stays on the one that does.
  Room a;
  for (int i = 0; i < 3; i++) a.missed();
  assert(a.address() == 0x45);
  pack(b, 20, 50); a.take(b, 0); a.missed(); a.missed(); a.take(b, 1); a.missed(); assert(a.address() == 0x45);
  for (int i = 0; i < 9; i++) a.missed();
  assert(a.address() == 0x45);
  // The millisecond counter starts again after 49 days.
  Room o; pack(b, 20, 50); o.take(b, 0xFFFFF000u); assert(o.ok(500) && !o.ok(Room::KEEP));
  std::cout << "room.h: all checks passed\n";
}
