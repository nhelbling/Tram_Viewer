#include "departureBoard.h"
#include "credentials.h"

#include <stdio.h>
#include <string.h>

namespace {
bool isLeapYear(int year) {
  return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

constexpr int leapYearsThrough(int year) {
  return year / 4 - year / 100 + year / 400;
}

time_t parsePrognosis(const char* date) {
  if (!date) {
    return 0;
  }

  int year, month, day, hour, minute, second;
  int offsetStart = 0;
  if (sscanf(date, "%4d-%2d-%2dT%2d:%2d:%2d%n",
             &year, &month, &day, &hour, &minute, &second, &offsetStart) != 6 ||
      offsetStart != 19 || year < 1970 || month < 1 || month > 12 ||
      hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
    return 0;
  }

  const int daysBeforeMonth[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};
  const int daysInMonth = daysBeforeMonth[month] - daysBeforeMonth[month - 1] +
                          (month == 2 && isLeapYear(year));
  if (day < 1 || day > daysInMonth) {
    return 0;
  }

  const char* offset = date + offsetStart;
  int offsetSeconds = 0;
  if (strcmp(offset, "Z") != 0) {
    const size_t length = strlen(offset);
    if ((offset[0] != '+' && offset[0] != '-') ||
        (length != 5 && (length != 6 || offset[3] != ':'))) {
      return 0;
    }

    const char* offsetMinutesText = offset + length - 2;
    if (strspn(offset + 1, "0123456789") != (length == 5 ? 4 : 2) ||
        strspn(offsetMinutesText, "0123456789") != 2) {
      return 0;
    }

    const int offsetHours = (offset[1] - '0') * 10 + (offset[2] - '0');
    const int offsetMinutes = (offsetMinutesText[0] - '0') * 10 + (offsetMinutesText[1] - '0');
    if (offsetHours > 23 || offsetMinutes > 59) {
      return 0;
    }
    offsetSeconds = (offsetHours * 60 + offsetMinutes) * 60;
    if (offset[0] == '-') {
      offsetSeconds = -offsetSeconds;
    }
  }

  // Convert the explicitly offset timestamp without consulting the display's timezone.
  const int leapDays = leapYearsThrough(year - 1) - leapYearsThrough(1969);
  const int days = (year - 1970) * 365 + leapDays + daysBeforeMonth[month - 1] +
                   (month > 2 && isLeapYear(year)) + day - 1;
  return static_cast<time_t>(static_cast<int64_t>(days) * 86400 +
                             hour * 3600 + minute * 60 + second - offsetSeconds);
}
void insertByDepartureTime(DepartureBoard& board, const Departure& departure) {
  size_t position = board.count;
  while (position > 0 && board.departures[position - 1].departureTime > departure.departureTime) {
    --position;
  }
  if (position == DepartureBoard::capacity) {
    return;
  }
  if (board.count < DepartureBoard::capacity) {
    ++board.count;
  }
  for (size_t i = board.count - 1; i > position; --i) {
    board.departures[i] = board.departures[i - 1];
  }
  board.departures[position] = departure;
}
}  // namespace

void updateDepartureBoard(JsonArrayConst stationboard, time_t now, DepartureBoard& board) {
  constexpr int busCategory = 6;
  constexpr int tramCategory = 9;

  // The feed can drop a vehicle as soon as it is due. Retain it for its icon window.
  size_t retained = 0;
  for (size_t i = 0; i < board.count; ++i) {
    const Departure& old = board.departures[i];
    if (old.departureTime <= now && !old.expired(now)) {
      board.departures[retained++] = old;
    }
  }
  board.count = retained;
  DepartureBoard updated{};
  for (JsonObjectConst item : stationboard) {
    const uint8_t number = item["number"].as<uint8_t>();
    const char* destination = item["to"] | "";
    const int category = item["categoryCode"] | -1;

    Departure departure;
    departure.line = number;
    if (category == busCategory && number == BUS_LINE &&
        strcmp(destination, BUS_TERMINUS) == 0) {
      departure.destination = Destination::BusTerminus;
    } else if (category == tramCategory &&
               (number == FIRST_TRAM_LINE || number == SECOND_TRAM_LINE)) {
      if (strcmp(destination, FIRST_TRAM_TERMINUS) == 0) {
        departure.destination = Destination::FirstTramTerminus;
      } else if (strcmp(destination, SECOND_TRAM_TERMINUS) == 0) {
        departure.destination = Destination::SecondTramTerminus;
      } else {
        continue;
      }
    } else {
      continue;
    }

    const JsonObjectConst stop = item["stop"];
    departure.scheduledTime = stop["departureTimestamp"] | static_cast<time_t>(0);
    departure.departureTime = parsePrognosis(stop["prognosis"]["departure"]);
    if (!departure.departureTime) {
      departure.departureTime = departure.scheduledTime;
    }
    if (!departure.departureTime) {
      continue;
    }

    // A new prediction for the same scheduled service supersedes the retained one.
    for (size_t i = 0; i < board.count; ++i) {
      const Departure& old = board.departures[i];
      if (old.line == departure.line && old.destination == departure.destination &&
          old.scheduledTime == departure.scheduledTime &&
          (old.scheduledTime || old.departureTime == departure.departureTime)) {
        board.departures[i] = board.departures[--board.count];
        break;
      }
    }
    if (!departure.expired(now)) {
      insertByDepartureTime(updated, departure);
    }
  }
  for (size_t i = 0; i < board.count; ++i) {
    insertByDepartureTime(updated, board.departures[i]);
  }
  board = updated;
}
