#pragma once
// User given names of the Autotemp rooms (thermostat A to L), shown on the landing page and in the
// rooms JSON (REST, websocket) next to the letter. Stored in /autotemp.json.

#define AUTOTEMP_CONFIG_VERSION "001"

#include <Arduino.h>
#include <ArduinoJson.h>

class AutotempConfig
{
public:
  static constexpr uint8_t ROOMS = 12;
  static constexpr size_t NAME_LEN = 24;

  char names[ROOMS][NAME_LEN]{};
  char config_struct_version[4];

  mutable bool configLoaded;

  AutotempConfig();

  // {"names":{"A":"Living room","C":"Kitchen"}}: a name per letter, "" or a missing letter clears it
  bool set(JsonObject);
  void get(JsonObject) const;

  const char *nameOf(uint8_t room) const; // "" when no name was given
};

extern AutotempConfig autotempConfig;
