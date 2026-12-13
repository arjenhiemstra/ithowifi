#pragma once
// DemandFlow / QualityFlow zones: the twelve valves of the plenum with their room values from
// the status (calculated CO2, valve position, flow, RH), the fan and plenum values and the
// unit's own status fields, plus the user given zone names (same store as the Autotemp room
// names, zone n = letter n). Served on GET /api/v2/demandflow/zones for the HA integration.

#include <ArduinoJson.h>

bool isDemandFlowDevice();

// Fills root with the zones JSON. False when the status mutex is busy.
bool getDemandFlowZonesJSON(JsonObject root);

// {"names":{"1":"Kitchen","4":"Living room"}} (zone number or letter to name): stores the names
// and returns true; false when "names" is missing.
bool setDemandFlowZoneNames(JsonObject body);
