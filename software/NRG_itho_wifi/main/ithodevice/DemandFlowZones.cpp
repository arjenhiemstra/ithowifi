#include "DemandFlowZones.h"
#include "IthoDevice.h"
#include "config/AutotempConfig.h"
#include "devices/demandflow.h"
#include "i2c_service.h"
#include "tasks/task_configandlog.h"

#include <cstring>

bool isDemandFlowDevice()
{
  return currentIthoDeviceGroup() == 0x00 && currentIthoDeviceID() == 0x0B;
}

namespace
{
  // positions in ithoDemandFlowStatusLabels; 0xFF = the zone has no such field
  struct ZoneLabels
  {
    const char *name;
    uint8_t co2, pos, flow, rh;
  };
  const ZoneLabels zones[12] = {
      {"Extractor hood", 6, 23, 35, 78},
      {"Kitchen", 7, 24, 36, 79},
      {"Toilet 1", 8, 25, 37, 80},
      {"Living room 1", 9, 26, 38, 81},
      {"Living room 2", 10, 27, 39, 82},
      {"Laundry room", 11, 28, 40, 83},
      {"Bathroom 1", 12, 29, 41, 2},
      {"Bath 2 + toilet 2", 13, 30, 42, 3},
      {"Bedroom 1", 14, 31, 43, 84},
      {"Bedroom 2", 15, 32, 44, 85},
      {"Bedroom 3", 16, 33, 45, 86},
      {"Bedroom 4", 17, 34, 46, 87}};
  const char *statusTexts[] = {"Normal", "High kitchen", "High bathroom", "High kitchen and bathroom", "Timer", "Manual control", "Measure mode", "Limited ventilation"};
  const char *settingTexts[] = {"Eco", "Comfort", "Standard"};
  const char *faultTexts[] = {"none", "RH sensor", "CO2 sensor", "RF communication", "valve", "configuration", "battery", "PIR not available", "PIR sensor fault", "CO2 sensor communication", "CO2 level out of range", "CO2 level does not change", "CO2 sensor error"};

  // status field by label position; the status holds the full or the normalized label. Caller holds the mutex.
  const ithoDeviceStatus *field(uint8_t label)
  {
    if (label == 0xFF || label >= sizeof(ithoDemandFlowStatusLabels) / sizeof(ithoDemandFlowStatusLabels[0]))
      return nullptr;
    const ithoLabels &l = ithoDemandFlowStatusLabels[label];
    for (const auto &s : ithoStatus)
    {
      if (s.name != nullptr && (strcmp(s.name, l.labelFull) == 0 || strcmp(s.name, l.labelNormalized) == 0))
        return &s;
    }
    return nullptr;
  }

  // writes the value under key, null when the field is missing or its sensor is reported unavailable
  void put(JsonObject obj, const char *key, uint8_t label)
  {
    const ithoDeviceStatus *s = field(label);
    if (s == nullptr || s->error != nullptr)
    {
      obj[key] = nullptr;
      return;
    }
    switch (s->type)
    {
    case ithoDeviceStatus::is_byte:
      obj[key] = s->value.byteval;
      break;
    case ithoDeviceStatus::is_int:
      obj[key] = s->value.intval;
      break;
    default:
      obj[key] = s->value.floatval;
      break;
    }
  }

  void putText(JsonObject obj, const char *key, uint8_t label, const char *const *texts, size_t n)
  {
    const ithoDeviceStatus *s = field(label);
    if (s == nullptr || s->error != nullptr)
      return;
    const int v = s->type == ithoDeviceStatus::is_byte ? s->value.byteval : (s->type == ithoDeviceStatus::is_int ? s->value.intval : static_cast<int>(s->value.floatval));
    if (v >= 0 && static_cast<size_t>(v) < n)
      obj[key] = texts[v];
  }
} // namespace

bool getDemandFlowZonesJSON(JsonObject root)
{
  root["device"] = isDemandFlowDevice() ? "DemandFlow" : "other";
  if (xSemaphoreTake(ithoStatusMutex, pdMS_TO_TICKS(100)) != pdTRUE)
    return false;
  put(root, "status", 0);
  putText(root, "status_text", 0, statusTexts, sizeof(statusTexts) / sizeof(statusTexts[0]));
  put(root, "setting", 1);
  putText(root, "setting_text", 1, settingTexts, sizeof(settingTexts) / sizeof(settingTexts[0]));
  put(root, "fault", 18);
  putText(root, "fault_text", 18, faultTexts, sizeof(faultTexts) / sizeof(faultTexts[0]));
  put(root, "exhaust_fan", 4);
  put(root, "supply_fan", 88);
  put(root, "plenum_co2", 5);
  put(root, "co2_sum", 19);
  put(root, "co2_measurement_zone", 65);
  JsonArray arr = root["zones"].to<JsonArray>();
  for (uint8_t i = 0; i < 12; i++)
  {
    JsonObject z = arr.add<JsonObject>();
    z["zone"] = i + 1;
    z["unit_name"] = zones[i].name;
    z["name"] = autotempConfig.nameOf(i);
    put(z, "co2", zones[i].co2);
    put(z, "valve", zones[i].pos);
    put(z, "flow", zones[i].flow);
    put(z, "rh", zones[i].rh);
  }
  xSemaphoreGive(ithoStatusMutex);
  return true;
}

bool setDemandFlowZoneNames(JsonObject body)
{
  if (!body["names"].is<JsonObject>())
    return false;
  // zone numbers to letters, letters pass through
  JsonDocument doc;
  JsonObject names = doc["names"].to<JsonObject>();
  for (JsonPair kv : body["names"].as<JsonObject>())
  {
    const char *k = kv.key().c_str();
    char letter[2] = {0, 0};
    const int n = atoi(k);
    if (n >= 1 && n <= 12)
      letter[0] = static_cast<char>('A' + n - 1);
    else if (k[0] >= 'A' && k[0] <= 'L' && k[1] == '\0')
      letter[0] = k[0];
    else
      continue;
    names[std::string(letter)] = kv.value().is<const char *>() ? kv.value().as<const char *>() : "";
  }
  autotempConfig.set(doc.as<JsonObject>());
  saveAutotempConfigflag = true;
  return true;
}
