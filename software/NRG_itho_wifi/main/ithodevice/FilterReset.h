#pragma once

// HRU 300 ECO: filter reset with the message of the unit's own display menu (0x4F33, menu 4).
//
// The unit accepts it with or without a filter warning, every message counts and nothing can undo
// it. Its reply does not show whether the reset ran and can get lost. So the 4210 counters are read
// before and after, and the message is sent a second time only when they show that nothing changed.

#include <ArduinoJson.h>

#include "i2c_service.h"

extern bool updateMQTTfilterReset;

// Starts a reset. False when one is running or ended less than a minute ago.
bool filterResetStart(i2csvc::FilterAction action);
// Runs from the system control loop: queues the check of the counters some time after the message
void filterResetLoop();

// Fills root with the last result:
//   action     "cleaned" or "replaced"
//   result     "done", "not_done", "unknown" (check the display) or "not_sent" (counters not read)
//   before     {"filter_days":2,"cleanings":1}, null when not read
//   after      the same
//   timestamp  unix time of the result
// Returns false when there is no result yet.
bool getFilterResetJSON(JsonObject root);
