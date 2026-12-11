#include <Arduino.h>
#include <Adafruit_ILI9341.h>
#include <ESP8266WiFi.h>
#include <TZ.h>

#include "credentials.h"
#include "fetchDepartures.h"
#include "network_client.h"
#include "nightPower.h"

namespace {
constexpr uint32_t refreshIntervalMs = 15000;
constexpr time_t earliestValidTime = 1577836800;  // 2020-01-01 UTC
constexpr uint8_t visibleRows = 5;
constexpr bool overnightSleepEnabled = TRAM_OVERNIGHT_SLEEP;
constexpr int closingMinute = 30;  // 00:30 local time
constexpr int openingMinute = 5 * 60 + 30;
constexpr int directionColumnX = 48;

constexpr uint8_t displayResetPin = D4;  // GPIO4 (also marked D14 / SDA on D1 R1).
Adafruit_ILI9341 tft(D8, D3, displayResetPin);
DepartureBoard board;
bool displayOn = false;
bool nightMode = false;
bool hasFetched = false;
bool lastFetchOk = false;
uint32_t lastFetch = 0;

void drawClock(time_t now, const struct tm& localTime) {
  static time_t displayedMinute = -1;
  const time_t minute = now / 60;
  if (minute == displayedMinute) {
    return;
  }

  char clockText[6];
  strftime(clockText, sizeof(clockText), "%H:%M", &localTime);
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE, ILI9341_BLACK);
  tft.setCursor(252, 12);
  tft.print(clockText);
  displayedMinute = minute;
}

void drawArrivalIcon(int x, int y, bool isBus) {
  if (isBus) {
    // Side view: three windows and two wheels.
    tft.fillRoundRect(x, y + 4, 22, 11, 2, ILI9341_WHITE);
    for (int i = 0; i < 3; ++i) {
      tft.fillRect(x + 2 + i * 6, y + 6, 5, 4, ILI9341_BLACK);
    }
    tft.fillCircle(x + 5, y + 15, 2, ILI9341_WHITE);
    tft.fillCircle(x + 17, y + 15, 2, ILI9341_WHITE);
  } else {
    // Front view: roof pickup, windscreen and rails.
    tft.drawLine(x + 9, y + 4, x + 14, y, ILI9341_WHITE);
    tft.drawFastHLine(x + 10, y, 8, ILI9341_WHITE);
    tft.fillRoundRect(x + 3, y + 4, 16, 12, 3, ILI9341_WHITE);
    tft.fillRect(x + 6, y + 6, 10, 5, ILI9341_BLACK);
    tft.drawLine(x + 7, y + 16, x + 4, y + 19, ILI9341_WHITE);
    tft.drawLine(x + 15, y + 16, x + 18, y + 19, ILI9341_WHITE);
  }
}

void drawDepartureRow(uint8_t row, const Departure* departure, time_t now) {
  struct DisplayedRow {
    uint8_t line;
    long minutes;
  };
  static DisplayedRow displayed[visibleRows] = {};

  const DisplayedRow next = departure
      ? DisplayedRow{departure->line,
                     static_cast<long>((departure->departureTime - now + 59) / 60)}
      : DisplayedRow{};
  const DisplayedRow& previous = displayed[row];
  if (next.line == previous.line && next.minutes == previous.minutes) {
    return;
  }
  displayed[row] = next;

  constexpr int rowHeight = 30;
  const int top = 69 + row * rowHeight;
  tft.fillRect(0, top, tft.width(), rowHeight, ILI9341_BLACK);
  if (!departure) {
    return;
  }

  const int y = top + 7;
  tft.setTextSize(2);
  tft.setCursor(8, y);
  uint16_t lineColor = ILI9341_YELLOW;
  if (next.line == BUS_LINE) {
    lineColor = tft.color565(72, 220, 90);
  } else if (next.line == SECOND_TRAM_LINE) {
    lineColor = tft.color565(188, 134, 80);
  }
  tft.setTextColor(lineColor);
  tft.print(next.line);

  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(directionColumnX, y);
  switch (next.line) {
    case BUS_LINE:
      tft.print(BUS_DIRECTION_LABEL);
      break;
    case FIRST_TRAM_LINE:
      tft.print(FIRST_TRAM_DIRECTION_LABEL);
      break;
    case SECOND_TRAM_LINE:
      tft.print(SECOND_TRAM_DIRECTION_LABEL);
      break;
  }

  if (next.minutes == 0) {
    drawArrivalIcon(290, top + 5, next.line == BUS_LINE);
    return;
  }

  char minutesText[12];
  snprintf(minutesText, sizeof(minutesText), "%ld", next.minutes);
  const int textSize = strlen(minutesText) <= 3 ? 2 : 1;
  tft.setTextSize(textSize);
  tft.setCursor(312 - strlen(minutesText) * 6 * textSize, y + (textSize == 1 ? 4 : 0));
  tft.print(minutesText);
}

void drawBoard(time_t now) {
  size_t index = 0;
  while (index < board.count && board.departures[index].expired(now)) {
    ++index;
  }
  const bool hasUpcomingDepartures = index < board.count;
  for (uint8_t row = 0; row < visibleRows; ++row, ++index) {
    drawDepartureRow(row, index < board.count ? &board.departures[index] : nullptr, now);
  }

  const char* status = "";
  if (WiFi.status() != WL_CONNECTED) {
    status = "Warte auf WLAN";
  } else if (!hasFetched) {
    status = "Abfahrten werden geladen";
  } else if (!lastFetchOk) {
    status = hasUpcomingDepartures ? "Daten nicht aktuell" : "Keine Datenverbindung";
  } else if (!hasUpcomingDepartures) {
    status = "Keine passenden Abfahrten";
  }

  static const char* displayedStatus = nullptr;
  if (!displayedStatus || strcmp(status, displayedStatus) != 0) {
    tft.fillRect(0, 222, tft.width(), 18, ILI9341_BLACK);
    tft.setTextSize(1);
    tft.setTextColor(ILI9341_WHITE);
    tft.setCursor(8, 228);
    tft.print(status);
    displayedStatus = status;
  }
}
}  // namespace

void setup() {
  setBacklight(false);
#if TRAM_OVERNIGHT_SLEEP && TRAM_DEEP_SLEEP
  resumeNightSleep();
#endif
  Serial.begin(115200);
  tft.begin();
  tft.sendCommand(ILI9341_DISPOFF);
  tft.setRotation(1);
  tft.setTextWrap(false);
  tft.cp437(true);
  tft.fillScreen(ILI9341_BLACK);

  tft.setTextSize(2);
  tft.setTextColor(ILI9341_YELLOW);
  tft.setCursor(8, 12);
  tft.print("ABFAHRTEN");
  tft.drawFastHLine(8, 40, 304, ILI9341_WHITE);
  tft.setTextSize(1);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(8, 56);
  tft.print("LINIE");
  tft.setCursor(directionColumnX, 56);
  tft.print("RICHTUNG");
  tft.setCursor(294, 56);
  tft.print("MIN");

  setup_Wifi();
  configTime(BOARD_TIMEZONE, BOARD_NTP_SERVER, "pool.ntp.org");
}

void loop() {
  const time_t now = time(nullptr);
  struct tm localTime;
  if (now < earliestValidTime || !localtime_r(&now, &localTime)) {
    delay(100);
    return;
  }

  const int minuteOfDay = localTime.tm_hour * 60 + localTime.tm_min;
  if (overnightSleepEnabled && minuteOfDay >= closingMinute && minuteOfDay < openingMinute) {
    if (!nightMode) {
      setBacklight(false);
      tft.sendCommand(ILI9341_DISPOFF);
      tft.sendCommand(ILI9341_SLPIN);
      WiFi.forceSleepBegin();
      nightMode = true;
      displayOn = false;
      board.count = 0;
      hasFetched = false;
    }
    // mktime accounts for the shortened/lengthened night at the DST change.
    struct tm opening = localTime;
    opening.tm_hour = openingMinute / 60;
    opening.tm_min = openingMinute % 60;
    opening.tm_sec = 0;
    opening.tm_isdst = -1;
    const time_t remaining = mktime(&opening) - now;
    if (remaining > 0) {
#if TRAM_OVERNIGHT_SLEEP && TRAM_DEEP_SLEEP
      // Re-sync near opening; the RTC sleep timer can drift across a long night.
      if (remaining > 180) {
        sleepInChunks(remaining - 120);
      }
#endif
      delay(std::min<time_t>(remaining, 60) * 1000UL);
    } else {
      delay(1000);
    }
    return;
  }

  if (nightMode) {
    WiFi.forceSleepWake();
    setup_Wifi();
    tft.sendCommand(ILI9341_SLPOUT);
    delay(120);
    nightMode = false;
  }
  drawClock(now, localTime);
  drawBoard(now);
  if (!displayOn) {
    tft.sendCommand(ILI9341_DISPON);
    setBacklight(true);
    displayOn = true;
  }

  if (WiFi.status() == WL_CONNECTED &&
      (!hasFetched || millis() - lastFetch >= refreshIntervalMs)) {
    lastFetch = millis();
    lastFetchOk = fetchDepartures(board);
    hasFetched = true;
  }

  delay(100);
}
