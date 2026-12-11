#pragma once

#include <stddef.h>
#include <stdint.h>
#include <time.h>

enum class Destination : uint8_t {
  FirstTramTerminus,
  SecondTramTerminus,
  BusTerminus,
};

struct Departure {
  uint8_t line;
  Destination destination;
  time_t departureTime;
  time_t scheduledTime;

  bool expired(time_t now) const {
    constexpr time_t arrivalIconSeconds = 30;
    return departureTime <= now - arrivalIconSeconds;
  }
};

struct DepartureBoard {
  static constexpr size_t capacity = 32;
  Departure departures[capacity];
  size_t count = 0;
};

bool fetchDepartures(DepartureBoard& board);
