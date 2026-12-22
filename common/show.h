// The full-screen messages: a pulsing heart, a hug and so on. A message carries only a short code; the pictures live
// here and are drawn from circles, lines and triangles, so they need no memory of their own.
// To add one: a line in PICTURES and a case in paint(), and test it: what moves must stay inside its box. A clock that doesn't know a code shows the words instead.
#pragma once
#include <cmath>
#include <cstring>
#include <string>
#include "lvgl.h"

namespace fam {

struct Picture {
  const char *code, *name, *before, *one, *many;      // before + sender + one, or many when the sender is a couple
  uint32_t back;
  int8_t move[4];      // the part that moves: left, top, right, bottom
};
// In the order they are offered, nine to a page.
inline constexpr Picture PICTURES[] = {
    {"heart", "Heart", "", " sent you a heart", " sent you a heart", 0x3A0F24, {-87, -83, 87, 77}},
    {"hug", "Hug", "", " sent you a hug", " sent you a hug", 0x2B2350, {-90, -100, 90, 112}},
    {"thinking", "Thinking of you", "", " is thinking of you", " are thinking of you", 0x24506E, {-92, -68, 92, 96}},
    {"morning", "Good morning", "Good morning from ", "", "", 0x2A6894, {-86, -86, 86, 104}},
    {"night", "Good night", "Good night from ", "", "", 0x0B1634, {-62, -100, 86, 62}},
    {"well", "Get well soon", "Get well soon, from ", "", "", 0x17504A, {-85, -80, 85, 76}},
    {"miss", "Miss you", "", " misses you", " miss you", 0x34305F, {-92, -92, 92, 34}},
    {"thanks", "Thank you", "Thank you, from ", "", "", 0x2C4F63, {-64, -100, 64, 62}},
    {"laugh", "Laugh", "", " sent you a laugh", " sent you a laugh", 0x5A3510, {-72, -72, 72, 76}},
    {"christmas", "Merry Xmas", "Merry Christmas from ", "", "", 0x5E1826, {-62, -104, 62, 74}},
    {"birthday", "Birthday", "Happy birthday from ", "", "", 0x47235A, {-52, -56, 52, -20}},
    {"congrats", "Congrats", "Congratulations from ", "", "", 0x1F3F78, {-88, -90, 88, 88}},
    {"coffee", "Coffee", "Coffee time, from ", "", "", 0x3E281C, {-46, -90, 44, 60}},
    {"snow", "Snow", "Let it snow, from ", "", "", 0x1D4568, {-74, -20, 74, 20}},
};
inline constexpr int PICTURE_COUNT = sizeof(PICTURES) / sizeof(PICTURES[0]);

inline int picture(const std::string &code) {
  for (int i = 0; i < PICTURE_COUNT; i++)
    if (code == PICTURES[i].code) return i;
  return -1;
}
inline std::string picture_words(int i, const std::string &who) {
  auto &p = PICTURES[i];
  return p.before + who + (who.find(" and ") != std::string::npos ? p.many : p.one);
}

// Draws in the picture's own units: 0,0 is the middle, about 100 up and down and 120 to each side.
// "see" fades a shape towards the background. It is mixed, not see-through, so overlapping pieces don't show.
class Brush {
 public:
  Brush(lv_layer_t *layer, float x, float y, float scale, uint32_t back) : l_(layer), x_(x), y_(y), k_(scale), back_(back) {}

  void box(float x, float y, float w, float h, float r, uint32_t color, float see = 1) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = mix_(color, see);
    d.bg_opa = LV_OPA_COVER;
    d.radius = (int) lroundf(r * k_);
    lv_area_t a = {px_(x), py_(y), px_(x + w) - 1, py_(y + h) - 1};
    if (see > .02f && a.x2 >= a.x1 && a.y2 >= a.y1) lv_draw_rect(l_, &d, &a);
  }
  void disc(float x, float y, float r, uint32_t color, float see = 1) { box(x - r, y - r, 2 * r, 2 * r, 999, color, see); }
  void line(float x1, float y1, float x2, float y2, float w, uint32_t color, float see = 1) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = mix_(color, see);
    d.width = std::max(1, (int) lroundf(w * k_));
    d.round_start = d.round_end = 1;
    d.p1.x = px_(x1), d.p1.y = py_(y1), d.p2.x = px_(x2), d.p2.y = py_(y2);
    if (see > .02f) lv_draw_line(l_, &d);
  }
  // Degrees clockwise from the right, so 0 to 180 is a smile. As wide as its radius, it's a filled slice.
  void arc(float x, float y, float r, float w, int from, int to, uint32_t color) {
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.color = lv_color_hex(color);
    d.width = std::max(1, (int) lroundf(w * k_));
    d.center.x = px_(x), d.center.y = py_(y);
    d.radius = std::max(1, (int) lroundf(r * k_));
    d.start_angle = from, d.end_angle = to;
    d.rounded = w < r;
    lv_draw_arc(l_, &d);
  }
  void tri(float x1, float y1, float x2, float y2, float x3, float y3, uint32_t color, float see = 1) {
    lv_draw_triangle_dsc_t d;
    lv_draw_triangle_dsc_init(&d);
    d.color = mix_(color, see);
    d.p[0].x = px_(x1), d.p[0].y = py_(y1), d.p[1].x = px_(x2), d.p[1].y = py_(y2), d.p[2].x = px_(x3), d.p[2].y = py_(y3);
    if (see > .02f) lv_draw_triangle(l_, &d);
  }
  void heart(float x, float y, float s, uint32_t color, float see = 1) {
    float h = s * 0.62f, r = h * 0.7071f;      // a square on its corner, with a half circle on each upper side
    disc(x - h / 2, y - h / 2, r, color, see), disc(x + h / 2, y - h / 2, r, color, see);
    float o = 1 / k_;
    tri(x - h, y, x + o, y - h, x + o, y + h, color, see), tri(x + h, y, x - o, y - h, x - o, y + h, color, see);
  }

 private:
  lv_color_t mix_(uint32_t color, float see) const {
    return lv_color_mix(lv_color_hex(color), lv_color_hex(back_), (uint8_t) (std::min(1.f, std::max(0.f, see)) * 255));
  }
  int px_(float v) const { return (int) lroundf(x_ + v * k_); }
  int py_(float v) const { return (int) lroundf(y_ + v * k_); }
  lv_layer_t *l_;
  float x_, y_, k_;
  uint32_t back_;
};

inline float wave(float t, float seconds, float shift = 0) { return sinf((t / seconds + shift) * 6.2832f); }
inline float beat(float t) {     // lub-dub, then a rest
  float p = fmodf(t, 1.5f), a = (p - .16f) / .09f, b = (p - .46f) / .11f;
  return expf(-a * a) + .6f * expf(-b * b);
}

// The small things that drift: number n of a picture at time t. False when there are no more.
struct Bit { float x, y, r, see; };
inline bool bit(int what, int n, float t, Bit &b) {
  const char *code = PICTURES[what].code;
  float a = fmodf(n * .7549f + .13f, 1), c = fmodf(n * .5698f + .41f, 1);       // evenly scattered, always the same
  if (!strcmp(code, "heart") || !strcmp(code, "well")) {
    if (n >= 7) return false;
    float p = fmodf(t / (6 + 3 * c) + c, 1);
    b = {(a - .5f) * 400 + 8 * wave(t, 4, a), 96 - 190 * p, 8 + 7 * c, .8f * sinf(p * 3.1416f)};
    if (fabsf(b.x) < 95) b.x += b.x < 0 ? -95 : 95;
  } else if (!strcmp(code, "night")) {
    if (n >= 16) return false;
    b = {(a - .5f) * 440, (c - .5f) * 180, 1.8f + 1.6f * c, .55f + .45f * wave(t, 3 + 3 * a, c)};
    if (fabsf(b.x) < 72) b.x += b.x < 0 ? -72 : 72;
  } else if (!strcmp(code, "laugh")) {
    if (n >= 6) return false;
    float p = fmodf(t / 1.3f + n / 6.f, 1), side = n % 2 ? 1 : -1;
    b = {side * (54 + 48 * p), -14 - 60 * p + 110 * p * p, 6, 1 - p * p};
  } else if (!strcmp(code, "birthday") || !strcmp(code, "congrats") || !strcmp(code, "snow") || !strcmp(code, "christmas")) {
    if (n >= 20) return false;
    float p = fmodf(t / (7 + 5 * a) + c, 1);
    b = {(a - .5f) * 460 + 10 * wave(t, 5, c), -104 + 208 * p, *code == 's' || code[1] == 'h' ? 2.5f + 2.5f * c : 4.5f, .9f};
  } else {
    return false;
  }
  return true;
}

inline constexpr uint32_t PAPER[] = {0xF9D65C, 0x6FD3C5, 0xF27A95, 0x8FB8FF};

inline void face(Brush &g, float x, float y, float r, uint32_t color, uint32_t ink) {     // eyes closed, content
  g.disc(x, y, r, color);
  g.arc(x - r * .36f, y - r * .02f, r * .17f, r * .08f, 190, 350, ink), g.arc(x + r * .36f, y - r * .02f, r * .17f, r * .08f, 190, 350, ink);
  g.disc(x - r * .58f, y + r * .24f, r * .13f, 0xF0959A), g.disc(x + r * .58f, y + r * .24f, r * .13f, 0xF0959A);
  g.arc(x, y + r * .2f, r * .26f, r * .08f, 20, 160, ink);
}

inline void paint(Brush &g, int what, float t, bool bits = true) {
  const std::string code = PICTURES[what].code;
  Bit b;
  auto each = [&](auto draw) { for (int n = 0; bits && bit(what, n, t, b); n++) draw(n); };
  if (code == "heart") {
    each([&](int) { g.heart(b.x, b.y, b.r * 1.3f, 0xF27A95, b.see); });
    float s = 104 * (1 + .09f * beat(t));
    g.heart(0, 4, s, 0xF0476A);
    g.disc(-s * .37f, -s * .32f, s * .1f, 0xF9A3B4);
  } else if (code == "hug") {
    float in = 5 * wave(t, 3.2f), up = 2 * wave(t, 1.6f);
    g.heart(0, -74 + 4 * wave(t, 2.1f), 26 * (1 + .12f * beat(t)), 0xF0476A);
    g.box(-82 + in, 34, 72, 80, 34, 0xE5A23F), g.box(10 - in, 34, 72, 80, 34, 0x5FA8BD);
    face(g, -40 + in, 2 + up, 44, 0xF6C177, 0x4A2F14), face(g, 40 - in, 2 - up, 44, 0x9CD6E2, 0x173A48);
    g.line(-52 + in, 74, 30 - in, 66, 17, 0xF6C177), g.line(56 - in, 86, -28 + in, 90, 17, 0x9CD6E2);
  } else if (code == "night") {
    each([&](int) { g.disc(b.x, b.y, b.r, 0xFFFFFF, b.see); });
    g.disc(0, 2, 58, 0xF7E3A1);
    g.disc(26, -14, 50, PICTURES[what].back);
    for (int n = 0; n < 3; n++) {
      float p = fmodf(t / 5 + n / 3.f, 1), x = 14 + 44 * p + 5 * wave(t, 3, n * .3f), y = 16 - 88 * p, s = 7 + 8 * p, see = sinf(p * 3.1416f);
      g.line(x - s, y - s, x + s, y - s, 4, 0xC9D6FF, see), g.line(x + s, y - s, x - s, y + s, 4, 0xC9D6FF, see), g.line(x - s, y + s, x + s, y + s, 4, 0xC9D6FF, see);
    }
  } else if (code == "morning") {
    float y = 6 + 4 * wave(t, 5);
    for (int n = 0; n < 12; n++) {
      float a = n * .5236f + t * .12f, r1 = 58, r2 = 74 + 6 * wave(t, 2.4f, n * .5f);
      g.line(cosf(a) * r1, y + sinf(a) * r1, cosf(a) * r2, y + sinf(a) * r2, 7, 0xFFC94D);
    }
    face(g, 0, y, 46, 0xFFD968, 0x6B4310);
    g.box(-118, 62, 130, 90, 60, 0x2F7D55), g.box(-20, 72, 138, 80, 60, 0x3C9465);
    g.box(-122, 102, 244, 60, 0, PICTURES[what].back);
  } else if (code == "thinking") {
    float y = 4 * wave(t, 4);
    for (auto &c : {Bit{-50, 4, 32, 1}, Bit{-16, -20, 42, 1}, Bit{30, -14, 37, 1}, Bit{58, 10, 27, 1}}) g.disc(c.x, c.y + y, c.r, 0xF2F6FA);
    g.box(-52, 4 + y, 112, 33, 16, 0xF2F6FA);
    g.disc(-58, 62 + 3 * wave(t, 4, .1f), 10, 0xF2F6FA), g.disc(-78, 84 + 2 * wave(t, 4, .2f), 6, 0xF2F6FA);
    g.heart(4, 2 + y, 44 * (1 + .12f * beat(t)), 0xF0476A);
  } else if (code == "laugh") {
    float y = -7 * fabsf(wave(t, .9f)), x = 2 * wave(t, .45f);
    each([&](int) { g.disc(b.x, b.y, b.r, 0x7FD0F5, b.see); });
    g.disc(x, 6 + y, 66, 0xFFD34D);
    for (int s : {-1, 1}) g.line(x + s * 40, -10 + y, x + s * 26, -22 + y, 6, 0x5A3510), g.line(x + s * 26, -22 + y, x + s * 12, -10 + y, 6, 0x5A3510);
    g.arc(x, 8 + y, 38, 38, 0, 180, 0x7A2E1D);
    g.box(x - 18, 30 + y, 36, 14, 7, 0xEE6C80);
  } else if (code == "coffee") {
    for (int n = 0; n < 3; n++)
      for (int i = 0; i < 7; i++) {
        float x = -30 + n * 24.f, a = i / 7.f, c = (i + 1) / 7.f, see = .7f * sinf((a + .07f) * 3.1416f);
        auto at = [&](float p) { return x + 7 * wave(p * 1.3f - t / 2.6f, 1, n * .3f); };
        g.line(at(a), -16 - 66 * a, at(c), -16 - 66 * c, 6, 0xE8D8C8, see);
      }
    g.arc(46, 26, 24, 9, 250, 110, 0xF4EFE8);
    g.box(-58, -8, 104, 78, 26, 0xF4EFE8), g.box(-58, -8, 104, 30, 6, 0xF4EFE8), g.box(-52, -4, 92, 12, 6, 0x6F4327);
    g.heart(-6, 36, 28 * (1 + .1f * beat(t)), 0xD9506B);
    g.box(-78, 74, 146, 10, 5, 0xD9CFC2);
  } else if (code == "well") {
    each([&](int) { g.line(b.x - b.r * .7f, b.y, b.x + b.r * .7f, b.y, 4, 0x8FE3C8, b.see), g.line(b.x, b.y - b.r * .7f, b.x, b.y + b.r * .7f, 4, 0x8FE3C8, b.see); });
    float s = 106 * (1 + .04f * wave(t, 2.6f)), up = wave(t, 2.6f);
    g.heart(0, 4, s, 0xF25C78);
    for (int e : {-1, 1}) g.arc(e * 24, -8 - up, 9, 4, 190, 350, 0x5C1428), g.disc(e * 38, 6 - up, 7, 0xF9A3B4);
    g.arc(0, 4 - up, 13, 4, 20, 160, 0x5C1428);
    g.line(14, -46 - up, 52, -22 - up, 21, 0xF3CFA0), g.line(27, -38 - up, 39, -30 - up, 17, 0xE3B57F);
    for (int e : {-1, 1}) g.disc(33 + e * 18, -34 + e * 11 - up, 2, 0xC4935C);
  } else if (code == "miss") {
    float p = fmodf(t / 5, 1);
    auto way = [](float q, float &x, float &y) { x = -70 + 140 * q, y = 18 - 92 * 4 * q * (1 - q) * .95f; };
    g.box(-122, 74, 244, 26, 13, 0x4E7F5B);
    for (int e : {-1, 1}) {
      uint32_t wall = e < 0 ? 0xF0D9B5 : 0xBFD9E8, roof = e < 0 ? 0xC4574F : 0x4F78A8;
      g.box(e * 78 - 25, 40, 50, 42, 2, wall), g.tri(e * 78 - 34, 42, e * 78 + 34, 42, e * 78, 12, roof);
      g.box(e * 78 - 17, 50, 14, 14, 2, 0xFFD968), g.box(e * 78 + 4, 54, 13, 28, 2, roof);
    }
    float x, y;
    for (int n = 1; n < 12; n++)
      if (n / 12.f < p) way(n / 12.f, x, y), g.disc(x, y, 2.5f, 0xF27A95, 1 - (p - n / 12.f));
    way(p, x, y), g.heart(x, y, 26 * std::min(1.f, 5 * std::min(p, 1 - p)) * (1 + .1f * beat(t)), 0xF0476A);
  } else if (code == "thanks") {
    float sway = 7 * wave(t, 3.6f), y = -36;
    g.line(0, 66, sway * .4f, 20, 7, 0x4FA062), g.line(sway * .4f, 20, sway, y, 7, 0x4FA062);
    g.line(4, 44, 34, 28 + sway * .4f, 13, 0x4FA062), g.line(-4, 50, -32, 36 - sway * .4f, 13, 0x4FA062);
    for (int n = 0; n < 8; n++) { float a = n * .7854f + sway * .02f; g.disc(sway + 34 * cosf(a), y + 34 * sinf(a), 17, n % 2 ? 0xF27A95 : 0xF9A3B4); }
    face(g, sway, y, 30, 0xFFD968, 0x6B4310);
    g.box(-32, 58, 64, 12, 4, 0xD98552), g.box(-26, 66, 52, 34, 7, 0xC4703F);
  } else if (code == "congrats") {
    each([&](int n) { g.box(b.x - b.r, b.y - b.r * .6f, b.r * 2, b.r * 1.2f, 1, PAPER[n % 4], b.see); });
    float turn = .12f * wave(t, 2.8f), k = 82 * (1 + .04f * wave(t, 1.4f)), y = 4;
    for (int n = 0; n < 5; n++) {      // five points, each from one side of the middle to the other
      float a = -1.5708f + turn + n * 1.2566f, w = 1.2566f, in = k * .56f;
      g.tri(k * cosf(a), y + k * sinf(a), in * cosf(a + w * .55f), y + in * sinf(a + w * .55f), in * cosf(a - w * .55f), y + in * sinf(a - w * .55f), 0xFFD34D);
    }
    g.disc(0, y, k * .54f, 0xFFD34D);
    face(g, 0, y + 2, 38, 0xFFD34D, 0x6B4310);
  } else if (code == "christmas") {
    g.box(-118, 86, 236, 16, 8, 0xF1F5F8);
    g.box(-9, 64, 18, 26, 2, 0x7A5234);
    g.tri(-58, 70, 58, 70, 0, 0, 0x2E8B57), g.tri(-47, 32, 47, 32, 0, -34, 0x35995F), g.tri(-34, -6, 34, -6, 0, -66, 0x3DA869);
    static const int8_t LIGHT[][2] = {{-36, 60}, {-10, 54}, {18, 60}, {40, 62}, {-26, 24}, {4, 18}, {28, 25}, {-14, -14}, {12, -16}, {0, -40}};
    for (int n = 0; n < 10; n++) g.disc(LIGHT[n][0], LIGHT[n][1], 4 + 1.8f * wave(t, 1.8f, n * .37f), PAPER[n % 4]);
    float k = 15 + 2 * wave(t, 1.6f);
    for (int n = 0; n < 5; n++) {
      float a = -1.5708f + n * 1.2566f, in = k * .5f;
      g.tri(k * cosf(a), -72 + k * sinf(a), in * cosf(a + .75f), -72 + in * sinf(a + .75f), in * cosf(a - .75f), -72 + in * sinf(a - .75f), 0xFFD968);
    }
    g.disc(0, -72, k * .5f, 0xFFD968);
    g.box(46, 58, 34, 30, 3, 0x8FB8FF), g.box(60, 58, 6, 30, 0, 0xFFFFFF), g.box(-82, 66, 30, 22, 3, 0xF9D65C), g.box(-70, 66, 6, 22, 0, 0xC4303F);
    each([&](int) { g.disc(b.x, b.y, b.r, 0xFFFFFF, b.see); });
  } else if (code == "birthday") {
    each([&](int n) { g.box(b.x - b.r, b.y - b.r * .6f, b.r * 2, b.r * 1.2f, 1, PAPER[n % 4], b.see); });
    for (int n = 0; n < 3; n++) {
      float x = -38 + n * 38.f, f = 1.5f * wave(t, .37f + n * .06f), h = 11 + 1.5f * wave(t, .29f, n * .4f);
      g.box(x - 5, -34, 10, 44, 3, n == 1 ? 0x6FD3C5 : 0xF9D65C);
      g.box(x - 6 + f * .5f, -38 - h, 12, h + 4, 6, 0xF7953B), g.box(x - 3 + f, -36 - h * .5f, 6, h * .5f + 1, 3, 0xFFE9A0);
    }
    g.box(-72, 6, 144, 66, 14, 0xE8829D), g.box(-72, 6, 144, 22, 11, 0xFFF4F6);
    for (int n = 0; n < 6; n++) g.box(-70 + n * 24.f, 12, 20, 22 + 8 * (n % 2), 10, 0xFFF4F6);
    g.box(-90, 72, 180, 10, 5, 0xD9CFE4);
  } else if (code == "snow") {
    g.box(-116, 82, 232, 18, 9, 0xDDE9F3);
    g.line(-30, 14, -66, -8 + 4 * wave(t, 2.5f), 5, 0x7A5234), g.line(30, 14, 66, -8 - 4 * wave(t, 2.5f), 5, 0x7A5234);
    g.disc(0, 52, 40, 0xF7FBFF), g.disc(0, 4, 29, 0xF7FBFF), g.disc(0, -36, 22, 0xF7FBFF);
    g.box(-24, -21, 48, 11, 5, 0xE0525E), g.box(8, -16, 11, 28, 5, 0xE0525E);
    g.box(-28, -58, 56, 7, 3, 0x26323E), g.box(-17, -88, 34, 32, 4, 0x26323E), g.box(-17, -65, 34, 7, 0, 0xE0525E);
    g.disc(-8, -41, 3, 0x26323E), g.disc(8, -41, 3, 0x26323E), g.tri(0, -37, 0, -30, 22, -31, 0xF7953B);
    g.disc(0, 2, 3, 0x26323E), g.disc(0, 42, 3.4f, 0x26323E), g.disc(0, 58, 3.4f, 0x26323E);
    each([&](int) { g.disc(b.x, b.y, b.r, 0xFFFFFF, b.see); });
  }
}

// The picture on the message page. Only the parts that move are drawn again, about 14 times a second, and the whole
// thing wanders a little so that nothing stays in one place for hours.
class Show {
 public:
  void begin(lv_obj_t *stage, int what) {
    what_ = what;
    start_ = lv_tick_get();
    t_ = 0;
    if (stage_ == nullptr) {
      stage_ = stage;
      lv_obj_add_event_cb(stage, [](lv_event_t *e) { ((Show *) lv_event_get_user_data(e))->draw_(lv_event_get_layer(e)); }, LV_EVENT_DRAW_MAIN, this);
      lv_timer_create([](lv_timer_t *t) { ((Show *) lv_timer_get_user_data(t))->step(); }, 70, this);
    }
    lv_obj_invalidate(stage_);
  }
  void step(uint32_t later = 0) {      // later is only for the test build: milliseconds to skip ahead
    if (what_ < 0 || lv_obj_get_screen(stage_) != lv_screen_active()) return;
    int dx = this->dx(), dy = this->dy();
    float before = t_;
    t_ = fmodf((lv_tick_get() - start_ + later) / 1000.f, 36000);
    if (dx != this->dx() || dy != this->dy()) lv_obj_invalidate(stage_);
    else mark_(before);
  }
  int dx() const { return (int) lroundf(12 * wave(t_, 97)); }
  int dy() const { return (int) lroundf(4 * wave(t_, 61)); }
  int what() const { return what_; }
  static constexpr float SCALE = .86f;

 private:
  void middle_(float &x, float &y) const {
    lv_area_t a;
    lv_obj_get_coords(stage_, &a);
    x = (a.x1 + a.x2) / 2 + dx(), y = (a.y1 + a.y2) / 2 + dy();
  }
  // Everything that moves, where it was and where it is now. One area for each: past 32, LVGL redraws the whole screen.
  void mark_(float before) const {
    float x, y;
    middle_(x, y);
    auto at = [&](float x1, float y1, float x2, float y2) {
      lv_area_t a = {(int) (x + x1 * SCALE) - 2, (int) (y + y1 * SCALE) - 2, (int) (x + x2 * SCALE) + 2, (int) (y + y2 * SCALE) + 2};
      lv_obj_invalidate_area(stage_, &a);
    };
    auto &m = PICTURES[what_].move;
    at(m[0], m[1], m[2], m[3]);
    Bit a, b;
    for (int n = 0; bit(what_, n, before, a) && bit(what_, n, t_, b); n++) {
      float r = std::max(a.r, b.r) * 1.5f;
      at(std::min(a.x, b.x) - r, std::min(a.y, b.y) - r, std::max(a.x, b.x) + r, std::max(a.y, b.y) + r);
    }
  }
  void draw_(lv_layer_t *layer) const {
    if (what_ < 0) return;
    float x, y;
    middle_(x, y);
    Brush g(layer, x, y, SCALE, PICTURES[what_].back);
    paint(g, what_, t_);
  }
  lv_obj_t *stage_{nullptr};
  int what_{-1};
  uint32_t start_{0};
  float t_{0};
};
inline Show show;

// Buttons with a small still picture and its name, nine at a time. "More" turns the page.
inline constexpr int PER_PAGE = 9;
inline lv_obj_t *choices[PICTURE_COUNT];
inline int choice_page = 0;
inline void turn_picker(int to) {
  choice_page = to * PER_PAGE < PICTURE_COUNT ? to : 0;
  for (int i = 0; i < PICTURE_COUNT; i++) lv_obj_set_hidden(choices[i], i / PER_PAGE != choice_page);
}
inline void build_picker(lv_obj_t *page, const lv_font_t *font, void (*picked)(int)) {
  static void (*then)(int);
  then = picked;
  for (int i = 0; i < PICTURE_COUNT; i++) {
    lv_obj_t *b = choices[i] = lv_button_create(page);
    int at = i % PER_PAGE;
    lv_obj_set_pos(b, 16 + at % 3 * 151, 72 + at / 3 * 80);
    lv_obj_set_size(b, 146, 74);
    lv_obj_set_style_bg_color(b, lv_color_hex(PICTURES[i].back), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(b, 14, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(0x5D7C9C), 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text_static(l, PICTURES[i].name);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, 77);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 68, 0);
    lv_obj_add_event_cb(b, [](lv_event_t *e) {
      lv_area_t a;
      lv_obj_get_coords((lv_obj_t *) lv_event_get_target(e), &a);
      int what = (int) (intptr_t) lv_event_get_user_data(e);
      Brush g(lv_event_get_layer(e), a.x1 + 37, a.y1 + 37, .31f, PICTURES[what].back);
      paint(g, what, .9f, false);
    }, LV_EVENT_DRAW_MAIN_END, (void *) (intptr_t) i);
    lv_obj_add_event_cb(b, [](lv_event_t *e) { then((int) (intptr_t) lv_event_get_user_data(e)); }, LV_EVENT_CLICKED, (void *) (intptr_t) i);
  }
  turn_picker(0);
}

}  // namespace fam
