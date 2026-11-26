#pragma once

// Autotemp room overview: read-only.
//
// Reads which room (thermostat A..L) controls which valves on which distributor, and which
// valves are fitted (0x4030 banks 0 and 1, see autotemp_rooms.h). The result is kept in RAM for
// the "Rooms" web page and the REST API. Nothing is written to the Autotemp.
//
// When it reads:
//   - opening the "Rooms" page when there is no data yet (or the device changed),
//   - the "Read from Autotemp" button,
//   - POST /api/v2/autotemp/rooms/refresh.
// Never at boot and never periodically: the configuration only changes when an installer
// changes it.
//
// Other devices: every entry point checks isAutotempDevice() first. On a heat pump banks 0 and 1
// mean something else, so they are never asked there.

#include <cstdint>
#include <ArduinoJson.h>

enum class AutotempRoomsStart : uint8_t
{
  started,     // a new read was queued
  busy,        // a read is already running
  not_autotemp // connected device is not an Autotemp
};

// Starts reading the room configuration (in the background, via the I2C queue)
AutotempRoomsStart autotempRoomsRefresh();

// True when there is no usable data yet for the connected device
bool autotempRoomsNeedRead();

// Fills root with the last read result:
//   state          "none" | "reading" | "ok" | "partial" | "unsupported" | "error" | "not_autotemp"
//   product_version, list_version, age (s), stale, fitted_known
//   rooms[]        {letter, n, valves[] {distributor, valve}}
//   distributors[] {n, name, valves[] {valve, fitted, rooms[]}}   (only distributors in use)
//   warnings[]     texts
// Returns false if the data lock could not be taken (caller may retry).
bool getAutotempRoomsJSON(JsonObject root);
