#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <ctype.h>
#include <string.h>

#include "credentials.h"
#include "departureBoard.h"

namespace {
String stationQuery(const char* station) {
  if (station[strspn(station, "0123456789")] == '\0') {
    return String("id=") + station;
  }

  const char hex[] = "0123456789ABCDEF";
  String query = "station=";
  for (const unsigned char* byte = reinterpret_cast<const unsigned char*>(station); *byte; ++byte) {
    if (isalnum(*byte) && *byte < 128) {
      query += static_cast<char>(*byte);
    } else {
      query += '%';
      query += hex[*byte >> 4];
      query += hex[*byte & 15];
    }
  }
  return query;
}
}  // namespace

bool fetchDepartures(DepartureBoard& board) {
  static const String url = String("http://transport.opendata.ch/v1/stationboard?") +
                            stationQuery(TARGET_STATION) +
                            "&transportations%5B%5D=tram&transportations%5B%5D=bus&limit=40"
                            "&fields%5B%5D=stationboard/number"
                            "&fields%5B%5D=stationboard/categoryCode"
                            "&fields%5B%5D=stationboard/to"
                            "&fields%5B%5D=stationboard/stop/departureTimestamp"
                            "&fields%5B%5D=stationboard/stop/prognosis/departure";

  WiFiClient client;
  HTTPClient http;
  http.useHTTP10();  // getStream() needs an unchunked response body.
  http.setTimeout(4000);
  if (!http.begin(client, url)) {
    Serial.println("Stationsabfrage konnte nicht gestartet werden.");
    return false;
  }

  const int status = http.GET();
  if (status != HTTP_CODE_OK) {
    Serial.printf("Fehler beim Laden der Abfahrten: HTTP %d\n", status);
    http.end();
    return false;
  }

  JsonDocument doc;
  const DeserializationError error = deserializeJson(doc, http.getStream());
  http.end();
  if (error) {
    Serial.printf("Fehler beim Lesen der Abfahrten: %s\n", error.c_str());
    return false;
  }

  const JsonArrayConst departures = doc["stationboard"].as<JsonArrayConst>();
  if (departures.isNull()) {
    Serial.println("Stationsabfrage enthielt keine Abfahrtsliste.");
    return false;
  }
  updateDepartureBoard(departures, time(nullptr), board);
  return true;
}
