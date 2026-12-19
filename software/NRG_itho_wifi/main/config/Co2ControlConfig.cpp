#include "config/Co2ControlConfig.h"

#include <cstring>

Co2ControlConfig co2ControlConfig;

Co2ControlConfig::Co2ControlConfig()
{
  enabled = 0;
  output = OUT_AUTO;
  remote_idx = 0;
  ppm_min = 800;
  ppm_max = 1200;
  vent_min = 20;
  vent_max = 100;
  max_step = 4;
  lost_wait = 30;
  hold = 60;
  sources = 0;
  api = 1;
  strlcpy(config_struct_version, CO2_CONTROL_CONFIG_VERSION, sizeof(config_struct_version));
  configLoaded = false;
}

static int clampInt(int v, int lo, int hi)
{
  return v < lo ? lo : (v > hi ? hi : v);
}

bool Co2ControlConfig::set(JsonObject obj)
{
  bool updated = false;
  if (!obj["enabled"].isNull())
  {
    enabled = obj["enabled"].as<int>() ? 1 : 0;
    updated = true;
  }
  if (!obj["output"].isNull())
  {
    output = static_cast<uint8_t>(clampInt(obj["output"].as<int>(), OUT_AUTO, OUT_RFREMOTE));
    updated = true;
  }
  if (!obj["remote_idx"].isNull())
  {
    remote_idx = static_cast<uint8_t>(clampInt(obj["remote_idx"].as<int>(), 0, 15));
    updated = true;
  }
  if (!obj["ppm_min"].isNull())
  {
    ppm_min = static_cast<uint16_t>(clampInt(obj["ppm_min"].as<int>(), 400, 4950));
    updated = true;
  }
  if (!obj["ppm_max"].isNull())
  {
    ppm_max = static_cast<uint16_t>(clampInt(obj["ppm_max"].as<int>(), 450, 5000));
    updated = true;
  }
  if (!obj["vent_min"].isNull())
  {
    vent_min = static_cast<uint8_t>(clampInt(obj["vent_min"].as<int>(), 0, 99));
    updated = true;
  }
  if (!obj["vent_max"].isNull())
  {
    vent_max = static_cast<uint8_t>(clampInt(obj["vent_max"].as<int>(), 1, 100));
    updated = true;
  }
  if (!obj["max_step"].isNull())
  {
    max_step = static_cast<uint8_t>(clampInt(obj["max_step"].as<int>(), 0, 100));
    updated = true;
  }
  if (!obj["lost_wait"].isNull())
  {
    lost_wait = static_cast<uint16_t>(clampInt(obj["lost_wait"].as<int>(), 5, 720));
    updated = true;
  }
  if (!obj["hold"].isNull())
  {
    hold = static_cast<uint16_t>(clampInt(obj["hold"].as<int>(), 0, 720));
    updated = true;
  }
  if (obj["sources"].is<JsonArray>())
  {
    uint16_t mask = 0;
    for (JsonVariant v : obj["sources"].as<JsonArray>())
    {
      const int i = v.as<int>();
      if (i >= 0 && i < 16)
        mask |= static_cast<uint16_t>(1U << i);
    }
    sources = mask;
    updated = true;
  }
  if (!obj["api"].isNull())
  {
    api = obj["api"].as<int>() ? 1 : 0;
    updated = true;
  }
  // keep the curve usable whatever came in
  if (ppm_max < ppm_min + 50)
    ppm_max = ppm_min + 50;
  if (vent_max <= vent_min)
    vent_max = vent_min + 1;
  return updated;
}

void Co2ControlConfig::get(JsonObject obj) const
{
  obj["enabled"] = enabled;
  obj["output"] = output;
  obj["remote_idx"] = remote_idx;
  obj["ppm_min"] = ppm_min;
  obj["ppm_max"] = ppm_max;
  obj["vent_min"] = vent_min;
  obj["vent_max"] = vent_max;
  obj["max_step"] = max_step;
  obj["lost_wait"] = lost_wait;
  obj["hold"] = hold;
  JsonArray arr = obj["sources"].to<JsonArray>();
  for (int i = 0; i < 16; i++)
    if (sources & (1U << i))
      arr.add(i);
  obj["api"] = api;
}
