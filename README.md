# Tram_Viewer
Arduino Project which shows the live schedule for a tram station in Switzerland.

## Version History

### Current Version 1.0
- Display outputs the the departure time of the trams/buses on the selected lines (and the wished direction
- When the departure time becomes 0, either a tram symbol or a bus symbol will be displayed for 30sec to visualise that the departure is imminent.
- The schedule is updated every 15sec to be able to react to changes in the timetables like delays or cancellations.
- The API has a precision of minutes.

### Next Version 1.1
- Add a sleeping mode to save power during the night which is partially implemented but does not work at the moment.
See below for further details

### Future Version Ideas
Add weather forecast to see the following information:
- Whats the weather now
- Is it going to rain today
- Temperature Range
- UV Index

## Make it Work

Copy `include/credentials.example.h` to `include/credentials.h` and edit the
Wi-Fi credentials, station, routes, display labels, and time zone there. Use the
API's exact names for the termini and plain ASCII or CP437 for display labels.
The local header and PlatformIO build output are ignored by Git; compiled
firmware contains the local settings, so build with placeholders for public releases.

## Power and wiring (Wemos D1 R1)

The ESP8266 uses Wi-Fi modem sleep between requests. The overnight sleep window
is disabled by default, so the display and departure updates run around the clock.
Set `TRAM_OVERNIGHT_SLEEP=1` to pause the display and departure requests and
turn off Wi-Fi from 00:30 to 05:30 in the configured time zone.

####This does not yet work

Power settings are under `build_flags` in `platformio.ini`:

- **Timed deep sleep** is used only when the overnight window is enabled:
  connect **GPIO16 (D2 on this D1 R1)** to
  **Wemos RST**. The display's RST connects separately to **D4 / D14 / SDA
  (GPIO4)**. Set `TRAM_DEEP_SLEEP=0` for a board without the wake jumper.
  The firmware splits long nights into RTC-timed sleeps and reconnects near
  opening time to synchronize the clock.
- **Backlight:** use `TRAM_BACKLIGHT_PIN` only with an active-high, PWM-capable
  backlight **control input** or a suitable transistor driver. Do not power a
  bare LED backlight from a GPIO. The example uses GPIO15 (D10 on this board);
  the driver must let this boot pin stay low during reset. Adjust
  `TRAM_BACKLIGHT_BRIGHTNESS` from 1 to 255 (default 192). If the backlight is
  wired directly to supply, it remains powered even with a blank display.

### Uploading with the timed-wake jumper

Power off the Wemos and open the **D2 → Wemos RST** jumper before uploading.
Leave **D4 → display RST** connected. After the upload, power off again,
reconnect the jumper, and power the board back on for timed wake.

```sh
pio run -e d1 -t upload
```
