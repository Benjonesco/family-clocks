// Remembers what the clock was doing, in the small memory that survives a restart, so the next start can say why.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_system.h"

namespace fam {

struct BlackBox { uint32_t magic, seconds, page, sound, online, spare, least, block; };
inline RTC_NOINIT_ATTR BlackBox black_box;

inline void box_note(uint32_t seconds, uint32_t page, bool sound, bool online) {
  const uint32_t inside = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
  black_box = {0xC10CB0B5, seconds, page, sound, online, (uint32_t) heap_caps_get_free_size(inside),
               (uint32_t) heap_caps_get_minimum_free_size(inside), (uint32_t) heap_caps_get_largest_free_block(inside)};
}

// Empty for an ordinary start: plugged in, updated, or restarted on purpose.
inline std::string box_read() {
  const char *why = nullptr;
  switch (esp_reset_reason()) {
    case ESP_RST_BROWNOUT: why = "power dipped"; break;
    case ESP_RST_PANIC: why = "program crashed"; break;
    case ESP_RST_TASK_WDT: case ESP_RST_INT_WDT: case ESP_RST_WDT: why = "program got stuck"; break;
    default: break;
  }
  bool known = black_box.magic == 0xC10CB0B5;
  black_box.magic = 0;
  if (why == nullptr) return "";
  char b[120];
  if (!known) snprintf(b, sizeof b, "%s, before it had fully started", why);
  else snprintf(b, sizeof b, "%s after %us. Page %u%s%s, memory %uK, low %uK, block %uK", why, (unsigned) black_box.seconds,
                (unsigned) black_box.page, black_box.sound ? ", sound" : "", black_box.online ? ", Wi-Fi" : "",
                (unsigned) black_box.spare / 1024, (unsigned) black_box.least / 1024, (unsigned) black_box.block / 1024);
  return b;
}

}  // namespace fam
