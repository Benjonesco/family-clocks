// A month to tap an arrival and a leaving day on. One object draws all the days itself, which keeps it light on memory.
#pragma once
#include "clock.h"

namespace fam {

// Days since 1970, for plain date arithmetic (Howard Hinnant's method).
inline int day_number(int y, int m, int d) {
  y -= m <= 2;
  int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
inline struct tm day_date(int n) {
  time_t s = (time_t) n * 86400 + 43200;
  struct tm t;
  gmtime_r(&s, &t);
  return t;
}

constexpr int ARRIVALS[] = {10, 15, 19};      // the hours a visit can start

class Calendar {
 public:
  static constexpr int AHEAD = 180, LONGEST = 21;      // the lake house accepts a little more than this

  void open(int today, bool late = false) {      // late: too late to arrive today
    this->today = today; this->late_ = late;
    this->from = this->to = 0;
    struct tm t = day_date(today);
    this->year = t.tm_year + 1900; this->month = t.tm_mon + 1;
  }
  bool can_turn(int by) const {
    int m = this->year * 12 + this->month - 1 + by;
    return day_number(m / 12, m % 12 + 1, 1) <= this->today + AHEAD && m >= this->month_of_(this->today);
  }
  void turn(int by) {
    if (!this->can_turn(by)) return;
    int m = this->year * 12 + this->month - 1 + by;
    this->year = m / 12; this->month = m % 12 + 1;
  }
  int first() const { return day_number(this->year, this->month, 1); }
  int lead() const { return (this->first() + 4) % 7; }      // empty squares before the 1st; weeks start on Sunday
  int rows() const { return (this->lead() + days_in(this->year, this->month) + 6) / 7; }
  // The day in a square, or 0.
  int day_at(int col, int row) const {
    int d = row * 7 + col - this->lead();
    return col < 0 || col > 6 || d < 0 || d >= days_in(this->year, this->month) ? 0 : this->first() + d;
  }
  bool open_day(int day) const { return day >= this->today + this->late_ && day <= this->today + AHEAD + (this->from && !this->to ? LONGEST : 0); }
  // First tap: arriving. Second: leaving. An earlier day, or a third tap, starts over. True once both are chosen.
  bool tap(int day) {
    if (day == 0 || !this->open_day(day)) return false;
    if (this->from && !this->to && day > this->from && day <= this->from + LONGEST) { this->to = day; return true; }
    if (day > this->today + AHEAD) return false;
    this->from = day; this->to = 0;
    return false;
  }
  int nights() const { return this->to - this->from; }

  int today{0}, from{0}, to{0}, year{2027}, month{1};

 private:
  bool late_{false};
  static int month_of_(int day) { struct tm t = day_date(day); return (t.tm_year + 1900) * 12 + t.tm_mon; }
};
inline Calendar calendar;

#ifdef LV_SYMBOL_DUMMY      // there is a screen: not so in tests/test_calendar.cpp
// Draws `calendar` on obj, and calls picked() when a day is tapped.
inline void build_calendar(lv_obj_t *obj, const lv_font_t *font, void (*picked)(int)) {
  static const lv_font_t *f;
  static void (*then)(int);
  f = font; then = picked;
  lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(obj, [](lv_event_t *e) {
    auto *o = (lv_obj_t *) lv_event_get_target(e);
    lv_area_t a; lv_obj_get_coords(o, &a);
    auto *layer = lv_event_get_layer(e);
    int w = lv_area_get_width(&a) / 7, h = lv_area_get_height(&a) / calendar.rows();
    for (int i = 0; i < calendar.rows() * 7; i++) {
      int day = calendar.day_at(i % 7, i / 7);
      if (day == 0) continue;
      bool end = day == calendar.from || day == calendar.to, inside = calendar.to && day > calendar.from && day < calendar.to, on = calendar.open_day(day);
      lv_area_t c{a.x1 + i % 7 * w + 2, a.y1 + i / 7 * h + 2, a.x1 + (i % 7 + 1) * w - 3, a.y1 + (i / 7 + 1) * h - 3};
      lv_draw_rect_dsc_t r; lv_draw_rect_dsc_init(&r);
      r.radius = 10;
      r.bg_color = lv_color_hex(end ? 0xF0A35E : inside ? 0x8A6A45 : 0x1E4A42);
      r.bg_opa = on || end ? LV_OPA_COVER : LV_OPA_TRANSP;
      if (day == calendar.today) { r.border_width = 2; r.border_color = lv_color_hex(0xB9D8CF); }
      lv_draw_rect(layer, &r, &c);
      char n[4]; snprintf(n, sizeof n, "%d", day - calendar.first() + 1);
      lv_draw_label_dsc_t l; lv_draw_label_dsc_init(&l);
      l.font = f; l.text = n; l.text_local = 1; l.align = LV_TEXT_ALIGN_CENTER;
      l.color = lv_color_hex(end ? 0x12352F : on ? 0xFFFFFF : 0x5F857B);
      c.y1 += (lv_area_get_height(&c) - lv_font_get_line_height(f)) / 2;
      lv_draw_label(layer, &l, &c);
    }
  }, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_add_event_cb(obj, [](lv_event_t *e) {
    auto *o = (lv_obj_t *) lv_event_get_target(e);
    lv_area_t a; lv_obj_get_coords(o, &a);
    lv_point_t p; lv_indev_get_point(lv_indev_active(), &p);
    then(calendar.day_at((p.x - a.x1) * 7 / lv_area_get_width(&a), (p.y - a.y1) * calendar.rows() / lv_area_get_height(&a)));
  }, LV_EVENT_CLICKED, nullptr);
}
#endif

}  // namespace fam
