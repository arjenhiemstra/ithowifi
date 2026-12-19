#include "config/HumControlConfig.h"

#include <cstring>

HumControlConfig humControlConfig;

HumControlConfig::HumControlConfig()
{
  enabled = 0;
  output = 0;
  remote_idx = 0;
  level = 100;
  run_time = 30;
  rise_rate = 18;
  samples = 3;
  rise = 20;
  drop_rate = 180;
  hold = 60;
  builtin = 1;
  sources = 0;
  api = 1;
  strlcpy(config_struct_version, HUM_CONTROL_CONFIG_VERSION, sizeof(config_struct_version));
  configLoaded = false;
}

static int clampInt(int v, int lo, int hi)
{
  return v < lo ? lo : (v > hi ? hi : v);
}

// JSON carries %RH with one decimal, the struct tenths
static int tenths(JsonVariant v)
{
  return static_cast<int>(v.as<float>() * 10.0f + 0.5f);
}

bool HumControlConfig::set(JsonObject obj)
{
  bool updated = false;
  if (!obj["enabled"].isNull())
  {
    enabled = obj["enabled"].as<int>() ? 1 : 0;
    updated = true;
  }
  if (!obj["output"].isNull())
  {
    output = static_cast<uint8_t>(clampInt(obj["output"].as<int>(), 0, 4));
    updated = true;
  }
  if (!obj["remote_idx"].isNull())
  {
    remote_idx = static_cast<uint8_t>(clampInt(obj["remote_idx"].as<int>(), 0, 15));
    updated = true;
  }
  if (!obj["level"].isNull())
  {
    level = static_cast<uint8_t>(clampInt(obj["level"].as<int>(), 10, 100));
    updated = true;
  }
  if (!obj["run_time"].isNull())
  {
    run_time = static_cast<uint16_t>(clampInt(obj["run_time"].as<int>(), 1, 240));
    updated = true;
  }
  if (!obj["rise_rate"].isNull())
  {
    rise_rate = static_cast<uint16_t>(clampInt(tenths(obj["rise_rate"]), 1, 300));
    updated = true;
  }
  if (!obj["samples"].isNull())
  {
    samples = static_cast<uint8_t>(clampInt(obj["samples"].as<int>(), 1, 10));
    updated = true;
  }
  if (!obj["rise"].isNull())
  {
    rise = static_cast<uint16_t>(clampInt(tenths(obj["rise"]), 5, 300));
    updated = true;
  }
  if (!obj["drop_rate"].isNull())
  {
    drop_rate = static_cast<uint16_t>(clampInt(tenths(obj["drop_rate"]), 0, 1000));
    updated = true;
  }
  if (!obj["hold"].isNull())
  {
    hold = static_cast<uint16_t>(clampInt(obj["hold"].as<int>(), 0, 720));
    updated = true;
  }
  if (!obj["builtin"].isNull())
  {
    builtin = obj["builtin"].as<int>() ? 1 : 0;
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
  return updated;
}

void HumControlConfig::get(JsonObject obj) const
{
  obj["enabled"] = enabled;
  obj["output"] = output;
  obj["remote_idx"] = remote_idx;
  obj["level"] = level;
  obj["run_time"] = run_time;
  obj["rise_rate"] = rise_rate / 10.0f;
  obj["samples"] = samples;
  obj["rise"] = rise / 10.0f;
  obj["drop_rate"] = drop_rate / 10.0f;
  obj["hold"] = hold;
  obj["builtin"] = builtin;
  JsonArray arr = obj["sources"].to<JsonArray>();
  for (int i = 0; i < 16; i++)
    if (sources & (1U << i))
      arr.add(i);
  obj["api"] = api;
}
