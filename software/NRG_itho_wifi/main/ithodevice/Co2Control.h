#pragma once
// CO2 control: once per minute the highest CO2 reading of the chosen sensors becomes a ventilation
// level on the curve of co2ControlConfig and goes to the fan. Settings in config/Co2ControlConfig.h,
// the calculation in co2_control_logic.h.

#include <ArduinoJson.h>

#include "enum.h"

// From the system control task
void co2ControlLoop();

// A reading posted on the API; source names the sensor (empty = "api")
bool co2ControlPost(const char *source, int ppm);

// Every speed or remote command passes here: a manual one holds the control for the hold time,
// or for minutes when given (timer commands)
void co2ControlManualCommand(cmdOrigin origin, uint16_t minutes = 0);

// End a manual hold now
void co2ControlResume();

// Settings changed: evaluate at once
void co2ControlSettingsChanged();

// Menu item: the control is on, a CO2 sensor is joined to the add-on or a reading has been posted
bool co2ControlMenuVisible();

// Settings, state and sources, for the page and the API
void getCo2ControlJSON(JsonObject root);
