#include "../common/alarms.h"
#include <cassert>
#include <iostream>
#include <cstdlib>
using namespace fam;

// A clock that starts on a Monday at midnight and is ticked once a second.
struct Bed {
  Alarms a;
  Alarm set[2]{{true, 390, 0}, {false, 420, 0}};
  time_t s{0};
  bool dark{false};
  int rings{0}, gave_up{0}, lit{0}, unlit{0};
  static time_t at(int h, int m, int sec = 0, int day = 0) { return day * 86400L + h * 3600 + m * 60 + sec; }
  int dow() const { return (1 + s / 86400) % 7; }
  int now() const { return s % 86400 / 60; }
  void to(time_t end) {
    for (; s < end; s++) {
      auto e = a.tick(set, s, dow(), now(), dark);
      if (e == Alarms::RING) rings++;
      if (e == Alarms::LIGHT_UP) lit++;
      if (e == Alarms::LIGHT_OFF) unlit++;
      if (e == Alarms::NOBODY_HOME) { gave_up++; a.stop(); }
    }
  }
};
using A = Alarms;

int main() {
  {  // One alarm, as before: rings, snoozes nine minutes, stops, and rings again tomorrow.
    Bed b; b.to(b.at(6, 30)); assert(b.rings == 0 && b.a.state() == A::WAITING);
    b.to(b.at(6, 30, 5)); assert(b.rings == 1 && b.a.state() == A::RINGING);
    b.a.snooze(b.s); b.to(b.at(6, 39, 5)); assert(b.rings == 1 && b.a.state() == A::SNOOZED);
    b.to(b.at(6, 39, 7)); assert(b.rings == 2);
    b.a.stop(); b.to(b.at(6, 30, 0, 1)); assert(b.rings == 2);
    b.to(b.at(6, 30, 1, 1)); assert(b.rings == 3);
  }
  {  // Stopped within its own minute: stays stopped.
    Bed b; b.to(b.at(6, 30, 2)); b.a.stop(); b.to(b.at(23, 0)); assert(b.rings == 1);
  }
  {  // Same time: one ring, one Stop. One Snooze brings back one ring.
    Bed b; b.set[1] = {true, 390, 0};
    b.to(b.at(6, 30, 5)); assert(b.rings == 1); b.a.stop(); assert(b.a.state() == A::WAITING);
    b.to(b.at(6, 30, 5, 1)); assert(b.rings == 2); b.a.snooze(b.s);
    b.to(b.at(6, 39, 6, 1)); assert(b.rings == 3); b.a.stop(); b.to(b.at(23, 0, 0, 1)); assert(b.rings == 3);
  }
  {  // A minute apart, the first stopped: the second still rings.
    Bed b; b.set[1] = {true, 391, 0};
    b.to(b.at(6, 30, 5)); b.a.stop(); b.to(b.at(6, 31, 1)); assert(b.rings == 2);
  }
  {  // The second starts while the first is ringing: no second start, one Stop for both, and a full 20 minutes from there.
    Bed b; b.set[1] = {true, 400, 0};
    b.to(b.at(6, 40, 5)); assert(b.rings == 1 && b.a.state() == A::RINGING);
    b.to(b.at(6, 59, 59)); assert(!b.gave_up); b.to(b.at(7, 0, 1)); assert(b.gave_up == 1);
    b.to(b.at(6, 40, 5, 1)); b.a.stop(); assert(b.a.state() == A::WAITING); b.to(b.at(23, 0, 0, 1)); assert(b.rings == 2);
  }
  {  // The second rings while the first is snoozed. Stop: the first still comes back at its own time.
    Bed b; b.set[1] = {true, 395, 0};
    b.to(b.at(6, 30, 5)); b.a.snooze(b.s);
    b.to(b.at(6, 35, 1)); assert(b.rings == 2 && b.a.state() == A::RINGING && b.a.snoozed(0) && !b.a.snoozed(1));
    b.a.stop(); assert(b.a.state() == A::SNOOZED && b.a.back() == b.at(6, 39, 5));
    b.to(b.at(6, 39, 6)); assert(b.rings == 3 && b.a.state() == A::RINGING);
    b.a.stop(); assert(b.a.state() == A::WAITING);
    // Snooze instead: nine quiet minutes, then one ring for both.
    b.to(b.at(6, 30, 5, 1)); b.a.snooze(b.s); b.to(b.at(6, 35, 5, 1)); assert(b.rings == 5); b.a.snooze(b.s);
    b.to(b.at(6, 44, 5, 1)); assert(b.rings == 5); b.to(b.at(6, 44, 6, 1)); assert(b.rings == 6);
    b.a.stop(); assert(b.a.state() == A::WAITING);
  }
  {  // The snoozed one comes back while the second is ringing: one ring goes on, Stop answers both.
    Bed b; b.set[1] = {true, 398, 0};
    b.to(b.at(6, 30, 5)); b.a.snooze(b.s); b.to(b.at(6, 40)); assert(b.rings == 2); b.a.stop();
    assert(b.a.state() == A::WAITING); b.to(b.at(23, 0)); assert(b.rings == 2);
  }
  {  // "Stop snoozing" one leaves the other alone.
    Bed b; b.set[1] = {true, 390, 0};
    b.to(b.at(6, 30, 5)); b.a.snooze(b.s); b.a.cancel(0); assert(b.a.state() == A::SNOOZED);
    b.a.cancel(1); assert(b.a.state() == A::WAITING); b.to(b.at(23, 0)); assert(b.rings == 1);
  }
  {  // Nobody home: ends after 20 minutes, and not the other one's snooze.
    Bed b; b.to(b.at(6, 49, 59)); assert(!b.gave_up); b.to(b.at(6, 51)); assert(b.gave_up == 1 && b.a.state() == A::WAITING);
  }
  {  // Moved by hand past, or onto, this very minute: tomorrow. A nap set right after a Stop does ring.
    Bed b; b.to(b.at(6, 30, 5)); b.a.stop();
    b.set[0].min = 395; b.a.touched(0, b.s); b.to(b.at(6, 35, 1)); assert(b.rings == 2); b.a.stop();
    b.set[0].min = 395; b.a.touched(0, b.s); b.to(b.at(23, 0)); assert(b.rings == 2);
    b.to(b.at(6, 35, 1, 1)); assert(b.rings == 3);
  }
  {  // Sunrise for whichever comes first, only in the dark, and off again when that alarm is switched off.
    Bed b; b.dark = true; b.set[1] = {true, 380, 0};
    b.to(b.at(6, 10)); assert(!b.lit); b.to(b.at(6, 10, 1)); assert(b.lit == 1 && b.a.state() == A::SUNRISE);
    b.to(b.at(6, 20, 1)); assert(b.rings == 1); b.a.stop();
    b.to(b.at(6, 21)); assert(b.lit == 2); b.set[0].on = false; b.to(b.at(6, 22)); assert(b.unlit == 1 && b.a.state() == A::WAITING);
  }
  {  // Weekday and weekend alarms: Friday's last, then Saturday's, then Monday's.
    Bed b; b.set[0] = {true, 390, 1}; b.set[1] = {true, 480, 2};
    b.s = b.at(12, 0, 0, 4); assert(b.dow() == 5);
    assert(b.a.next(b.set, b.s, b.dow(), b.now()) == 1);
    b.to(b.at(12, 0, 0, 6)); b.a.stop(); assert(b.rings == 2);
    int n = b.a.next(b.set, b.s, b.dow(), b.now()); assert(n == 0);
    assert(alarm_when(b.a.left(b.set, n, b.s, b.dow(), b.now()), b.dow(), b.now(), 390) == "6:30 AM");
    b.set[1].on = false; b.s = b.at(12, 0, 0, 4);
    assert(alarm_when(b.a.left(b.set, 0, b.s, b.dow(), b.now()), b.dow(), b.now(), 390) == "Mon 6:30 AM");
  }
  {  // The radio is fetched a minute ahead, for an alarm and for a snooze.
    Bed b; b.to(b.at(6, 28, 59)); assert(!b.a.soon(b.set, b.s, b.dow(), b.now())); b.to(b.at(6, 29)); assert(b.a.soon(b.set, b.s, b.dow(), b.now()));
    b.to(b.at(6, 30, 5)); assert(!b.a.soon(b.set, b.s, b.dow(), b.now())); b.a.snooze(b.s); assert(!b.a.soon(b.set, b.s, b.dow(), b.now()));
    b.to(b.at(6, 38, 5)); assert(b.a.soon(b.set, b.s, b.dow(), b.now()));
  }
  {  // The time jumps back during a snooze: still at most nine minutes.
    Bed b; b.to(b.at(6, 30, 5)); b.a.snooze(b.s); b.s -= 3600; b.to(b.s + 541); assert(b.rings == 2);
  }
  {  // Midnight and off.
    Bed b; b.set[0].min = 0; b.s = b.at(23, 59, 0); b.to(b.at(0, 0, 1, 1)); assert(b.rings == 1); b.a.stop();
    b.set[0].on = false; b.to(b.at(0, 0, 1, 2)); assert(b.rings == 1 && b.a.next(b.set, b.s, b.dow(), b.now()) == -1);
  }
  srand(1);  // Any mix of settings and taps: every due alarm is heard, and Stop always gives silence.
  for (int run = 0; run < 300; run++) {
    Bed b;
    for (auto &x : b.set) x = {rand() % 4 != 0, 360 + rand() % 30, rand() % 3};
    for (b.s = b.at(5, 59); b.s < b.at(7, 30);) {
      b.to(b.s + 1);
      int m = (b.s - 1) % 86400 / 60;
      if ((b.s - 1) % 60 == 0)
        for (auto &x : b.set) if (x.on && x.min == m && rings_on(x.repeat, b.dow())) assert(b.a.state() == A::RINGING);
      if (b.a.state() == A::RINGING && rand() % 40 == 0) {
        if (rand() % 2) b.a.snooze(b.s); else b.a.stop();
        assert(b.a.state() != A::RINGING);
      }
    }
  }
  std::cout << "alarms ok\n";
}
