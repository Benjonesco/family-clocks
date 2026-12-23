// Plain logic for the family clocks. No ESPHome types in here, so it can be tested on a PC (tests/test_clock.cpp).
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <ctime>
#include <string>

namespace fam {

inline std::string clock12(int h, int m, bool ampm) {
  char b[16];
  int h12 = h % 12 == 0 ? 12 : h % 12;
  if (ampm) snprintf(b, sizeof b, "%d:%02d %s", h12, m, h < 12 ? "AM" : "PM");
  else snprintf(b, sizeof b, "%d:%02d", h12, m);
  return b;
}

// repeat: 0 every day, 1 weekdays, 2 weekends. dow: 0 Sunday .. 6 Saturday.
inline bool rings_on(int repeat, int dow) {
  bool weekend = dow == 0 || dow == 6;
  return repeat == 0 || (repeat == 1 && !weekend) || (repeat == 2 && weekend);
}
inline const char *repeat_text(int repeat) {
  return repeat == 1 ? "Weekdays" : repeat == 2 ? "Weekends" : "Every day";
}

// Minutes until the alarm next rings, counted from day `dow` at `now_min` minutes past midnight. 0 = this minute.
inline int minutes_to_alarm(int repeat, int dow, int now_min, int alarm_min) {
  for (int d = 0; d < 8; d++) {
    int left = d * 1440 + alarm_min - now_min;
    if (left >= 0 && rings_on(repeat, (dow + d) % 7)) return left;
  }
  return -1;
}

// The Christmas greeting is for Christmas 2026, through the 25th.
inline bool greeting_over(int year, int month, int day) { return year * 10000 + month * 100 + day > 20261225; }

// Is `hour` inside the night, which may run past midnight?
inline bool in_night(int hour, int from, int to) {
  if (from == to) return false;
  return from < to ? (hour >= from && hour < to) : (hour >= from || hour < to);
}

// Open-Meteo's WMO weather codes in everyday words.
inline const char *weather_text(int code, bool day) {
  switch (code) {
    case 0: return day ? "Sunny" : "Clear";
    case 1: return day ? "Mostly sunny" : "Mostly clear";
    case 2: return "Partly cloudy";
    case 3: return "Cloudy";
    case 45: case 48: return "Fog";
    case 51: case 53: case 55: return "Drizzle";
    case 56: case 57: case 66: case 67: return "Freezing rain";
    case 61: case 80: return "Light rain";
    case 63: case 81: return "Rain";
    case 65: case 82: return "Heavy rain";
    case 71: case 73: case 85: return "Snow";
    case 75: case 86: return "Heavy snow";
    case 77: return "Snow grains";
    case 95: case 96: case 99: return "Thunderstorm";
  }
  return "";
}
inline bool grey_sky(int code) { return code == 3 || code >= 45; }

inline float to_inhg(float hpa) { return hpa * 0.02953f; }

// Change in inHg over three hours.
inline const char *trend_text(float change) {
  if (change > 0.06f) return "Rising fast";
  if (change > 0.02f) return "Rising";
  if (change < -0.06f) return "Falling fast";
  if (change < -0.02f) return "Falling";
  return "Steady";
}
// The words an old barometer would use. A rule of thumb, not a forecast.
inline const char *baro_words(float inhg, float change) {
  if (change < -0.06f) return "Storm may be\non its way";
  if (change < -0.02f) return inhg > 30.2f ? "Fair for now" : "Rain possible";
  if (change > 0.02f) return inhg < 29.8f ? "Clearing up" : "Fair weather\nahead";
  if (inhg > 30.2f) return "Dry and\nsettled";
  if (inhg < 29.8f) return "Unsettled";
  return "Little change";
}

// Where to nudge the picture so nothing sits on the same dots for hours: a slow loop, a new spot every minute.
struct Nudge { int x, y; };
inline Nudge nudge(int minute, int reach_x, int reach_y) {
  return {(int) lroundf(reach_x * sinf(minute * 0.61f)), (int) lroundf(reach_y * sinf(minute * 0.37f))};
}

// How far across the screen the time sits, 0 left to 1 right: over and back in 46 minutes, a little every minute.
inline float glide(int minute) { return 0.5f - 0.5f * cosf(minute * 6.2832f / 46); }
// 0 at night, 1 in full daylight, fading over the same 40 minutes either side as the sky.
inline float daylight(int now, int rise, int set) {
  float up = (now - rise + 40) / 80.0f, down = (set + 40 - now) / 80.0f;
  return std::max(0.0f, std::min(1.0f, std::min(up, down)));
}

struct Sky { uint32_t top, bottom, back, front; };
inline uint32_t mix(uint32_t a, uint32_t b, float t) {
  if (t <= 0) return a;
  if (t >= 1) return b;
  uint32_t out = 0;
  for (int s = 16; s >= 0; s -= 8) {
    float x = (a >> s) & 255, y = (b >> s) & 255;
    out |= (uint32_t) (x + (y - x) * t + 0.5f) << s;
  }
  return out;
}
inline Sky mix(const Sky &a, const Sky &b, float t) {
  return {mix(a.top, b.top, t), mix(a.bottom, b.bottom, t), mix(a.back, b.back, t), mix(a.front, b.front, t)};
}
// Sky for a minute of the day, given sunrise and sunset in minutes. Fades through dawn and dusk.
inline Sky sky_at(int now, int rise, int set, bool grey) {
  const Sky night{0x07142B, 0x17355C, 0x12294A, 0x0B1D36}, glow{0x35538C, 0xE58F6B, 0x5B4E78, 0x3A3556},
      day{0x1B5596, 0x5F98CF, 0x3B6F9F, 0x1D4A73}, dull{0x4A5F75, 0x7F93A6, 0x586E82, 0x34495C};
  const Sky d = grey ? dull : day;
  const Sky g = grey ? mix(glow, dull, 0.6f) : glow;
  auto edge = [&](int t, const Sky &before, const Sky &after) {
    float x = (now - t) / 40.0f;  // 40 minutes either side
    return x < 0 ? mix(before, g, x + 1) : mix(g, after, x);
  };
  if (now < (rise + set) / 2) return edge(rise, night, d);
  return edge(set, d, night);
}

// Paint a top-to-bottom fade into a 16-bit picture. The screen has only 32 to 64 steps of each colour, which shows
// as bands, so each dot is rounded up or down in a fixed 8 x 8 pattern and the eye sees the shades in between.
inline void paint_fade(uint16_t *px, int width, int height, int stride, uint32_t top, uint32_t bottom) {
  static const uint8_t grid[8][8] = {{0, 32, 8, 40, 2, 34, 10, 42},   {48, 16, 56, 24, 50, 18, 58, 26},
                                     {12, 44, 4, 36, 14, 46, 6, 38},  {60, 28, 52, 20, 62, 30, 54, 22},
                                     {3, 35, 11, 43, 1, 33, 9, 41},   {51, 19, 59, 27, 49, 17, 57, 25},
                                     {15, 47, 7, 39, 13, 45, 5, 37},  {63, 31, 55, 23, 61, 29, 53, 21}};
  for (int y = 0; y < height; y++) {
    int level[3];   // in 1/64ths of a screen step
    for (int c = 0; c < 3; c++) {
      int s = 16 - 8 * c, a = (top >> s) & 255, b = (bottom >> s) & 255, steps = c == 1 ? 63 : 31;
      level[c] = (int) (((int64_t) a * (height - 1 - y) + (int64_t) b * y) * steps * 64 / (255LL * (height - 1)));
    }
    for (int x = 0; x < width; x++) {
      int g = grid[y & 7][x & 7], r5 = (level[0] + g) >> 6, g6 = (level[1] + g) >> 6, b5 = (level[2] + g) >> 6;
      px[y * stride + x] = (uint16_t) (std::min(r5, 31) << 11 | std::min(g6, 63) << 5 | std::min(b5, 31));
    }
  }
}

inline int days_in(int year, int month) {
  static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return month == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0) ? 29 : days[month - 1];
}

// Date arithmetic that ignores daylight saving: midday stays midday.
inline struct tm add_days(struct tm t, int days) {
  t.tm_mday += days;
  t.tm_hour = 12; t.tm_min = 0; t.tm_sec = 0; t.tm_isdst = -1;
  mktime(&t);
  return t;
}
inline std::string day_text(const struct tm &t) {
  char b[24];
  strftime(b, sizeof b, "%a, %b ", &t);
  return std::string(b) + std::to_string(t.tm_mday);
}
inline std::string iso_at(const struct tm &t, int hour) {
  char b[72];
  snprintf(b, sizeof b, "%04d-%02d-%02dT%02d:00:00", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, hour);
  return b;
}

// US time zones, for the town search: hours west of Greenwich in winter, and whether clocks change.
// hours = 0 means unknown: keep the current zone.
struct Zone { int hours; bool changes; };
inline Zone us_zone(const std::string &name) {
  if (name == "America/New_York" || name == "America/Detroit" || name == "America/Kentucky/Louisville" ||
      name == "America/Indiana/Indianapolis") return {5, true};
  if (name == "America/Chicago") return {6, true};
  if (name == "America/Denver" || name == "America/Boise") return {7, true};
  if (name == "America/Phoenix") return {7, false};
  if (name == "America/Los_Angeles") return {8, true};
  if (name == "America/Anchorage") return {9, true};
  if (name == "Pacific/Honolulu") return {10, false};
  if (name == "America/Adak") return {10, true};
  if (name == "America/Puerto_Rico") return {4, false};
  if (name == "Pacific/Guam") return {-10, false};
  return {0, false};
}
// For a web address: letters, digits and - . _ as they are, everything else as %XX.
inline std::string url_text(const std::string &in) {
  std::string out;
  for (unsigned char c : in) {
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '.' || c == '_') out += (char) c;
    else { char b[4]; snprintf(b, sizeof b, "%%%02X", c); out += b; }
  }
  return out;
}

// Only what the clock's fonts can draw: smart quotes become plain, anything else unknown is dropped.
inline std::string printable(const std::string &in, size_t max) {
  std::string out;
  for (size_t i = 0; i < in.size() && out.size() < max;) {
    unsigned char c = in[i];
    if (c < 0x80) { if (c == '\n' || c == '\r') out += ' '; else if (c >= 32 && c < 127) out += (char) c; i++; continue; }
    size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    std::string u = in.substr(i, n);
    if (u == "\u2019" || u == "\u2018") out += '\'';
    else if (u == "\u201C" || u == "\u201D") out += '"';
    else if (u == "\u2013" || u == "\u2014") out += '-';
    else if (u == "\u2026") out += "...";
    else if (u == "\u00A0") out += ' ';
    i += n;
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

}  // namespace fam
