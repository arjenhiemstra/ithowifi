#pragma once
// CO2 control: the add-on steers the fan from CO2 readings (RF sensors joined to the add-on or values
// posted on the API). Stored in /co2control.json.

#define CO2_CONTROL_CONFIG_VERSION "001"

#include <Arduino.h>
#include <ArduinoJson.h>

class Co2ControlConfig
{
public:
  enum Output : uint8_t
  {
    OUT_AUTO = 0,
    OUT_PWM2I2C = 1,
    OUT_RFCO2 = 2,
    OUT_VREMOTE = 3,
    OUT_RFREMOTE = 4
  };

  uint8_t enabled;
  uint8_t output;      // Output
  uint8_t remote_idx;  // virtual remote or RF send remote for OUT_VREMOTE / OUT_RFREMOTE
  uint16_t ppm_min;    // ventilation starts to rise here
  uint16_t ppm_max;    // maximum ventilation from here
  uint8_t vent_min;    // %
  uint8_t vent_max;    // %
  uint8_t max_step;    // % per minute, 0 = no limit
  uint16_t lost_wait;  // minutes without a reading before the fan goes to vent_min
  uint16_t hold;   // minutes a manual command holds, 0 = not at all
  uint16_t sources;    // bit per RF device slot
  uint8_t api;         // use readings posted on the API
  char config_struct_version[4];

  mutable bool configLoaded;

  Co2ControlConfig();

  bool set(JsonObject);
  void get(JsonObject) const;
};

extern Co2ControlConfig co2ControlConfig;
