#include "../common/clock.h"
#include <cassert>
#include <iostream>
#include <cstdlib>
using namespace fam;
int main() {
  assert(clock12(0, 5, true) == "12:05 AM" && clock12(12, 0, true) == "12:00 PM" && clock12(13, 7, false) == "1:07");
  assert(minutes_to_alarm(0, 1, 420, 420) == 0 && minutes_to_alarm(0, 1, 421, 420) == 1439);
  assert(minutes_to_alarm(1, 5, 421, 420) == 3 * 1440 - 1);  // Friday after the alarm: Monday
  assert(minutes_to_alarm(2, 0, 421, 420) == 6 * 1440 - 1);  // Sunday after: Saturday
  assert(in_night(23, 22, 7) && in_night(3, 22, 7) && !in_night(7, 22, 7) && !in_night(12, 22, 7) && in_night(1, 0, 6));
  assert(std::string(trend_text(0.03f)) == "Rising" && std::string(trend_text(-0.1f)) == "Falling fast");
  assert(sky_at(720, 450, 1050, false).top == 0x1B5596 && sky_at(60, 450, 1050, false).top == 0x07142B);
  assert(sky_at(450, 450, 1050, false).top == 0x35538C && sky_at(1300, 450, 1050, false).top == 0x07142B);
  struct tm t{}; t.tm_year = 126; t.tm_mon = 11; t.tm_mday = 30; t.tm_hour = 12;
  assert(day_text(add_days(t, 3)) == "Sat, Jan 2" && iso_at(add_days(t, 3), 15) == "2027-01-02T15:00:00");
  assert(printable("It\u2019s here \U0001F600!", 60) == "It's here !" && printable("abcdef", 3) == "abc");
  assert(url_text("St. Example, ME") == "St.%20Example%2C%20ME" && us_zone("Europe/Rome").hours == 0 && us_zone("America/Chicago").hours == 6);
  assert(glide(0) < 0.01f && glide(23) > 0.99f && glide(46) < 0.01f);
  for (int m = 1; m < 1440; m++) assert(fabsf(glide(m) - glide(m - 1)) < 0.08f);
  assert(fam::daylight(720, 450, 1050) == 1 && fam::daylight(0, 450, 1050) == 0 && fam::daylight(1439, 450, 1050) == 0);
  assert(fabsf(fam::daylight(450, 450, 1050) - 0.5f) < 0.01f && fabsf(fam::daylight(1050, 450, 1050) - 0.5f) < 0.01f);
  int spots = 0; for (int m = 1; m < 1440; m++) { auto a = nudge(m, 22, 26), b = nudge(m - 1, 22, 26); assert(abs(a.x) <= 22 && abs(a.y) <= 26); spots += a.x != b.x || a.y != b.y; }
  assert(spots > 1400);
  // The painted fade must average out to the true colour in every 8 x 8 block.
  static uint16_t px[480 * 320];
  paint_fade(px, 480, 320, 480, 0x07142B, 0x17355C);
  for (int by = 0; by < 40; by++) {
    double r = 0, b = 0;
    for (int i = 0; i < 64; i++) { uint16_t p = px[(by * 8 + i / 8) * 480 + i % 8]; r += (p >> 11) * 255.0 / 31 / 64; b += (p & 31) * 255.0 / 31 / 64; }
    double t = (by * 8 + 3.5) / 319;
    assert(std::abs(r - (7 + 16 * t)) < 0.6 && std::abs(b - (43 + 49 * t)) < 0.6);
  }
  assert(days_in(2028, 2) == 29 && days_in(2027, 2) == 28 && days_in(2026, 12) == 31);
  std::cout << "clock.h: all checks passed\n";
}
