#include "api/WebAPIv2Rest.h"
#include "api/WebAPIv2.h"
#include "api/StreamResponse.h"
#include "config/SystemConfig.h"
#include "globals.h"
#include "generic_functions.h"
#include "IthoQueue.h"
#include "config/IthoRemote.h"
#include "ithodevice/IthoDevice.h"
#include "ithodevice/WpuFaultSettings.h"
#include "ithodevice/AutotempRooms.h"
#include "ithodevice/DemandFlowZones.h"
#include "config/AutotempConfig.h"
#include "tasks/task_configandlog.h"
#include "simulation/SimulatedDevice.h"
#include "tasks/task_syscontrol.h"
#include "ithodevice/RFKwhMeters.h"
#include "ithodevice/Co2Control.h"
#include "config/Co2ControlConfig.h"
#include "ithodevice/HumControl.h"
#include "config/HumControlConfig.h"
#include "config/KwhMeterConfig.h"

#include <ESPAsyncWebServer.h>
#include <new>
#include <AsyncJson.h>
#include <ArduinoJson.h>

// --- Helpers ---

// Gate REST requests during active OTA download. The HTTPS TLS session
// consumes ~30-40KB of heap; concurrent JSON serialization can trigger
// std::bad_alloc and crash the async_tcp task. Return 503 early so
// callers (HA integration, scripts, browser) get a clean retry signal
// instead of a dead device. The /api/v2/ota endpoint is exempt so
// progress monitoring still works.
static bool checkOTABusy(AsyncWebServerRequest *request)
{
  int p = otaUpdateProgress;
  if (p >= 0 && p <= 100)
  {
    request->send(503, "text/plain", "OTA update in progress");
    return true;
  }
  return false;
}

static bool checkAuthOnly(AsyncWebServerRequest *request)
{
  if (systemConfig.syssec_api)
  {
    if (!request->authenticate(systemConfig.sys_username, systemConfig.sys_password))
    {
      request->requestAuthentication();
      return false;
    }
  }
  return true;
}

static bool checkRestAuth(AsyncWebServerRequest *request)
{
  if (checkOTABusy(request))
    return false;
  return checkAuthOnly(request);
}

// Serialize a JSON response via AsyncResponseStream (503 when the heap is exhausted, see StreamResponse.h)
static void sendJsonResponse(AsyncWebServerRequest *request, JsonDocument &doc, int statusCode)
{
  sendStreamResponse(request, "application/json", [&doc, statusCode](AsyncResponseStream *response)
                     {
    response->addHeader("Access-Control-Allow-Origin", "*");
    response->setCode(statusCode);
    serializeJson(doc, *response); }, measureJson(doc));
}

// Writes the envelope around data instead of copying data into an envelope document
static void sendSuccess(AsyncWebServerRequest *request, JsonDocument &data, int statusCode = 200)
{
  static const char prefix[] = "{\"status\":\"success\",\"data\":";
  time_t now;
  time(&now);
  data["timestamp"] = now;
  sendStreamResponse(request, "application/json", [&data, statusCode](AsyncResponseStream *response)
                     {
    response->addHeader("Access-Control-Allow-Origin", "*");
    response->setCode(statusCode);
    response->print(prefix);
    serializeJson(data, *response);
    response->print('}'); }, sizeof(prefix) - 1 + measureJson(data) + 1);
}

static void sendFail(AsyncWebServerRequest *request, const char *reason, int statusCode = 400)
{
  JsonDocument doc;
  doc["status"] = "fail";
  time_t now;
  time(&now);
  doc["data"]["timestamp"] = now;
  doc["data"]["failreason"] = reason;
  sendJsonResponse(request, doc, statusCode);
}

static void sendError(AsyncWebServerRequest *request, const char *message, int statusCode = 500)
{
  JsonDocument doc;
  doc["status"] = "error";
  doc["message"] = message;
  time_t now;
  time(&now);
  doc["timestamp"] = now;
  sendJsonResponse(request, doc, statusCode);
}

// --- GET endpoints ---

// GET /api/v2/speed
static void handleGetSpeed(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  JsonDocument data;
  data["currentspeed"] = ithoCurrentVal;
  // Add-on-tracked timer head-of-queue (timer1/2/3, cook30/60 in PWM2I2C
  // mode). Itho-side RemainingTime stays 0 for these because the unit
  // only sees a PWM speed write — surface our own countdown here so
  // consumers (HA integration) can show a remaining-time entity.
  unsigned long timerRemainingMs = 0;
  int16_t timerSpeed = -1;
  ithoQueue.getHeadTimer(timerRemainingMs, timerSpeed);
  data["timer_remaining_ms"] = timerRemainingMs;
  data["timer_speed"] = timerSpeed;
  sendSuccess(request, data);
}

// GET /api/v2/status
static void handleGetStatus(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  JsonDocument data;
  JsonObject obj = data["ithostatus"].to<JsonObject>();
  getIthoStatusJSON(obj);
  sendSuccess(request, data);
}

// GET /api/v2/device
static void handleGetDevice(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  JsonDocument data;
  JsonObject obj = data["deviceinfo"].to<JsonObject>();
  getDeviceInfoJSON(obj);
  sendSuccess(request, data);
}

// GET /api/v2/ota
// Combined firmware info + OTA progress for HA / other integrations.
static void handleGetOTA(AsyncWebServerRequest *request)
{
  // Exempt from OTA-busy gate so progress monitoring works during download.
  if (!checkAuthOnly(request))
    return;
  JsonDocument data;
  JsonObject obj = data["ota"].to<JsonObject>();
  obj["installed_version"] = fw_version;
  obj["latest_fw"] = firmwareInfo.latest_fw;
  obj["latest_beta_fw"] = firmwareInfo.latest_beta_fw;
  obj["fw_update_available"] = firmwareInfo.fw_update_available;

  int p = otaUpdateProgress;
  const char *state;
  if (p == -1)
    state = "idle";
  else if (p == -2)
    state = "error";
  else if (p == 101)
    state = "done";
  else if (p == 0)
    state = "starting";
  else
    state = "downloading";
  obj["state"] = state;
  obj["progress"] = (p >= 0 && p <= 100) ? p : 0;
  obj["raw"] = p;
  sendSuccess(request, data);
}

// POST /api/v2/ota
// Body: {"channel":"stable"} | {"channel":"beta"} | {"url":"https://github.com/arjenhiemstra/ithowifi/..."}
static void handlePostOTA(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;

  JsonObject body = json.as<JsonObject>();

  if (!body["url"].isNull())
  {
    const char *url = body["url"] | "";
    if (strncmp(url, "https://github.com/arjenhiemstra/ithowifi/", 42) != 0)
    {
      sendFail(request, "invalid firmware URL");
      return;
    }
    JsonDocument data;
    data["result"] = "firmware update started";
    data["url"] = url;
    sendSuccess(request, data);
    triggerOTAUpdateFromURL(url);
    return;
  }

  if (!body["channel"].isNull())
  {
    const char *channel = body["channel"] | "";
    bool beta = (strcmp(channel, "beta") == 0);
    if (!beta && strcmp(channel, "stable") != 0)
    {
      sendFail(request, "invalid channel - must be 'stable' or 'beta'");
      return;
    }
    if (strlen(beta ? firmwareInfo.link_beta : firmwareInfo.link) == 0)
    {
      sendFail(request, "no firmware URL available - run firmware check first or check internet connection");
      return;
    }
    JsonDocument data;
    data["result"] = "firmware update started";
    data["url"] = beta ? firmwareInfo.link_beta : firmwareInfo.link;
    data["version"] = beta ? firmwareInfo.latest_beta_fw : firmwareInfo.latest_fw;
    sendSuccess(request, data);
    triggerOTAUpdate(beta);
    return;
  }

  sendFail(request, "missing required field: channel or url");
}

// GET /api/v2/queue
static void handleGetQueue(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  JsonDocument data;
  JsonArray arr = data["queue"].to<JsonArray>();
  ithoQueue.get(arr);
  data["ithoSpeed"] = ithoQueue.ithoSpeed;
  data["ithoOldSpeed"] = ithoQueue.ithoOldSpeed;
  data["fallBackSpeed"] = ithoQueue.fallBackSpeed;
  sendSuccess(request, data);
}

// GET /api/v2/lastcmd
static void handleGetLastCmd(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  JsonDocument data;
  JsonObject obj = data["lastcmd"].to<JsonObject>();
  getLastCMDinfoJSON(obj);
  sendSuccess(request, data);
}

// GET /api/v2/remotes
static void handleGetRemotes(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  JsonDocument data;
  // Full remote config (new format)
  JsonObject obj = data.to<JsonObject>();
  remotes.get(obj, "remotes");
  // Legacy capabilities (backward compat)
  JsonObject legacy = data["remotesinfo"].to<JsonObject>();
  getRemotesInfoJSON(legacy);
  sendSuccess(request, data);
}

// GET /api/v2/vremotes
static void handleGetVRemotes(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  JsonDocument data;
  JsonObject obj = data.to<JsonObject>();
  virtualRemotes.get(obj, "vremotesinfo");
  sendSuccess(request, data);
}

// GET /api/v2/rfstatus?id=AA:BB:CC or ?name=X (optional filter, id wins)
static void handleGetRFStatus(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;

  JsonDocument data;

  if (request->hasParam("id") || request->hasParam("name"))
  {
    const char *idFilter = request->hasParam("id") ? request->getParam("id")->value().c_str() : nullptr;
    const char *nameFilter = request->hasParam("name") ? request->getParam("name")->value().c_str() : nullptr;
    for (int i = 0; i < MAX_RF_STATUS_SOURCES; i++)
    {
      if (!rfStatusSources[i].active || !rfStatusSources[i].tracked)
        continue;
      if (!rfStatusSourceMatches(i, nameFilter, idFilter))
        continue;

      JsonObject obj = data["rfstatus"].to<JsonObject>();
      char idStr[10];
      snprintf(idStr, sizeof(idStr), "%02X:%02X:%02X",
               rfStatusSources[i].id[0], rfStatusSources[i].id[1], rfStatusSources[i].id[2]);
      obj["id"] = idStr;
      obj["name"] = rfStatusSources[i].name;
      obj["lastSeen"] = static_cast<int32_t>(rfStatusSources[i].lastSeen);
      JsonObject mdata = obj["data"].to<JsonObject>();
      if (xSemaphoreTake(rfStatusMutex, pdMS_TO_TICKS(100)) == pdTRUE)
      {
        for (const auto &m : rfStatusSources[i].measurements31D9)
        {
          if (m.type == ithoDeviceMeasurements::is_int)
            mdata[m.name] = m.value.intval;
          else if (m.type == ithoDeviceMeasurements::is_float)
            mdata[m.name] = m.value.floatval;
          else if (m.type == ithoDeviceMeasurements::is_string)
            mdata[m.name] = m.value.stringval;
        }
        for (const auto &m : rfStatusSources[i].measurements31DA)
        {
          if (m.type == ithoDeviceMeasurements::is_int)
            mdata[m.name] = m.value.intval;
          else if (m.type == ithoDeviceMeasurements::is_float)
            mdata[m.name] = m.value.floatval;
          else if (m.type == ithoDeviceMeasurements::is_string)
            mdata[m.name] = m.value.stringval;
        }
        for (const auto &m : rfStatusSources[i].measurements10D0)
        {
          if (m.type == ithoDeviceMeasurements::is_int)
            mdata[m.name] = m.value.intval;
          else if (m.type == ithoDeviceMeasurements::is_float)
            mdata[m.name] = m.value.floatval;
          else if (m.type == ithoDeviceMeasurements::is_string)
            mdata[m.name] = m.value.stringval;
        }
        xSemaphoreGive(rfStatusMutex);
      }
      sendSuccess(request, data);
      return;
    }
    sendFail(request, "source not found", 404);
    return;
  }

  JsonObject obj = data["rfstatus"].to<JsonObject>();
  getRFStatusJSON(obj, -1, true);
  sendSuccess(request, data);
}

// GET /api/v2/settings?index=N
// GET /api/v2/kwhmeters: RF kWh meters (configured and heard), keyed by id (hex bytes), plus the poll settings
static void handleGetKwhMeters(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  JsonDocument data;
  data["enabled"] = systemConfig.itho_rf_kwh;
  data["interval"] = kwhMeterConfig.interval;
  getRFKwhMetersJSON(data["kwhmeters"].to<JsonObject>());
  sendSuccess(request, data);
}

// GET /api/v2/co2control: settings, state and sensors of the CO2 control
static void handleGetCo2Control(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  JsonDocument data;
  getCo2ControlJSON(data.to<JsonObject>());
  sendSuccess(request, data);
}

// PUT /api/v2/co2control: any of the settings, e.g. {"enabled":1,"ppm_min":750,"ppm_max":1100}
static void handlePutCo2Control(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;
  if (!json.is<JsonObject>() || !co2ControlConfig.set(json.as<JsonObject>()))
  {
    sendFail(request, "no CO2 control setting in the body");
    return;
  }
  saveCo2ControlConfigflag = true;
  co2ControlSettingsChanged();
  JsonDocument data;
  co2ControlConfig.get(data.to<JsonObject>());
  sendSuccess(request, data);
}

// POST /api/v2/co2control/measurement: a CO2 reading from another sensor
// Body: {"co2":820,"source":"living"}; source is optional, four sources at most
static void handlePostCo2Measurement(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;
  JsonObject body = json.as<JsonObject>();
  if (!body["co2"].is<int>())
  {
    sendFail(request, "missing required field: co2");
    return;
  }
  const int co2 = body["co2"].as<int>();
  const char *source = body["source"] | "";
  if (!co2ControlPost(source, co2))
  {
    sendFail(request, "co2 value out of range (1-10000)");
    return;
  }
  JsonDocument data;
  data["result"] = "co2 reading stored";
  data["co2"] = co2;
  data["source"] = source[0] ? source : "api";
  data["used"] = co2ControlConfig.enabled == 1 && co2ControlConfig.api == 1;
  sendSuccess(request, data);
}

// GET /api/v2/humcontrol: settings, state and sensors of the humidity control
static void handleGetHumControl(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  JsonDocument data;
  getHumControlJSON(data.to<JsonObject>());
  sendSuccess(request, data);
}

// PUT /api/v2/humcontrol: any of the settings, e.g. {"enabled":1,"level":80,"run_time":20};
// {"start":true} starts a boost now, {"stop":true} ends the boost and a hold
static void handlePutHumControl(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;
  JsonObject body = json.as<JsonObject>();
  bool done = false;
  if (body["start"].is<bool>() && body["start"].as<bool>())
  {
    humControlStart();
    done = true;
  }
  else if (body["stop"].is<bool>() && body["stop"].as<bool>())
  {
    humControlStop();
    done = true;
  }
  else if (json.is<JsonObject>() && humControlConfig.set(body))
  {
    saveHumControlConfigflag = true;
    done = true;
  }
  if (!done)
  {
    sendFail(request, "no humidity control setting in the body");
    return;
  }
  JsonDocument data;
  humControlConfig.get(data.to<JsonObject>());
  sendSuccess(request, data);
}

// POST /api/v2/humcontrol/measurement: a humidity reading from another sensor
// Body: {"hum":63.5,"source":"bathroom"}; source is optional, four sources at most
static void handlePostHumMeasurement(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;
  JsonObject body = json.as<JsonObject>();
  if (!body["hum"].is<float>())
  {
    sendFail(request, "missing required field: hum");
    return;
  }
  const float hum = body["hum"].as<float>();
  const char *source = body["source"] | "";
  if (!humControlPost(source, hum))
  {
    sendFail(request, "hum value out of range (1-100)");
    return;
  }
  JsonDocument data;
  data["result"] = "humidity reading stored";
  data["hum"] = hum;
  data["source"] = source[0] ? source : "api";
  data["used"] = humControlConfig.enabled == 1 && humControlConfig.api == 1;
  sendSuccess(request, data);
}

static void handleGetSettings(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;

  // Without an index: the settings API state and the indexes activated for writing, with
  // their labels for the connected unit (no I2C traffic). Clients build their controls from this.
  if (!request->hasParam("index"))
  {
    JsonDocument data;
    data["settings_api"] = systemConfig.api_settings;
    data["length"] = currentIthoSettingsLength();
    JsonArray activated = data["activated"].to<JsonArray>();
    for (JsonVariant el : systemConfig.api_settings_activated.as<JsonArray>())
    {
      const unsigned long idx = el.as<unsigned long>();
      if (idx >= currentIthoSettingsLength())
        continue;
      JsonObject o = activated.add<JsonObject>();
      o["index"] = idx;
      o["label"] = getSettingLabel(idx);
    }
    sendSuccess(request, data);
    return;
  }

  const char *indexStr = request->getParam("index")->value().c_str();
  unsigned long idx;
  try
  {
    size_t pos;
    idx = std::stoul(indexStr, &pos);
    if (pos != strlen(indexStr))
      throw std::invalid_argument("extra characters after index");
  }
  catch (const std::exception &e)
  {
    sendFail(request, "invalid index parameter");
    return;
  }

  if (ithoSettingsArray == nullptr)
  {
    sendFail(request, "settings array not initialized");
    return;
  }

  if (idx >= currentIthoSettingsLength())
  {
    sendFail(request, "index out of range");
    return;
  }

  resultPtr2410 = nullptr;
  resultPtr2410 = sendQuery2410(idx, false);

  ithoSettings *setting = &ithoSettingsArray[idx];
  double cur = 0.0, min = 0.0, max = 0.0;

  if (resultPtr2410 == nullptr)
  {
    sendError(request, "I2C command failed", 503); // temporary, the client can retry (#390)
    return;
  }

  if (!decodeQuery2410(resultPtr2410, setting, &cur, &min, &max))
  {
    sendError(request, "failed to decode setting value");
    return;
  }

  JsonDocument data;
  data["index"] = idx;
  data["label"] = getSettingLabel(idx);
  data["current"] = cur;
  data["minimum"] = min;
  data["maximum"] = max;
  sendSuccess(request, data);
}

// --- POST/PUT endpoint handlers ---

// POST /api/v2/command
// Body: {"command":"low"} or {"speed":100} or {"speed":100,"timer":10}
static void handlePostCommand(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;

  JsonObject body = json.as<JsonObject>();

  // Handle percentage (0-100) and fandemand (0-200)
  // RF CO2 mode: auto command + ventilation demand
  // PWM2I2C mode: mapped to speed (0-255)
  if (!body["percentage"].isNull() || !body["fandemand"].isNull())
  {
    int demand = 0;
    if (!body["percentage"].isNull())
    {
      int pct = body["percentage"].as<int>();
      if (pct < 0 || pct > 100)
      {
        sendFail(request, "percentage out of range (0-100)");
        return;
      }
      demand = pct * 2; // 0-100% → 0-200 demand
    }
    else
    {
      demand = body["fandemand"].as<int>();
      if (demand < 0 || demand > 200)
      {
        sendFail(request, "fandemand out of range (0-200)");
        return;
      }
    }

    if (systemConfig.itho_control_interface == 1)
    {
      // RF CO2 mode: the unit only accepts a 31E0 demand when in auto.
      // If FanInfo confirms auto, send only the demand. Otherwise send
      // an "auto" RF command first, then the demand.
      int rfIdx = -1;
      for (int ri = 0; ri < remotes.getMaxRemotes(); ri++)
      {
        if (remotes.isEmptySlot(ri)) continue;
        if (remotes.getRemoteFunction(ri) == RemoteFunctions::SEND &&
            remotes.getRemoteType(ri) == RemoteTypes::RFTCO2)
        {
          rfIdx = ri;
          break;
        }
      }
      if (rfIdx < 0)
      {
        sendFail(request, "no Send+RFTCO2 remote configured");
        return;
      }
      bool sentAuto = false;
      if (!fanIsInAuto())
      {
        ithoExecRFCommand(rfIdx, "auto", HTMLAPI);
        delay(200);
        sentAuto = true;
      }
      ithoSendRFDemand(rfIdx, (uint8_t)demand, 0, HTMLAPI);
      JsonDocument data;
      data["result"] = sentAuto ? "auto + demand sent via RF CO2" : "demand sent via RF CO2";
      data["demand"] = demand;
      data["index"] = rfIdx;
      if (!body["percentage"].isNull()) data["percentage"] = body["percentage"].as<int>();
      sendSuccess(request, data);
    }
    else if (systemConfig.itho_pwm2i2c == 1)
    {
      // PWM2I2C mode: map demand (0-200) to speed (0-255)
      int speed = (demand * 255) / 200;
      char speedStr[8];
      snprintf(speedStr, sizeof(speedStr), "%d", speed);
      ithoSetSpeed(speedStr, HTMLAPI);
      JsonDocument data;
      data["result"] = "speed set via PWM2I2C";
      data["speed"] = speed;
      data["demand"] = demand;
      if (!body["percentage"].isNull()) data["percentage"] = body["percentage"].as<int>();
      sendSuccess(request, data);
    }
    else
    {
      sendFail(request, "device does not support percentage/fandemand - no RF CO2 or PWM2I2C available");
    }
    return;
  }

  // Validate speed range before delegating
  if (!body["speed"].isNull())
  {
    int speed = body["speed"].as<int>();
    if (speed < 0 || speed > 255)
    {
      sendFail(request, "speed out of range (0-255)");
      return;
    }
  }
  if (!body["timer"].isNull())
  {
    int timer = body["timer"].as<int>();
    if (timer < 0 || timer > 65535)
    {
      sendFail(request, "timer out of range (0-65535)");
      return;
    }
  }

  // Convert JSON values to string params (process* functions expect const char*)
  JsonDocument params;
  if (!body["command"].isNull())
    params["command"] = body["command"];
  if (!body["duration"].isNull())
    params["duration"] = body["duration"].as<int>();
  if (!body["speed"].isNull())
  {
    char buf[8];
    snprintf(buf, sizeof(buf), "%d", body["speed"].as<int>());
    params["speed"] = buf;
  }
  if (!body["timer"].isNull())
  {
    char buf[8];
    snprintf(buf, sizeof(buf), "%d", body["timer"].as<int>());
    params["timer"] = buf;
  }

  JsonDocument responseDoc;

  // Try named command first, then speed/timer
  auto status = processCommand(params.as<JsonObject>(), responseDoc);
  if (status == ApiResponse::status::CONTINUE)
    status = processPWMSpeedTimerCommands(params.as<JsonObject>(), responseDoc);

  if (status == ApiResponse::status::SUCCESS)
    sendSuccess(request, responseDoc);
  else if (status == ApiResponse::status::FAIL)
    sendFail(request, responseDoc["failreason"] | "command failed");
  else if (status == ApiResponse::status::ERROR)
    sendError(request, responseDoc["message"] | "internal error");
  else
    sendFail(request, "missing required field: command, speed, or timer");
}

// POST /api/v2/vremote
// Body: {"command":"low","index":0} or {"command":"low","name":"remote1"}
static void handlePostVRemote(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;

  JsonObject body = json.as<JsonObject>();

  // Map REST field names to the legacy parameter names
  JsonDocument params;
  if (!body["command"].isNull())
    params["vremotecmd"] = body["command"];
  if (!body["index"].isNull())
  {
    char idx[8];
    snprintf(idx, sizeof(idx), "%d", body["index"].as<int>());
    params["vremoteindex"] = idx;
  }
  if (!body["name"].isNull())
    params["vremotename"] = body["name"];
  if (!body["duration"].isNull())
    params["duration"] = body["duration"].as<int>();

  JsonDocument responseDoc;
  auto status = processVremoteCommands(params.as<JsonObject>(), responseDoc);

  if (status == ApiResponse::status::SUCCESS)
    sendSuccess(request, responseDoc);
  else if (status == ApiResponse::status::FAIL)
    sendFail(request, responseDoc["failreason"] | "command failed");
  else
    sendFail(request, "missing required field: command");
}

// POST /api/v2/rfremote
// Body: {"command":"low","index":0}
static void handlePostRFRemote(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;

  JsonObject body = json.as<JsonObject>();
  JsonDocument params;
  if (!body["command"].isNull())
    params["rfremotecmd"] = body["command"];
  if (!body["index"].isNull())
  {
    char idx[8];
    snprintf(idx, sizeof(idx), "%d", body["index"].as<int>());
    params["rfremoteindex"] = idx;
  }
  if (!body["duration"].isNull())
    params["duration"] = body["duration"].as<int>();

  JsonDocument responseDoc;
  auto status = processRFremoteCommands(params.as<JsonObject>(), responseDoc);

  if (status == ApiResponse::status::SUCCESS)
    sendSuccess(request, responseDoc);
  else if (status == ApiResponse::status::FAIL)
    sendFail(request, responseDoc["failreason"] | "command failed");
  else
    sendFail(request, "missing required field: command");
}

// POST /api/v2/rfco2
// Body: {"co2":800,"index":2}
static void handlePostRFCO2(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;

  JsonObject body = json.as<JsonObject>();
  if (body["co2"].isNull())
  {
    sendFail(request, "missing required field: co2");
    return;
  }

  uint16_t co2 = body["co2"].as<uint16_t>();
  uint8_t idx = body["index"] | 0;

  if (co2 > 10000)
  {
    sendFail(request, "co2 value out of range (0-10000)");
    return;
  }

  if (ithoSendRFCO2(idx, co2, HTMLAPI))
  {
    JsonDocument data;
    data["result"] = "rf co2 value sent";
    data["co2"] = co2;
    data["index"] = idx;
    sendSuccess(request, data);
  }
  else
  {
    sendFail(request, "rf co2 send failed - remote must be RFT CO2 type");
  }
}

// POST /api/v2/rfdemand
// Body: {"demand":150,"zone":0,"index":2}
static void handlePostRFDemand(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;

  JsonObject body = json.as<JsonObject>();
  if (body["demand"].isNull())
  {
    sendFail(request, "missing required field: demand");
    return;
  }

  uint8_t demand = body["demand"].as<uint8_t>();
  uint8_t zone = body["zone"] | 0;
  uint8_t idx = body["index"] | 0;

  if (body["demand"].as<int>() > 200)
  {
    sendFail(request, "demand value out of range (0-200)");
    return;
  }

  if (ithoSendRFDemand(idx, demand, zone, HTMLAPI))
  {
    JsonDocument data;
    data["result"] = "rf demand sent";
    data["demand"] = demand;
    data["zone"] = zone;
    data["index"] = idx;
    sendSuccess(request, data);
  }
  else
  {
    sendFail(request, "rf demand send failed - remote must be RFT CO2 or RFT RV type");
  }
}

// POST /api/v2/rfremote/setpoint
// Body: {"index":2,"setpoint":20.5}  (discovered Itho Spider thermostat, 5-30 C in 0.5 steps)
static void handlePostRFSetpoint(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;

  JsonObject body = json.as<JsonObject>();
  if (body["setpoint"].isNull() || body["index"].isNull())
  {
    sendFail(request, "missing required field: setpoint or index");
    return;
  }
  const int idx = body["index"].as<int>();
  const char *err = ithoSetSpiderSetpoint(idx, body["setpoint"].as<float>());
  if (err != nullptr)
  {
    sendFail(request, err);
    return;
  }
  JsonDocument data;
  data["result"] = "setpoint sent";
  data["setpoint"] = remotes.getThermostatSetpoint(idx) / 100.0;
  data["index"] = idx;
  sendSuccess(request, data);
}

// POST /api/v2/rf/config
// Body: {"index":1,"setting":"setrfdevicesourceid","value":"96,C8,B6"}
static void handlePostRFConfig(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;

  JsonObject body = json.as<JsonObject>();
  JsonDocument params;
  if (!body["index"].isNull())
  {
    char idx[8];
    snprintf(idx, sizeof(idx), "%d", body["index"].as<int>());
    params["setrfremote"] = idx;
  }
  if (!body["setting"].isNull())
    params["setting"] = body["setting"];
  if (!body["value"].isNull())
    params["settingvalue"] = body["value"];

  JsonDocument responseDoc;
  auto status = processSetRFremote(params.as<JsonObject>(), responseDoc);

  if (status == ApiResponse::status::SUCCESS)
    sendSuccess(request, responseDoc);
  else if (status == ApiResponse::status::FAIL)
    sendFail(request, responseDoc["failreason"] | "config update failed");
  else
    sendFail(request, "missing required fields: index, setting, value");
}

// PUT /api/v2/settings
// Body: {"index":5,"value":50}
static void handlePutSettings(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;

  JsonObject body = json.as<JsonObject>();
  if (body["index"].isNull() || body["value"].isNull())
  {
    sendFail(request, "missing required fields: index and value");
    return;
  }

  // Convert to the string-based params format expected by processSetsettingCommands
  JsonDocument params;
  char idxStr[12], valStr[20];
  snprintf(idxStr, sizeof(idxStr), "%d", body["index"].as<int>());
  // Handle both int and float values
  if (body["value"].is<float>() && body["value"].as<float>() != body["value"].as<int>())
    snprintf(valStr, sizeof(valStr), "%g", body["value"].as<double>());
  else
    snprintf(valStr, sizeof(valStr), "%d", body["value"].as<int>());
  params["setsetting"] = idxStr;
  params["value"] = valStr;

  JsonDocument responseDoc;
  auto status = processSetsettingCommands(params.as<JsonObject>(), responseDoc);

  if (status == ApiResponse::status::SUCCESS)
  {
    responseDoc["index"] = body["index"].as<int>();
    sendSuccess(request, responseDoc);
  }
  else if (status == ApiResponse::status::FAIL)
    sendFail(request, responseDoc["failreason"] | "setting update failed", responseDoc["code"] | 400);
  else if (status == ApiResponse::status::ERROR)
    sendError(request, responseDoc["message"] | "I2C error", responseDoc["code"] | 500);
  else
    sendFail(request, "unable to process setting");
}

// POST /api/v2/debug
// Body: {"action":"reboot"} or {"action":"level1"}
static unsigned long lastRebootRequest = 0;

static void handlePostDebug(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;

  JsonObject body = json.as<JsonObject>();

  if (body["action"].isNull())
  {
    sendFail(request, "missing required field: action");
    return;
  }

  const char *action = body["action"];
  if (action != nullptr && strcmp(action, "reboot") == 0)
  {
    if (millis() - lastRebootRequest < 5000)
    {
      sendFail(request, "reboot rate limited - wait 5 seconds", 429);
      return;
    }
    lastRebootRequest = millis();
  }

  JsonDocument params;
  params["debug"] = body["action"];
  params["data"] = body["data"];
  params["repeats"] = body["repeats"];
  params["dest"] = body["dest"];
  params["opcode"] = body["opcode"];
  params["src"] = body["src"];

  JsonDocument responseDoc;
  auto status = processDebugCommands(params.as<JsonObject>(), responseDoc);

  if (status == ApiResponse::status::SUCCESS)
    sendSuccess(request, responseDoc);
  else
    sendFail(request, responseDoc["failreason"] | "invalid action");
}

// POST /api/v2/wpu/outside_temp
// Body: {"temp": 12.5} or {"temp": 4, "temporary_temp": 10.5, "valid_until": 1677936000}
static void handlePostOutsideTemp(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;
  if (systemConfig.api_settings == 0)
  {
    sendFail(request, "The settings API is disabled", 403);
    return;
  }

  JsonObject body = json.as<JsonObject>();
  if (body["temp"].isNull())
  {
    sendFail(request, "missing required field: temp");
    return;
  }

  JsonDocument params;
  params["outside_temp"] = body["temp"];
  if (!body["temporary_temp"].isNull())
  {
    params["temporary_outside_temp"] = body["temporary_temp"];
    params["valid_until"] = body["valid_until"];
  }

  JsonDocument responseDoc;
  auto status = processSetOutsideTemperature(params.as<JsonObject>(), responseDoc);

  if (status == ApiResponse::status::SUCCESS)
  {
    JsonDocument data;
    data["result"] = "outside temperature set";
    data["temp"] = responseDoc["cmdvalue"];
    if (!responseDoc["valid_until"].isNull())
    {
      data["temporary_temp"] = responseDoc["temporary_outside_temp"];
      data["valid_until"] = responseDoc["valid_until"];
    }
    sendSuccess(request, data);
  }
  else if (status == ApiResponse::status::FAIL)
    sendFail(request, responseDoc["failreason"] | "temperature set failed", responseDoc["code"] | 400);
  else
    sendError(request, responseDoc["message"] | "internal error");
}

// GET /api/v2/wpu/faults
// Active and reported heat pump faults with texts, from the last 0x4220 poll
static void handleGetWpuFaults(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  if (!isWpuDevice())
  {
    sendFail(request, "connected device is not a heat pump (WPU)");
    return;
  }
  JsonDocument data;
  if (!getWpuFaultsJSON(data.to<JsonObject>()))
  {
    sendError(request, "status busy, try again");
    return;
  }
  sendSuccess(request, data);
}

// GET /api/v2/wpu/fault_settings
// Returns the fault settings from the last read (no I2C traffic). Start a read with
// POST /api/v2/wpu/fault_settings/refresh; "state" is "none" until the first read.
static void handleGetWpuFaultSettings(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  if (!isWpuDevice())
  {
    sendFail(request, "connected device is not a heat pump (WPU)");
    return;
  }
  JsonDocument data;
  if (!getWpuFaultSettingsJSON(data.to<JsonObject>()))
  {
    sendError(request, "busy, try again");
    return;
  }
  sendSuccess(request, data);
}

// PUT /api/v2/autotemp/rooms
// Body: {"names":{"A":"Living room","C":"Kitchen"}}: the user given room names (letter -> name, max 23
// characters, a missing or empty letter clears the name). Nothing is written to the Autotemp.
static void handlePutAutotempRooms(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;
  JsonObject body = json.as<JsonObject>();
  if (!body["names"].is<JsonObject>())
  {
    sendFail(request, "missing required field: names (object letter -> name)");
    return;
  }
  autotempConfig.set(body);
  saveAutotempConfigflag = true;
  JsonDocument data;
  autotempConfig.get(data.to<JsonObject>());
  data["result"] = "room names saved";
  sendSuccess(request, data);
  JsonDocument doc;
  if (getAutotempRoomsJSON(doc["autotemprooms"].to<JsonObject>()))
    notifyClients(doc.as<JsonObject>());
}

// GET /api/v2/autotemp/rooms
// Returns the room configuration from the last read (no I2C traffic): which room uses which
// valves on which distributor, and which valves are fitted. Start a read with
// POST /api/v2/autotemp/rooms/refresh; "state" is "none" until the first read.
static void handleGetAutotempRooms(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  if (!isAutotempDevice())
  {
    sendFail(request, "connected device is not an Autotemp");
    return;
  }
  JsonDocument data;
  if (!getAutotempRoomsJSON(data.to<JsonObject>()))
  {
    sendError(request, "busy, try again");
    return;
  }
  sendSuccess(request, data);
}

// GET /api/v2/demandflow/zones
// The twelve zones of a DemandFlow / QualityFlow with their values from the status (no I2C traffic):
// calculated CO2, valve position, flow and RH per zone, the user given zone name, fan and plenum
// values and the unit's status, setting and fault with their texts. Fails on other devices.
static void handleGetDemandFlowZones(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  if (!isDemandFlowDevice())
  {
    sendFail(request, "connected device is not a DemandFlow");
    return;
  }
  JsonDocument data;
  if (!getDemandFlowZonesJSON(data.to<JsonObject>()))
  {
    sendError(request, "busy, try again");
    return;
  }
  sendSuccess(request, data);
}

// PUT /api/v2/demandflow/zones
// Body: {"names":{"1":"Kitchen","4":"Living room"}}: the user given zone names (zone number 1 to 12 or
// letter A to L -> name, max 23 characters, a missing or empty zone clears the name).
static void handlePutDemandFlowZones(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;
  if (!setDemandFlowZoneNames(json.as<JsonObject>()))
  {
    sendFail(request, "missing required field: names (object zone -> name)");
    return;
  }
  JsonDocument data;
  autotempConfig.get(data.to<JsonObject>());
  data["result"] = "zone names saved";
  sendSuccess(request, data);
  JsonDocument doc;
  autotempConfig.get(doc["roomnames"].to<JsonObject>());
  notifyClients(doc.as<JsonObject>());
}

// POST /api/v2/autotemp/rooms/refresh (no body)
// Reads the room configuration from the Autotemp again, in the background (about a second).
// 202 + {"state":"reading"} when started, 409 when a read is already running.
static void handlePostAutotempRoomsRefresh(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  switch (autotempRoomsRefresh())
  {
  case AutotempRoomsStart::not_autotemp:
    sendFail(request, "connected device is not an Autotemp");
    return;
  case AutotempRoomsStart::busy:
    sendFail(request, "a read is already running", 409);
    return;
  case AutotempRoomsStart::started:
    break;
  }
  JsonDocument data;
  data["state"] = "reading";
  sendSuccess(request, data, 202);
}

// POST /api/v2/wpu/fault_settings/refresh (no body)
// Starts reading the fault settings from the heat pump in the background (a few seconds).
// 202 + {"state":"reading"} when started, 409 when a read is already running.
static void handlePostWpuFaultSettingsRefresh(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;
  switch (wpuFaultSettingsRefresh())
  {
  case WpuFaultSettingsStart::not_wpu:
    sendFail(request, "connected device is not a heat pump (WPU)");
    return;
  case WpuFaultSettingsStart::busy:
    sendFail(request, "a read is already running", 409);
    return;
  case WpuFaultSettingsStart::started:
    break;
  }
  JsonDocument data;
  data["state"] = "reading";
  sendSuccess(request, data, 202);
}

// POST /api/v2/wpu/manual_control
// Body: {"index":1,"datatype":1,"value":1,"checked":1}
static void handlePostManualControl(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;

  JsonObject body = json.as<JsonObject>();
  if (body["index"].isNull())
  {
    sendFail(request, "missing required field: index");
    return;
  }

  uint16_t index = body["index"] | 0;
  uint8_t datatype = body["datatype"] | 0;
  uint16_t value = body["value"] | 0;
  uint8_t checked = body["checked"] | 0;

  setSetting4030(index, datatype, value, checked, false);

  JsonDocument data;
  data["result"] = "manual control command sent";
  data["index"] = index;
  data["datatype"] = datatype;
  data["value"] = value;
  data["checked"] = checked;
  sendSuccess(request, data);
}

#ifdef SIM_DEVICE
// GET /api/v2/simulation
static void handleGetSimulation(AsyncWebServerRequest *request)
{
  if (!checkRestAuth(request))
    return;

  JsonDocument data;
  JsonObject obj = data["simulation"].to<JsonObject>();
  obj["enabled"] = systemConfig.sim_active;
  obj["active"] = simulatedDevice.active();
  if (simulatedDevice.active())
  {
    obj["profile"] = simulatedDevice.profileIndex();
    obj["profile_name"] = simulatedDevice.profileName();
    obj["scenario"] = simulatedDevice.scenarioName();
    obj["seed"] = simulatedDevice.seed();
    obj["fan_setpoint"] = static_cast<int>(simulatedDevice.fanSetpointPct() + 0.5f);
    obj["fan_actual"] = static_cast<int>(simulatedDevice.fanActualPct() + 0.5f);
    obj["uptime_ms"] = simulatedDevice.uptimeMs(millis());
  }
  else
  {
    obj["profile"] = systemConfig.sim_profile;
    obj["profile_name"] = SimulatedDevice::profileNameAt(systemConfig.sim_profile) ? SimulatedDevice::profileNameAt(systemConfig.sim_profile) : "";
    obj["scenario"] = SimulatedDevice::scenarioNameAt(systemConfig.sim_scenario) ? SimulatedDevice::scenarioNameAt(systemConfig.sim_scenario) : "";
    obj["seed"] = systemConfig.sim_seed;
  }
  obj["reboot_required"] = ((systemConfig.sim_active == 1) != simulatedDevice.active()) ||
                           (simulatedDevice.active() && (simulatedDevice.profileIndex() != systemConfig.sim_profile ||
                                                         simulatedDevice.seed() != systemConfig.sim_seed));
  JsonArray profiles = obj["available_profiles"].to<JsonArray>();
  for (uint8_t i = 0; i < SimulatedDevice::profileCount(); i++)
    profiles.add(SimulatedDevice::profileNameAt(i));
  JsonArray scenarios = obj["available_scenarios"].to<JsonArray>();
  for (uint8_t i = 0; i < SIM_SCENARIO_COUNT; i++)
    scenarios.add(SimulatedDevice::scenarioNameAt(i));
  sendSuccess(request, data);
}

// POST /api/v2/simulation
// Body: {"enable":true,"profile":"CVE-Silent" or 0,"seed":12345,"scenario":"normal" or 0}
// Scenario changes apply live; enable/profile/seed take effect after reboot.
static void handlePostSimulation(AsyncWebServerRequest *request, JsonVariant &json)
{
  if (!checkRestAuth(request))
    return;

  JsonObject body = json.as<JsonObject>();
  bool changed = false;

  if (!body["enable"].isNull())
  {
    const bool enable = body["enable"];
    if (enable && systemConfig.itho_rf_standalone == 1)
    {
      sendFail(request, "simulation not available in RF standalone mode");
      return;
    }
    if (systemConfig.sim_active != (enable ? 1 : 0))
    {
      systemConfig.sim_active = enable ? 1 : 0;
      changed = true;
    }
  }
  if (!body["profile"].isNull())
  {
    int idx;
    if (body["profile"].is<const char *>())
      idx = SimulatedDevice::profileIndexFromName(body["profile"]);
    else
      idx = body["profile"].as<int>();
    if (idx < 0 || idx >= SimulatedDevice::profileCount())
    {
      sendFail(request, "invalid profile");
      return;
    }
    if (systemConfig.sim_profile != idx)
    {
      systemConfig.sim_profile = idx;
      changed = true;
    }
  }
  if (!body["seed"].isNull())
  {
    const uint32_t seed = body["seed"];
    if (systemConfig.sim_seed != seed)
    {
      systemConfig.sim_seed = seed;
      changed = true;
    }
  }
  if (!body["scenario"].isNull())
  {
    int sc;
    if (body["scenario"].is<const char *>())
      sc = SimulatedDevice::scenarioFromName(body["scenario"]);
    else
      sc = body["scenario"].as<int>();
    if (sc < 0 || sc >= SIM_SCENARIO_COUNT)
    {
      sendFail(request, "invalid scenario");
      return;
    }
    if (systemConfig.sim_scenario != sc)
    {
      systemConfig.sim_scenario = sc;
      changed = true;
    }
    if (simulatedDevice.active())
      simulatedDevice.setScenario(sc);
  }

  if (changed)
    saveSystemConfigflag = true;

  JsonDocument data;
  data["result"] = changed ? "simulation settings updated" : "no changes";
  data["enabled"] = systemConfig.sim_active;
  data["profile"] = systemConfig.sim_profile;
  data["profile_name"] = SimulatedDevice::profileNameAt(systemConfig.sim_profile) ? SimulatedDevice::profileNameAt(systemConfig.sim_profile) : "";
  data["scenario"] = SimulatedDevice::scenarioNameAt(systemConfig.sim_scenario) ? SimulatedDevice::scenarioNameAt(systemConfig.sim_scenario) : "";
  data["seed"] = systemConfig.sim_seed;
  data["reboot_required"] = ((systemConfig.sim_active == 1) != simulatedDevice.active()) ||
                            (simulatedDevice.active() && (simulatedDevice.profileIndex() != systemConfig.sim_profile ||
                                                          simulatedDevice.seed() != systemConfig.sim_seed));
  sendSuccess(request, data);
}
#endif // SIM_DEVICE

// --- Route registration ---

// CORS preflight handler
static void handleOptions(AsyncWebServerRequest *request)
{
  AsyncWebServerResponse *response = request->beginResponse(204);
  response->addHeader("Access-Control-Allow-Origin", "*");
  response->addHeader("Access-Control-Allow-Methods", "GET, POST, PUT, OPTIONS");
  response->addHeader("Access-Control-Allow-Headers", "Content-Type, Authorization");
  response->addHeader("Access-Control-Max-Age", "86400");
  request->send(response);
}

void registerRestAPIv2Routes(AsyncWebServer &server)
{
  // CORS preflight for all /api/v2/ endpoints
  server.on("/api/v2/speed", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/ithostatus", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/deviceinfo", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/queue", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/lastcmd", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/remotes", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/vremotes", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/rfstatus", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/kwhmeters", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/co2control", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/co2control/measurement", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/humcontrol", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/humcontrol/measurement", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/settings", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/command", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/vremote", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/rfremote/command", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/rfremote/co2", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/rfremote/demand", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/rfremote/setpoint", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/rfremote/config", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/debug", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/wpu/outside_temp", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/wpu/manual_control", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/wpu/faults", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/wpu/fault_settings", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/wpu/fault_settings/refresh", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/autotemp/rooms", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/autotemp/rooms/refresh", HTTP_OPTIONS, handleOptions);
  server.on("/api/v2/demandflow/zones", HTTP_OPTIONS, handleOptions);
#ifdef SIM_DEVICE
  server.on("/api/v2/simulation", HTTP_OPTIONS, handleOptions);
#endif

  // GET endpoints
  server.on("/api/v2/speed", HTTP_GET, handleGetSpeed);
  server.on("/api/v2/ithostatus", HTTP_GET, handleGetStatus);
  server.on("/api/v2/deviceinfo", HTTP_GET, handleGetDevice);
  server.on("/api/v2/ota", HTTP_GET, handleGetOTA);
  server.on("/api/v2/queue", HTTP_GET, handleGetQueue);
  server.on("/api/v2/lastcmd", HTTP_GET, handleGetLastCmd);
  server.on("/api/v2/remotes", HTTP_GET, handleGetRemotes);
  server.on("/api/v2/vremotes", HTTP_GET, handleGetVRemotes);
  server.on("/api/v2/wpu/faults", HTTP_GET, handleGetWpuFaults);
  server.on("/api/v2/wpu/fault_settings", HTTP_GET, handleGetWpuFaultSettings);
  server.on("/api/v2/wpu/fault_settings/refresh", HTTP_POST, handlePostWpuFaultSettingsRefresh);
  server.on("/api/v2/autotemp/rooms", HTTP_GET, handleGetAutotempRooms);
  server.on("/api/v2/autotemp/rooms/refresh", HTTP_POST, handlePostAutotempRoomsRefresh);
  server.on("/api/v2/demandflow/zones", HTTP_GET, handleGetDemandFlowZones);
  server.on("/api/v2/rfstatus", HTTP_GET, handleGetRFStatus);
  server.on("/api/v2/kwhmeters", HTTP_GET, handleGetKwhMeters);
  server.on("/api/v2/co2control", HTTP_GET, handleGetCo2Control);
  server.on("/api/v2/humcontrol", HTTP_GET, handleGetHumControl);
  server.on("/api/v2/settings", HTTP_GET, handleGetSettings);
#ifdef SIM_DEVICE
  server.on("/api/v2/simulation", HTTP_GET, handleGetSimulation);
#endif

  // POST/PUT endpoints use query parameters from the JSON body
  // parsed in the onBody handler (avoids AsyncCallbackJsonWebHandler dependency)
  server.on(
      "/api/v2/command", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostCommand(request, v);
        }
      });

  server.on(
      "/api/v2/vremote", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostVRemote(request, v);
        }
      });

  server.on(
      "/api/v2/rfremote/command", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostRFRemote(request, v);
        }
      });

  server.on(
      "/api/v2/humcontrol/measurement", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostHumMeasurement(request, v);
        }
      });

  server.on(
      "/api/v2/humcontrol", HTTP_PUT,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePutHumControl(request, v);
        }
      });

  server.on(
      "/api/v2/co2control/measurement", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostCo2Measurement(request, v);
        }
      });

  server.on(
      "/api/v2/co2control", HTTP_PUT,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePutCo2Control(request, v);
        }
      });

  server.on(
      "/api/v2/rfremote/co2", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostRFCO2(request, v);
        }
      });

  server.on(
      "/api/v2/rfremote/demand", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostRFDemand(request, v);
        }
      });

  server.on(
      "/api/v2/rfremote/setpoint", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostRFSetpoint(request, v);
        }
      });

  server.on(
      "/api/v2/rfremote/config", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostRFConfig(request, v);
        }
      });

  server.on(
      "/api/v2/ota", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostOTA(request, v);
        }
      });

  server.on(
      "/api/v2/debug", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostDebug(request, v);
        }
      });

  server.on(
      "/api/v2/wpu/outside_temp", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostOutsideTemp(request, v);
        }
      });

  server.on(
      "/api/v2/wpu/manual_control", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostManualControl(request, v);
        }
      });

#ifdef SIM_DEVICE
  server.on(
      "/api/v2/simulation", HTTP_POST,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePostSimulation(request, v);
        }
      });
#endif

  // PUT endpoint
  server.on(
      "/api/v2/autotemp/rooms", HTTP_PUT,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePutAutotempRooms(request, v);
        }
      });

  server.on(
      "/api/v2/demandflow/zones", HTTP_PUT,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePutDemandFlowZones(request, v);
        }
      });

  server.on(
      "/api/v2/settings", HTTP_PUT,
      [](AsyncWebServerRequest *request) {},
      nullptr,
      [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
      {
        if (index + len == total)
        {
          JsonDocument json;
          if (deserializeJson(json, data, len))
          {
            sendFail(request, "invalid JSON body");
            return;
          }
          JsonVariant v = json.as<JsonVariant>();
          handlePutSettings(request, v);
        }
      });
}
