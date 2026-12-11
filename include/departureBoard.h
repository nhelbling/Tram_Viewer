#pragma once

#include <ArduinoJson.h>
#include "fetchDepartures.h"

void updateDepartureBoard(JsonArrayConst stationboard, time_t now, DepartureBoard& board);
