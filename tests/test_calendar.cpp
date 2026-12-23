#include "../common/calendar.h"
#include <cassert>
#include <iostream>
using namespace fam;
int main() {
  assert(day_number(1970, 1, 1) == 0 && day_number(2026, 12, 23) == 20810);
  for (int n = 20000; n < 40000; n++) {      // there and back, and the weekday
    auto t = day_date(n);
    assert(day_number(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday) == n && t.tm_wday == (n + 4) % 7);
  }
  Calendar c; int today = day_number(2026, 12, 23); c.open(today);
  assert(c.year == 2026 && c.month == 12 && c.rows() == 5 && c.lead() == 2);
  assert(!c.can_turn(-1) && c.can_turn(1));
  c.turn(1); assert(c.year == 2027 && c.month == 1 && c.lead() == 5 && c.rows() == 6 && c.day_at(5, 0) == day_number(2027, 1, 1) && !c.day_at(4, 0) && !c.day_at(1, 5) && c.day_at(0, 5) == day_number(2027, 1, 31));
  assert(!c.tap(today - 1) && !c.from);
  assert(!c.tap(today + 40) && c.from == today + 40);
  assert(!c.tap(today + 38) && c.from == today + 38);                      // earlier: a new arrival
  assert(!c.tap(today + 38 + 22) && c.from == today + 60 && !c.to);        // too long: a new arrival
  assert(c.tap(today + 63) && c.nights() == 3);
  assert(!c.tap(today + 5) && c.from == today + 5 && !c.to);               // third tap starts over
  assert(!c.tap(c.from) && !c.to);                                          // the same day twice is not a visit
  c.open(today); for (int i = 0; i < 20; i++) c.turn(1);
  assert(c.year == 2027 && c.month == 6);                                  // 180 days ahead, no further
  assert(!c.tap(today + 181) && !c.from); assert(!c.tap(today + 180) && c.tap(today + 185));
  c.open(day_number(2027, 2, 1)); assert(c.rows() == 5); c.open(day_number(2026, 2, 1)); assert(c.rows() == 4);
  std::cout << "calendar ok\n";
}
