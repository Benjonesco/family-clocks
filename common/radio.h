// Internet radio: one task fetches the station's stream, decodes it and keeps some seconds of sound ready in the
// chip's extra memory. The speaker's task only ever takes what is there, so a station that hangs can't hold up an alarm.
#pragma once
#include <algorithm>
#include <atomic>
#include <cstring>
#include <string>
#include "backdrop.h"
#include "esp_aac_dec.h"
#include "esp_audio_simple_dec.h"
#include "esp_audio_simple_dec_default.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_mp3_dec.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/stream_buffer.h"
#include "freertos/task.h"

namespace fam {

class RadioPlayer {
 public:
  enum State { OFF, CONNECTING, PLAYING, FAILED };

  void start(const std::string &url) {      // main loop only, as is stop()
    if (sound_ == nullptr) {
      sound_ = xStreamBufferCreateWithCaps(READY_BYTES, 1, MALLOC_CAP_SPIRAM);
      if (sound_ == nullptr) { state_ = FAILED; return; }
    }
    url_ = url;
    state_ = CONNECTING;
    filling_ = true;
    want_ = true;
    if (task_) return;            // the last one is still on its way out: it carries on instead
    task_ = true;
    if (xTaskCreatePinnedToCoreWithCaps([](void *me) { ((RadioPlayer *) me)->run_(); }, "radio", 12288, this, 2, nullptr, 0, MALLOC_CAP_SPIRAM) != pdPASS) {
      task_ = false; want_ = false; state_ = FAILED;
    }
  }
  void stop() { want_ = false; state_ = OFF; }
  State state() const { return state_; }
  int seconds_ready() const { return sound_ == nullptr ? 0 : xStreamBufferBytesAvailable(sound_) / (OUT_RATE * 2); }
  uint32_t breaks() const { return breaks_; }

  // For the speaker's task. Never waits. After running dry it collects a few seconds before it goes on.
  int read(int16_t *out, int n) {
    if (sound_ == nullptr || !want_) return 0;
    size_t have = xStreamBufferBytesAvailable(sound_);
    if (filling_) {
      if (have < START_BYTES) return 0;
      filling_ = false;
      state_ = PLAYING;
    }
    if (have < (size_t) n * 2) { filling_ = true; breaks_++; if (want_) state_ = CONNECTING; return 0; }
    return xStreamBufferReceive(sound_, out, n * 2, 0) / 2;
  }

 protected:
  static constexpr const char *TAG = "radio";
  static constexpr size_t READY_BYTES = OUT_RATE * 2 * 10, START_BYTES = OUT_RATE * 2 * 3;
  static constexpr int64_t GIVE_UP_US = 180 * 1000000LL;
  static constexpr int READ = 2048;

  void run_() {
    static bool known = false;
    if (!known) { known = true; esp_aac_dec_register(); esp_mp3_dec_register(); esp_audio_simple_dec_register_default(); }
    for (;;) {
      xStreamBufferReset(sound_);
      heard_at_ = esp_timer_get_time();
      for (int wait = 1; want_;) {
        bool any = listen_();
        if (!want_) break;
        if (any) wait = 1;
        if (esp_timer_get_time() - heard_at_ > GIVE_UP_US) { state_ = FAILED; want_ = false; break; }
        ESP_LOGW(TAG, "Lost the station, trying again in %d s", wait);
        for (int i = 0; i < wait * 10 && want_; i++) vTaskDelay(pdMS_TO_TICKS(100));
        wait = std::min(wait * 2, 20);
      }
      task_ = false;
      if (!want_ || task_.exchange(true)) break;          // else: asked for again while it was stopping
    }
    vTaskDeleteWithCaps(nullptr);
  }

  // One connection, from hello to the end. True if any sound came of it.
  bool listen_() {
    bool any = false;
    esp_http_client_config_t cfg = {};
    std::string url = url_;
    cfg.url = url.c_str();
    cfg.timeout_ms = 8000;
    cfg.buffer_size = 2048;
    cfg.buffer_size_tx = 1024;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    auto *web = esp_http_client_init(&cfg);
    if (web == nullptr) return false;
    esp_audio_simple_dec_handle_t dec = nullptr;
    uint8_t *in = (uint8_t *) heap_caps_malloc(READ, MALLOC_CAP_SPIRAM);
    size_t room = 8192;
    uint8_t *pcm = (uint8_t *) heap_caps_malloc(room, MALLOC_CAP_SPIRAM);
    int status = 0;
    for (int hop = 0; hop < 5; hop++) {
      if (esp_http_client_open(web, 0) != ESP_OK) break;
      esp_http_client_fetch_headers(web);
      status = esp_http_client_get_status_code(web);
      if (status < 300 || status >= 400) break;
      if (esp_http_client_set_redirection(web) != ESP_OK) break;
      esp_http_client_close(web);
    }
    if (status == 200 && in != nullptr && pcm != nullptr) {
      bool mp3 = url.find(".mp3") != std::string::npos;
      esp_aac_dec_cfg_t aac = {};
      aac.aac_plus_enable = true;
      esp_audio_simple_dec_cfg_t how = {};
      how.dec_type = mp3 ? ESP_AUDIO_SIMPLE_DEC_TYPE_MP3 : ESP_AUDIO_SIMPLE_DEC_TYPE_AAC;
      if (!mp3) { how.dec_cfg = &aac; how.cfg_size = sizeof aac; }
      if (esp_audio_simple_dec_open(&how, &dec) != ESP_AUDIO_ERR_OK) dec = nullptr;
      int bad = 0;
      while (want_ && dec != nullptr && bad < 50) {
        int got = esp_http_client_read(web, (char *) in, READ);
        if (got <= 0) break;                            // ended, or silent for 8 seconds
        esp_audio_simple_dec_raw_t raw = {};
        raw.buffer = in; raw.len = got;
        while (want_ && raw.len > 0) {
          esp_audio_simple_dec_out_t frame = {};
          frame.buffer = pcm; frame.len = room;
          auto err = esp_audio_simple_dec_process(dec, &raw, &frame);
          if (err == ESP_AUDIO_ERR_BUFF_NOT_ENOUGH && frame.needed_size > room && frame.needed_size < 65536) {
            free(pcm);
            room = frame.needed_size;
            pcm = (uint8_t *) heap_caps_malloc(room, MALLOC_CAP_SPIRAM);
            if (pcm == nullptr) { bad = 99; break; }
            continue;
          }
          if (err != ESP_AUDIO_ERR_OK) { bad++; break; }     // a damaged piece: go on with the next
          if (frame.decoded_size > 0) {
            esp_audio_simple_dec_info_t info = {};
            esp_audio_simple_dec_get_info(dec, &info);
            if (info.sample_rate < 8000 || info.channel < 1 || info.channel > 2 || info.bits_per_sample != 16) { bad = 99; break; }
            if (!any) ESP_LOGI(TAG, "Playing: %u Hz, %u channels", (unsigned) info.sample_rate, (unsigned) info.channel);
            any = true;
            bad = 0;
            heard_at_ = esp_timer_get_time();
            keep_((const int16_t *) pcm, frame.decoded_size / 2 / info.channel, info.sample_rate, info.channel);
          }
          if (raw.consumed == 0 && frame.decoded_size == 0) break;
          raw.buffer += raw.consumed;
          raw.len -= raw.consumed;
          raw.consumed = 0;
        }
      }
    } else ESP_LOGW(TAG, "The station answered %d", status);
    if (dec != nullptr) esp_audio_simple_dec_close(dec);
    free(in);
    free(pcm);
    esp_http_client_close(web);
    esp_http_client_cleanup(web);
    return any;
  }

  void keep_(const int16_t *in, int frames, int rate, int channels) {
    static int16_t part[256];
    int n = 0;
    auto send = [&]() {
      for (size_t done = 0; done < (size_t) n * 2 && want_;)       // full: wait for the speaker to use some
        done += xStreamBufferSend(sound_, (uint8_t *) part + done, n * 2 - done, pdMS_TO_TICKS(100));
      n = 0;
    };
    rate_.start(rate, channels);
    rate_.run(in, frames, [&](int16_t s) { part[n++] = s; if (n == 256) send(); });
    if (n > 0) send();
  }

  StreamBufferHandle_t sound_{nullptr};
  Resampler rate_;
  std::string url_;
  std::atomic<bool> want_{false}, task_{false}, filling_{true};
  std::atomic<State> state_{OFF};
  std::atomic<uint32_t> breaks_{0};
  int64_t heard_at_{0};
};
inline RadioPlayer radio;

}  // namespace fam
