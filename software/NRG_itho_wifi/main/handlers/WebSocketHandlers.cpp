#include "tasks/task_web.h"

void wifiStat()
{
  JsonDocument root = wifiInfoJson();

  notifyClients(root.as<JsonObject>());
}
void jsonSystemstat()
{
  JsonDocument root;
  JsonObject systemstat = root["systemstat"].to<JsonObject>();
  systemstat["freemem"] = sys.getMemHigh();
  systemstat["memlow"] = sys.getMemLow();
  systemstat["mqqtstatus"] = MQTT_conn_state;
  systemstat["itho"] = ithoCurrentVal;
  systemstat["itho_low"] = systemConfig.itho_low;
  systemstat["itho_medium"] = systemConfig.itho_medium;
  systemstat["itho_high"] = systemConfig.itho_high;

  if (SHT3x_original || SHT3x_alternative || itho_internal_hum_temp)
  {
    systemstat["sensor_temp"] = ithoTemp;
    systemstat["sensor_hum"] = ithoHum;
    systemstat["sensor"] = 1;
  }
  systemstat["itho_llm"] = remotes.getllModeTime();
  systemstat["copy_id"] = virtualRemotes.getllModeTime();
  systemstat["ithoinit"] = ithoInitResult;
  systemstat["fan_demand"] = ithoFanDemand;
  // Current mode and timer for the landing page. RemainingTime from the unit
  // when it knows a timer runs, else the add-on queue (PWM2I2C timers).
  const char *fanInfo = getCurrentFanInfo();
  if (fanInfo != nullptr)
    systemstat["fan_info"] = fanInfo;
  int32_t unitTimerMin = getCurrentTimerRemaining();
  unsigned long queueTimerMs = 0;
  int16_t queueTimerSpeed = -1;
  ithoQueue.getHeadTimer(queueTimerMs, queueTimerSpeed);
  if (unitTimerMin > 0)
    systemstat["timer_remaining"] = unitTimerMin * 60;
  else
    systemstat["timer_remaining"] = queueTimerMs / 1000;
  systemstat["ota_progress"] = otaUpdateProgress;
  systemstat["uuid"] = uuid;
  // Shows the "Heat pump" menu item only when a heat pump (WPU) is connected
  systemstat["is_wpu"] = isWpuDevice();
  // Shows the "Rooms" menu item only when an Autotemp is connected
  systemstat["is_autotemp"] = isAutotempDevice();

  notifyClients(root.as<JsonObject>());
}
