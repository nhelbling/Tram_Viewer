#pragma once

#include <stdint.h>

constexpr const char* WIFI_SSID = "your-wifi-name";
constexpr const char* WIFI_PASSWORD = "your-wifi-password";
constexpr const char* TARGET_STATION = "your-station-id";

#define BOARD_TIMEZONE TZ_Etc_UTC
constexpr const char* BOARD_NTP_SERVER = "pool.ntp.org";

constexpr uint8_t FIRST_TRAM_LINE = 1;
constexpr const char* FIRST_TRAM_TERMINUS = "First tram terminus";
constexpr const char* FIRST_TRAM_DIRECTION_LABEL = "First direction";

constexpr uint8_t SECOND_TRAM_LINE = 2;
constexpr const char* SECOND_TRAM_TERMINUS = "Second tram terminus";
constexpr const char* SECOND_TRAM_DIRECTION_LABEL = "Second direction";

constexpr uint8_t BUS_LINE = 3;
constexpr const char* BUS_TERMINUS = "Bus terminus";
constexpr const char* BUS_DIRECTION_LABEL = "Bus direction";
