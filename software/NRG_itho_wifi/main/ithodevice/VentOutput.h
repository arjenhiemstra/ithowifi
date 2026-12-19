#pragma once
// How the CO2 and humidity control reach the fan: which output is usable and which one is used.

#include <ArduinoJson.h>

namespace ventout
{
  // same numbers as the "output" setting of both controls
  enum Output : uint8_t
  {
    OUT_AUTO = 0, // as a result: nothing usable
    OUT_PWM2I2C = 1,
    OUT_RFCO2 = 2,
    OUT_VREMOTE = 3,
    OUT_RFREMOTE = 4
  };

  bool pwmUsable();
  bool rfco2Usable();
  bool vremoteUsable(int idx);
  bool rfremoteUsable(int idx);

  // The output to use for a setting and its remote index (-1 = none); OUT_AUTO = nothing usable
  uint8_t resolve(uint8_t wanted, int wantedIdx, int &idx);

  const char *name(uint8_t output);

  // what each output choice would use, for the pages
  void availabilityJSON(JsonObject obj, int remoteIdx);
} // namespace ventout
