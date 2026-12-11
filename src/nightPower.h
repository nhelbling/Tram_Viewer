#pragma once

#include <Arduino.h>

#ifndef TRAM_OVERNIGHT_SLEEP
#define TRAM_OVERNIGHT_SLEEP 0
#endif

// Allow the existing wiring to run without a switched backlight or reset jumper.
#ifndef TRAM_DEEP_SLEEP
#define TRAM_DEEP_SLEEP 0
#endif

#ifdef TRAM_BACKLIGHT_PIN
#ifndef TRAM_BACKLIGHT_BRIGHTNESS
#define TRAM_BACKLIGHT_BRIGHTNESS 192
#endif
static_assert(TRAM_BACKLIGHT_BRIGHTNESS > 0 && TRAM_BACKLIGHT_BRIGHTNESS <= 255,
              "Backlight brightness must be between 1 and 255");
#endif

inline void setBacklight(bool on) {
#ifdef TRAM_BACKLIGHT_PIN
  analogWrite(TRAM_BACKLIGHT_PIN, on ? TRAM_BACKLIGHT_BRIGHTNESS : 0);
#else
  (void)on;
#endif
}

#if TRAM_OVERNIGHT_SLEEP && TRAM_DEEP_SLEEP
// Leave the first 128 bytes of RTC user memory available to the bootloader.
constexpr uint32_t sleepRecordOffset = 32;

inline void sleepInChunks(uint32_t seconds) {
  const uint32_t safeLimit = ESP.deepSleepMax() / 2000000ULL;  // Half the RTC limit.
  const uint32_t chunk = std::min(seconds, safeLimit);
  if (!chunk) {
    return;
  }
  const uint32_t remaining = seconds - chunk;
  uint32_t record[] = {remaining, ~remaining};
  if (ESP.rtcUserMemoryWrite(sleepRecordOffset, record, sizeof(record))) {
    ESP.deepSleep(static_cast<uint64_t>(chunk) * 1000000ULL);
  }
}

inline void resumeNightSleep() {
  uint32_t record[2];
  if (ESP.getResetInfoPtr()->reason == REASON_DEEP_SLEEP_AWAKE &&
      ESP.rtcUserMemoryRead(sleepRecordOffset, record, sizeof(record)) &&
      record[0] == ~record[1] && record[0] <= 8 * 3600) {
    sleepInChunks(record[0]);
  }
}
#endif
