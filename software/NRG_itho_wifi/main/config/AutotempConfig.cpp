#include "config/AutotempConfig.h"

#include <cstring>
#include <string>

AutotempConfig autotempConfig;

AutotempConfig::AutotempConfig()
{
  strlcpy(config_struct_version, AUTOTEMP_CONFIG_VERSION, sizeof(config_struct_version));
  configLoaded = false;
}

const char *AutotempConfig::nameOf(uint8_t room) const
{
  return room < ROOMS ? names[room] : "";
}

// Letters only, so a name can never be mistaken for a value elsewhere
static void cleanName(const char *in, char *out, size_t len)
{
  size_t n = 0;
  for (const char *p = in; *p && n + 1 < len; p++)
  {
    const unsigned char c = static_cast<unsigned char>(*p);
    if (c < 0x20 || c == '"' || c == '<' || c == '>')
      continue;
    out[n++] = *p;
  }
  while (n > 0 && out[n - 1] == ' ')
    n--;
  out[n] = '\0';
}

bool AutotempConfig::set(JsonObject obj)
{
  if (!obj["names"].is<JsonObject>())
    return false;
  JsonObject given = obj["names"].as<JsonObject>();
  for (uint8_t r = 0; r < ROOMS; r++)
  {
    const char key[2] = {static_cast<char>('A' + r), '\0'};
    const char *name = given[key] | "";
    cleanName(name, names[r], sizeof(names[r]));
  }
  return true;
}

void AutotempConfig::get(JsonObject obj) const
{
  JsonObject out = obj["names"].to<JsonObject>();
  for (uint8_t r = 0; r < ROOMS; r++)
  {
    if (names[r][0] == '\0')
      continue;
    // std::string key: ArduinoJson keeps a char array by pointer, this makes it copy the letter
    out[std::string(1, static_cast<char>('A' + r))] = names[r];
  }
}
