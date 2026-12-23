// The room's temperature and humidity, from an optional SHT40 (or SHT41, SHT45) on the I2C socket. It can be plugged in
// later or stop answering: the clock shows a reading only while there is a recent one. No ESPHome types in here, so it
// can be tested on a PC (tests/test_room.cpp); board.yaml does the talking.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace fam {

class Room {
 public:
  static constexpr uint8_t MEASURE = 0xFD;
  static constexpr uint32_t KEEP = 90000;      // how long a reading stays good, in milliseconds

  // The three addresses these sensors are sold with. Stays on the one that answers.
  uint8_t address() const { return 0x44 + this->which_; }
  void missed() {
    if (++this->misses_ >= 3) { this->misses_ = 0; this->which_ = (this->which_ + 1) % 3; }
  }

  // Six bytes: temperature, its checksum, humidity, its checksum. False if they arrived damaged or make no sense.
  bool take(const uint8_t *in, uint32_t now) {
    if (sum(in) != in[2] || sum(in + 3) != in[5]) { this->missed(); return false; }
    float c = -45 + 175 * ((in[0] << 8) | in[1]) / 65535.0f, rh = -6 + 125 * ((in[3] << 8) | in[4]) / 65535.0f;
    if (c < -30 || c > 70) { this->missed(); return false; }
    rh = std::fmin(100.0f, std::fmax(0.0f, rh));
    bool fresh = this->ok(now);
    this->misses_ = 0;
    this->c_ = fresh ? this->c_ + (c - this->c_) * 0.25f : c;      // smoothed over about a minute
    this->rh_ = fresh ? this->rh_ + (rh - this->rh_) * 0.25f : rh;
    this->at_ = now;
    this->got_ = true;
    return true;
  }
  bool ok(uint32_t now) const { return this->got_ && now - this->at_ < KEEP; }

  // Whole numbers to show. `adjust` in degrees F makes up for warmth from the clock itself; the humidity follows, because
  // the same air at another temperature has another relative humidity.
  int degrees(int adjust) { return settle(this->shown_f_, this->c_ * 1.8f + 32) + adjust; }
  int humidity(int adjust) {
    float c = this->c_ + adjust / 1.8f;
    return settle(this->shown_h_, std::fmin(100.0f, this->rh_ * steam(this->c_) / steam(c)));
  }

  static uint8_t sum(const uint8_t *in) {
    uint8_t s = 0xFF;
    for (int i = 0; i < 2; i++) {
      s ^= in[i];
      for (int b = 0; b < 8; b++) s = s & 0x80 ? (s << 1) ^ 0x31 : s << 1;
    }
    return s;
  }

 private:
  static float steam(float c) { return expf(17.62f * c / (243.12f + c)); }
  // Changes only once it is clearly past the halfway point, so the display doesn't flip back and forth.
  static int settle(int &shown, float value) {
    if (std::fabs(value - shown) > 0.7f) shown = (int) lroundf(value);
    return shown;
  }
  float c_{0}, rh_{0};
  uint32_t at_{0};
  int misses_{0}, which_{0}, shown_f_{-999}, shown_h_{-999};
  bool got_{false};
};
inline Room room;

}  // namespace fam
