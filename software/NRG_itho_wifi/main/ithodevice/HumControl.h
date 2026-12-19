#pragma once
// Humidity control: a fast humidity rise (a shower) boosts the fan for a set time. Settings in
// config/HumControlConfig.h, the detection in hum_control_logic.h. While the CO2 control is on, the
// boost goes through it (the higher of the two levels wins); otherwise this control sets the fan.

#include <ArduinoJson.h>

#include "enum.h"

// From the system control task
void humControlLoop();

// A reading posted on the API in %RH; source names the sensor (empty = "api")
bool humControlPost(const char *source, float hum);

// Every speed or remote command passes here: a manual one ends the boost and blocks a new one for
// the hold time, or for minutes when given (timer commands)
void humControlManualCommand(cmdOrigin origin, uint16_t minutes = 0);

// Start a boost now / end the boost and any hold
void humControlStart();
void humControlStop();

// Level in % the boost asks for, -1 when there is none
int humControlBoostLevel();

// Menu item: the control is on, or there is a humidity reading to work with
bool humControlMenuVisible();

// Settings, state and sources, for the page and the API
void getHumControlJSON(JsonObject root);
