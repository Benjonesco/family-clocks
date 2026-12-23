# Family clocks

Software for our family's nightstand clocks: time, alarm, weather, barometer, notes to each other and the lake house page. It runs on Freenove's 4.0" ESP32-S3 touch board (FNK0104S) and is built with [ESPHome](https://esphome.io) 2026.12.

- `william.yaml` and `mom-and-dad.yaml` are the two clocks. Everything they share is in `common/`.
- `sim.yaml` runs the screens on a PC. `tests/` holds the checks.
- `make_manifest.py` writes the small file each clock reads to find a new version.

No passwords, towns or server addresses belong in this repository. Those are typed in on the clock and stay in its memory through every update.

## Messages

A message can carry a picture: `"show": "heart"` (or hug, night, morning, thinking, laugh, coffee, birthday, snow, well, miss, thanks, congrats, christmas) next to its `text`. The pictures are drawn by `common/show.h` and stay up until cleared. A clock that doesn't know a picture shows the text.

## Alarms

Two alarms, each with its own time, days and on/off; the wake-up sound is shared. `common/alarms.h` decides when to ring. If one starts while the other rings, they share one ring and Stop or Snooze answers both. If one starts while the other is snoozed, Stop ends only the one ringing and the snoozed one still comes back; Snooze gives nine quiet minutes, then both.

The row of buttons under the clock hides after 15 seconds without a touch, and the chevron brings it back.

## Planning a visit

`common/calendar.h` draws the month and keeps the arrival and leaving day. Up to 180 days ahead and 21 nights, a little less than the lake house accepts.

## Sleep sounds and radio

`common/backdrop.h` makes the sleep sounds as they play. `common/radio.h` plays an internet station; its name and address are in `common/people.yaml`. The clock contacts that station's server only while the radio plays or is about to wake someone. The decoder is Espressif's `esp_audio_codec`, licensed for use on Espressif chips.

If the clock wakes someone with a sound or the radio, the chosen alarm tone takes over after a few seconds of silence, or after five minutes without an answer.

## Room sensor

Optional: an SHT40, SHT41 or SHT45 on the board's I2C socket (3.3V, GND, IO15 to SCL, IO16 to SDA). The clock finds it by itself and shows the room's temperature and humidity; without one nothing changes. Settings, Screen has a correction for warmth from the clock itself. Don't use an AHT20: it has the same address as the touchscreen.

## Weather town

US towns and ZIP codes are in the clock itself (`common/places.h`, written by `make_places.py`), so finding one needs no outside service. Anything else is looked up with Open-Meteo. Town names come from the `zipcodes` package (MIT), positions from [GeoNames](https://www.geonames.org) (CC BY 4.0).

## Updates

`mom-and-dad-test.yaml` builds a trial version that follows its own update file, so the real clock never gets it.


Each clock reads `updates/<clock>.manifest.json` on the main branch every five minutes, and when someone taps Settings, Updates, Check now. If the version there differs from its own, it installs the program next to it. So a push to `updates/` reaches the clocks: test it on the spare board first.

```
esphome compile william.yaml
python make_manifest.py william .esphome/build/clock-william/build/firmware.ota.bin 1.0.10 updates/
```

The font is Outfit, under the SIL Open Font License (`common/fonts/OFL.txt`).
