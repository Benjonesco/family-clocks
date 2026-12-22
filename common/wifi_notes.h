// What the radio reports, in a line for the Updates page: a clock can't be plugged into a PC at someone's house.
#pragma once
#include <cstdio>
#include <string>
#include "esp_event.h"
#include "esp_wifi.h"

namespace fam {

struct WifiNotes {
  int searches{0}, heard{0}, scan_error{0}, refused{0}, reason{0}, start_error{0};
  void listen() {
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, [](void *me, esp_event_base_t, int32_t id, void *data) {
      auto *n = (WifiNotes *) me;
      if (id == WIFI_EVENT_SCAN_DONE) {
        auto *d = (wifi_event_sta_scan_done_t *) data;
        n->searches++; n->heard = d->number; n->scan_error = d->status;
      } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
        n->refused++; n->reason = ((wifi_event_sta_disconnected_t *) data)->reason;
      }
    }, this);
  }
  std::string line(bool off, bool online, const std::string &name) {
    if (off) return "Wi-Fi is off";
    char b[96];
    wifi_mode_t mode = WIFI_MODE_NULL;
    esp_err_t err = esp_wifi_get_mode(&mode);
    if (err != ESP_OK) snprintf(b, sizeof b, "Wi-Fi didn't start, error %x", (unsigned) err);
    else if (online) {
      wifi_ap_record_t ap{};
      int bars = esp_wifi_sta_get_ap_info(&ap) == ESP_OK ? ap.rssi : 0;
      snprintf(b, sizeof b, "On %.24s, signal %d", name.c_str(), bars);
    } else snprintf(b, sizeof b, "No Wi-Fi: found %d in %d tries, %d refused, code %d/%d", heard, searches, refused, reason, scan_error);
    return b;
  }
};
inline WifiNotes wifi_notes;

}  // namespace fam
