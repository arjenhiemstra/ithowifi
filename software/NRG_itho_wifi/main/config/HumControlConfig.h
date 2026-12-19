#pragma once
// Humidity control: the add-on boosts the fan when the humidity rises fast (a shower). Readings come
// from the built in sensor, RF sensors joined to the add-on or values posted on the API.
// Stored in /humcontrol.json.

#define HUM_CONTROL_CONFIG_VERSION "001"

#include <Arduino.h>
#include <ArduinoJson.h>

class HumControlConfig
{
public:
  uint8_t enabled;
  uint8_t output;      // ventout::Output, not used while the CO2 control is on (its output is used)
  uint8_t remote_idx;  // virtual remote or RF send remote for the remote outputs
  uint8_t level;       // % during the boost
  uint16_t run_time;   // minutes the boost lasts
  uint16_t rise_rate;  // 0.1 %RH per minute: a sample rising faster counts
  uint8_t samples;     // rising samples in a row needed for a boost
  uint16_t rise;       // 0.1 %RH: total rise over those samples
  uint16_t drop_rate;  // 0.1 %RH per minute: falling faster ends the boost, 0 = off
  uint16_t hold;       // minutes a manual command blocks a new boost, 0 = not at all
  uint8_t builtin;     // use the sensor of the add-on / unit
  uint16_t sources;    // bit per RF device slot
  uint8_t api;         // use readings posted on the API
  char config_struct_version[4];

  mutable bool configLoaded;

  HumControlConfig();

  bool set(JsonObject);
  void get(JsonObject) const;
};

extern HumControlConfig humControlConfig;
