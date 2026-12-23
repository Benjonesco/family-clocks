// Two alarms that know nothing of each other's settings but share one bell. No ESPHome types in here, so it can be tested
// on a PC (tests/test_alarms.cpp).
//
// - Both at once, or one starting while the other rings: one ring, and Stop or Snooze answers both.
// - One starting while the other is snoozed: it rings. Stop ends only the one that is ringing, so the snoozed one still comes
//   back: it may be somebody else's. Snooze gives nine quiet minutes, then both.
#pragma once
#include <algorithm>
#include "clock.h"

namespace fam {

struct Alarm { bool on; int min, repeat; };

class Alarms {
 public:
  static constexpr int COUNT = 2, SNOOZE = 9 * 60, GIVE_UP = 20 * 60, SUNRISE_MIN = 10;
  enum State { WAITING, SUNRISE, RINGING, SNOOZED };
  enum Event { NOTHING, LIGHT_UP, LIGHT_OFF, RING, NOBODY_HOME };

  // Once a second. s: seconds since 1970, dow: 0 Sunday, now: minutes past midnight, dark: the night page is showing.
  Event tick(const Alarm *set, time_t s, int dow, int now, bool dark) {
    bool joined = false;
    for (int i = 0; i < COUNT; i++) {
      this->back_[i] = std::min(this->back_[i], s + SNOOZE);      // the time was put back meanwhile
      bool due = this->left(set, i, s, dow, now) == 0;
      if (due) this->rung_[i] = s / 60;
      if (!due && (this->back_[i] == 0 || s < this->back_[i])) continue;
      this->back_[i] = 0;
      if (!this->ringing_[i]) joined = this->ringing_[i] = true;
    }
    this->since_ = std::min(this->since_, s);
    if (joined) {
      this->since_ = s;      // the second one gets its full time too
      bool already = this->state_ == RINGING;
      this->state_ = RINGING;
      return already ? NOTHING : RING;
    }
    if (this->state_ == RINGING) return s - this->since_ >= GIVE_UP ? NOBODY_HOME : NOTHING;
    if (this->state_ == SNOOZED) return NOTHING;
    int left = this->next_left(set, s, dow, now);
    bool soon = left >= 1 && left <= SUNRISE_MIN;
    if (this->state_ == SUNRISE && !soon) { this->state_ = WAITING; return LIGHT_OFF; }
    if (this->state_ == WAITING && soon && dark) { this->state_ = SUNRISE; return LIGHT_UP; }
    return NOTHING;
  }

  // Stop ends what is ringing. An alarm that is only snoozed still comes back.
  void stop() {
    for (bool &r : this->ringing_) r = false;
    this->settle_();
  }
  void snooze(time_t s) {
    for (int i = 0; i < COUNT; i++) {
      if (this->ringing_[i] || this->back_[i]) this->back_[i] = s + SNOOZE;
      this->ringing_[i] = false;
    }
    this->settle_();
  }
  // "Stop snoozing" for one of them.
  void cancel(int i) {
    this->back_[i] = 0;
    if (this->state_ == SNOOZED) this->settle_();
  }
  // Switched on or moved by hand. If it now says this very minute, that means tomorrow.
  void touched(int i, time_t s) { this->rung_[i] = s / 60; }
  void reset() { *this = Alarms(); }

  // Minutes until alarm i rings by itself: 0 this minute, -1 never.
  int left(const Alarm *set, int i, time_t s, int dow, int now) const {
    if (!set[i].on) return -1;
    if (this->rung_[i] != s / 60) return minutes_to_alarm(set[i].repeat, dow, now, set[i].min);
    return 1 + minutes_to_alarm(set[i].repeat, (dow + (now + 1) / 1440) % 7, (now + 1) % 1440, set[i].min);
  }
  // Which one rings next, or -1.
  int next(const Alarm *set, time_t s, int dow, int now) const {
    int best = -1, least = 0;
    for (int i = 0; i < COUNT; i++) {
      int l = this->left(set, i, s, dow, now);
      if (l >= 0 && (best < 0 || l < least)) best = i, least = l;
    }
    return best;
  }
  // Minutes until the first of them rings, or -1.
  int next_left(const Alarm *set, time_t s, int dow, int now) const {
    int i = this->next(set, s, dow, now);
    return i < 0 ? -1 : this->left(set, i, s, dow, now);
  }
  // Within a minute of ringing: time to fetch the radio station.
  bool soon(const Alarm *set, time_t s, int dow, int now) const {
    if (this->state_ == RINGING) return false;
    for (int i = 0; i < COUNT; i++)
      if (this->left(set, i, s, dow, now) == 1 || (this->back_[i] && this->back_[i] - s <= 60)) return true;
    return false;
  }
  State state() const { return this->state_; }
  bool snoozed(int i) const { return this->back_[i] != 0; }
  time_t back(int i) const { return this->back_[i]; }
  // When the first snoozed one comes back, or 0.
  time_t back() const {
    time_t first = 0;
    for (time_t b : this->back_) if (b && (!first || b < first)) first = b;
    return first;
  }

 private:
  void settle_() { this->state_ = this->back() ? SNOOZED : WAITING; }
  State state_{WAITING};
  bool ringing_[COUNT]{};
  time_t back_[COUNT]{}, rung_[COUNT]{}, since_{0};      // rung_: the minute it last rang
};

inline Alarms alarms;

// "Alarm" for the clock face: the time, with the day when it isn't within the next 24 hours.
inline std::string alarm_when(int left, int dow, int now, int min) {
  static const char *days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  return (left >= 1440 ? std::string(days[(dow + (now + left) / 1440) % 7]) + " " : "") + clock12(min / 60, min % 60, true);
}

}  // namespace fam
