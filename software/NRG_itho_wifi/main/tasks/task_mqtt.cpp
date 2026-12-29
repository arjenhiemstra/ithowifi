#include "tasks/task_mqtt.h"
#include "tasks/boot_phases.h"
#include <StreamUtils.h>
#include <esp_heap_caps.h>
#include <new>
#include "api/MqttAPI.h"
#include "ithodevice/IthoDevice.h"
#include "ithodevice/FilterReset.h"
#include "ithodevice/RFKwhMeters.h"
#include "config/KwhMeterConfig.h"
#include "generic_functions.h"
#include "mqtt_debug.h"

#define TASK_MQTT_PRIO 5

// globals
TaskHandle_t xTaskMQTTHandle = NULL;
uint32_t TaskMQTTHWmark = 0;
PubSubClient mqttClient(networkManager.standardClient);

// locals
StaticTask_t xTaskMQTTBuffer;
StackType_t xTaskMQTTStack[STACK_SIZE_MEDIUM];
bool sendHomeAssistantDiscovery = false;
bool updateIthoMQTT = false;
bool updateMQTTRFStatus = false;
bool updateMQTTKwhMeters = false;
bool updateMQTTRemotesInfo = false;

Ticker TaskMQTTTimeout;

// #include <cmath>

void startTaskMQTT()
{
  xTaskMQTTHandle = xTaskCreateStaticPinnedToCore(
      TaskMQTT,
      "TaskMQTT",
      STACK_SIZE_MEDIUM,
      (void *)1,
      TASK_MQTT_PRIO,
      xTaskMQTTStack,
      &xTaskMQTTBuffer,
      CONFIG_ARDUINO_RUNNING_CORE);
}

void TaskMQTT(void *pvParameters)
{
  configASSERT((uint32_t)pvParameters == 1UL);

  waitPhase(PHASE_CONFIG | PHASE_NET); // mqttClient binds networkManager.standardClient (NET)

  mqttInit();

  esp_task_wdt_add(NULL);

  for (;;)
  {
    yield();
    esp_task_wdt_reset();

    TaskMQTTTimeout.once_ms(TASK_MQTT_TIMEOUT_MS, []()
                            { W_LOG("SYS: warning - Task MQTT timed out!"); });

    execMQTTTasks();

    TaskMQTTHWmark = uxTaskGetStackHighWaterMark(NULL);
    vTaskDelay(25 / portTICK_PERIOD_MS);
  }

  TaskHandle_t xTempTask = xTaskMQTTHandle;
  xTaskMQTTHandle = NULL;
  vTaskDelete(xTempTask);
}

// Publish a JSON document as one message. PubSubClient drops its buffer on a short
// write but leaves the socket open, so the broker would read the following packets
// as payload of this message. On any failure close the socket: the next loop
// reconnects on a clean stream (#415).
// One flash log line per 10 min for failed publishes, a broken socket can fail every message
static bool mqttPublishFailLogDue()
{
  static uint32_t lastLogged = 0;
  const uint32_t now = millis();
  if (lastLogged != 0 && now - lastLogged < 10UL * 60 * 1000)
    return false;
  lastLogged = now;
  return true;
}

bool MQTTPublishJson(const JsonDocument &doc, const char *topic)
{
  const size_t len = measureJson(doc);
  if (!mqttClient.beginPublish(topic, len, true))
  {
    if (mqttClient.connected())
    {
      if (mqttPublishFailLogDue())
        E_LOG("MQTT: publish start failed, closing connection");
      networkManager.standardClient.stop();
    }
    return false;
  }
  const size_t written = serializeJson(doc, mqttClient);
  if (!mqttClient.endPublish() || written != len)
  {
    if (mqttPublishFailLogDue())
      E_LOG("MQTT: publish write failed, closing connection");
    networkManager.standardClient.stop();
    return false;
  }
  return true;
}

// Heat pump fault flags with texts (retained) on <base>/wpufaults, published on change.
// Used by the HA discovery "Fault" and "Current fault" components.
static void mqttPublishWpuFaults()
{
  char topic[160]{};
  snprintf(topic, sizeof(topic), "%s/wpufaults", systemConfig.mqtt_base_topic);

  JsonDocument doc;
  if (getWpuFaultsJSON(doc.to<JsonObject>()))
    MQTTPublishJson(doc, topic);
}

// Result of the last HRU 300 ECO filter reset (retained) on <base>/filterreset
static void mqttPublishFilterReset()
{
  char topic[160]{};
  snprintf(topic, sizeof(topic), "%s/filterreset", systemConfig.mqtt_base_topic);

  JsonDocument doc;
  if (getFilterResetJSON(doc.to<JsonObject>()))
    MQTTPublishJson(doc, topic);
}

void MQTTSendBuffered(const JsonDocument &doc, const char *topic)
{
  MQTTPublishJson(doc, topic);
}

void execMQTTTasks()
{

  if (systemConfig.mqtt_updated)
  {
    systemConfig.mqtt_updated = false;
    setupMQTTClient();
  }
  // handle MQTT:
  if (systemConfig.mqtt_active == 0)
  {
    MQTT_conn_state_new = -5;
  }
  else
  {
    MQTT_conn_state_new = mqttClient.state();
  }
  if (MQTT_conn_state != MQTT_conn_state_new)
  {
    MQTT_conn_state = MQTT_conn_state_new;
    sysStatReq = true;
  }
  mqttDebugService(systemConfig.mqtt_active && mqttClient.connected());
  if (mqttClient.connected())
  {
    if (sendHomeAssistantDiscovery && HADiscConfigLoaded)
    {
      mqttHomeAssistantDiscovery();
    }
    if (updateIthoMQTT)
    {
      updateIthoMQTT = false;
      updateState(ithoCurrentVal);
      mqttPublishLastcmd();
    }
    if (updateMQTTwpuFaults)
    {
      updateMQTTwpuFaults = false;
      mqttPublishWpuFaults();
    }
    if (updateMQTTfilterReset)
    {
      updateMQTTfilterReset = false;
      mqttPublishFilterReset();
    }
    // if (updateMQTTmodeStatus)
    // {
    //   updateMQTTmodeStatus = false;
    //   if (mqttClient.connected())
    //   {
    //     char modestatetopic[140]{};
    //     snprintf(modestatetopic, sizeof(modestatetopic), "%s%s", systemConfig.mqtt_base_topic, "/modestate");
    //     mqttClient.publish(modestatetopic, modestate, true);
    //   }
    // }
    if (updateMQTTihtoStatus)
    {
      updateMQTTihtoStatus = false;

      if (mqttClient.connected())
      {

        if (systemConfig.mqtt_domoticz_active)
        {
          char buffer[512]{};
          auto humstat = 0;
          // Humidity Status
          if (ithoHum < 31)
          {
            humstat = 2;
          }
          else if (ithoHum > 69)
          {
            humstat = 3;
          }
          else if (ithoHum > 34 && ithoHum < 66 && ithoTemp > 21 && ithoTemp < 27)
          {
            humstat = 1;
          }

          char svalue[32]{};
          snprintf(svalue, sizeof(svalue), "%1.1f;%1.1f;%d", ithoTemp, ithoHum, humstat);

          JsonDocument root;
          root["svalue"] = svalue;
          root["nvalue"] = 0;
          root["idx"] = systemConfig.sensor_idx;
          serializeJson(root, buffer);
          mqttClient.publish(systemConfig.mqtt_domoticzin_topic, buffer, true);
        }
        mqttSendStatus();
        mqttSendRemotesInfo();
        mqttPublishLastcmd();
        mqttPublishDeviceInfo();
      }
    }
    if (updateMQTTRFStatus)
    {
      updateMQTTRFStatus = false;
      if (mqttClient.connected())
        mqttSendRFStatus();
    }
    if (updateMQTTKwhMeters)
    {
      updateMQTTKwhMeters = false;
      if (mqttClient.connected())
        mqttSendKwhMeters();
    }
    if (updateMQTTRemotesInfo)
    {
      updateMQTTRemotesInfo = false;
      if (mqttClient.connected())
        mqttSendRemotesInfo();
    }

    // OTA progress republish. The periodic deviceinfo publish only fires on
    // the status tick (~60 s), too slow for HA's update entity progress bar
    // to move. Whenever otaUpdateProgress crosses idle↔active or moves by
    // any percent and at least 1 s has passed, republish so HA sees current
    // in_progress / update_percentage. Idle steady-state is a no-op.
    {
      static int lastPublishedOtaProgress = -1;
      static unsigned long lastOtaPublishMs = 0;
      int p = otaUpdateProgress;
      unsigned long now = millis();
      bool changed = (p != lastPublishedOtaProgress);
      bool transition = ((p >= 0) != (lastPublishedOtaProgress >= 0));
      bool ratedOk = (now - lastOtaPublishMs >= 1000);
      if (changed && (transition || ratedOk))
      {
        mqttPublishDeviceInfo();
        lastPublishedOtaProgress = p;
        lastOtaPublishMs = now;
      }
    }

    mqttClient.loop();
  }
  else
  {
    if (dontReconnectMQTT)
      return;
    if (millis() - lastMQTTReconnectAttempt > MQTT_RECONNECT_INTERVAL_MS)
    {

      lastMQTTReconnectAttempt = millis();
      // Attempt to reconnect
      if (reconnect())
      {
        sendHomeAssistantDiscovery = true;
        lastMQTTReconnectAttempt = 0;
      }
    }
  }
}

void mqttInit()
{
  if (systemConfig.mqtt_active)
  {
    if (!setupMQTTClient())
    {
      E_LOG("API: mqtt connection failed, state %d (4 bad credentials, 5 not authorised, -2 no connection), System config: %d", mqttClient.state(), systemConfig.mqtt_active);
    }
    else
    {
      N_LOG("API: mqtt connected, System config: %d", systemConfig.mqtt_active);
    }
  }
}

void mqttSendStatus()
{

  char ihtostatustopic[140]{};
  snprintf(ihtostatustopic, sizeof(ihtostatustopic), "%s%s", systemConfig.mqtt_base_topic, "/ithostatus");

  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();
  getIthoStatusJSON(root);

  if (!MQTTPublishJson(doc, ihtostatustopic))
    D_LOG("API: Failed to send payload (itho status)"); // MQTTPublishJson already logged the cause
  if (doc.overflowed())
  {
    E_LOG("API: JsonDocument overflowed (itho status)");
  }
}

// One retained topic per configured meter: <base>/kwhmeter/77_FC_4D, after every poll reply.
void mqttSendKwhMeters()
{
  if (systemConfig.itho_rf_kwh != 1)
    return;
  for (int i = 0; i < rfkwh::MAX_METERS; i++)
  {
    JsonDocument doc;
    char topicId[12];
    if (xSemaphoreTake(rfStatusMutex, pdMS_TO_TICKS(100)) != pdTRUE)
      return;
    const rfkwh::Meter &m = rfKwhMeters.at(i);
    const bool used = m.used && kwhMeterConfig.find(m.id) >= 0;
    if (used)
    {
      rfkwh::formatTopicId(m.id, topicId, sizeof(topicId));
      getRFKwhMeterJSON(m, doc.to<JsonObject>());
    }
    xSemaphoreGive(rfStatusMutex);
    if (!used)
      continue;
    char topic[180];
    snprintf(topic, sizeof(topic), "%s/kwhmeter/%s", systemConfig.mqtt_base_topic, topicId);
    MQTTPublishJson(doc, topic);
  }
}

void mqttSendRFStatus()
{
  for (int i = 0; i < MAX_RF_STATUS_SOURCES; i++)
  {
    if (!rfStatusSources[i].active || !rfStatusSources[i].tracked)
      continue;

    const char *srcName = rfStatusSources[i].name[0] != '\0'
                              ? rfStatusSources[i].name
                              : nullptr;

    char defaultName[12];
    if (!srcName)
    {
      snprintf(defaultName, sizeof(defaultName), "%02X_%02X_%02X",
               rfStatusSources[i].id[0], rfStatusSources[i].id[1], rfStatusSources[i].id[2]);
      srcName = defaultName;
    }

    if (!rfStatusSources[i].measurements31DA.empty())
    {
      char topic[180];
      snprintf(topic, sizeof(topic), "%s/rfstatus/%s/31DA", systemConfig.mqtt_base_topic, srcName);

      JsonDocument doc;
      JsonObject root = doc.to<JsonObject>();
      // Lock only while reading the vector into the doc; the doc keeps static
      // string pointers + copied values, so publish can happen unlocked.
      if (xSemaphoreTake(rfStatusMutex, pdMS_TO_TICKS(100)) == pdTRUE)
      {
        root["zone"] = rfStatusSources[i].zoneMeasurements31DA; // DuoZone: one 31DA per zone (#383)
        for (const auto &m : rfStatusSources[i].measurements31DA)
        {
          if (m.type == ithoDeviceMeasurements::is_int)
            root[m.name] = m.value.intval;
          else if (m.type == ithoDeviceMeasurements::is_float)
            root[m.name] = round(m.value.floatval, 2);
          else if (m.type == ithoDeviceMeasurements::is_string)
            root[m.name] = m.value.stringval;
        }
        xSemaphoreGive(rfStatusMutex);
      }
      MQTTPublishJson(doc, topic);
    }

    if (!rfStatusSources[i].measurements31D9.empty())
    {
      char topic[180];
      snprintf(topic, sizeof(topic), "%s/rfstatus/%s/31D9", systemConfig.mqtt_base_topic, srcName);

      JsonDocument doc;
      JsonObject root = doc.to<JsonObject>();
      if (xSemaphoreTake(rfStatusMutex, pdMS_TO_TICKS(100)) == pdTRUE)
      {
        root["zone"] = rfStatusSources[i].zoneMeasurements31D9; // DuoZone: same zone id as in the 31DA message (#383)
        for (const auto &m : rfStatusSources[i].measurements31D9)
        {
          if (m.type == ithoDeviceMeasurements::is_int)
            root[m.name] = m.value.intval;
          else if (m.type == ithoDeviceMeasurements::is_float)
            root[m.name] = round(m.value.floatval, 2);
          else if (m.type == ithoDeviceMeasurements::is_string)
            root[m.name] = m.value.stringval;
        }
        xSemaphoreGive(rfStatusMutex);
      }
      MQTTPublishJson(doc, topic);
    }

    if (!rfStatusSources[i].measurements10D0.empty())
    {
      char topic[180];
      snprintf(topic, sizeof(topic), "%s/rfstatus/%s/10D0", systemConfig.mqtt_base_topic, srcName);

      JsonDocument doc;
      JsonObject root = doc.to<JsonObject>();
      if (xSemaphoreTake(rfStatusMutex, pdMS_TO_TICKS(100)) == pdTRUE)
      {
        for (const auto &m : rfStatusSources[i].measurements10D0)
        {
          if (m.type == ithoDeviceMeasurements::is_int)
            root[m.name] = m.value.intval;
          else if (m.type == ithoDeviceMeasurements::is_float)
            root[m.name] = round(m.value.floatval, 2);
          else if (m.type == ithoDeviceMeasurements::is_string)
            root[m.name] = m.value.stringval;
        }
        xSemaphoreGive(rfStatusMutex);
      }
      MQTTPublishJson(doc, topic);
    }
  }
}

void mqttSendRemotesInfo()
{
  char remotesinfotopic[140]{};
  snprintf(remotesinfotopic, sizeof(remotesinfotopic), "%s%s", systemConfig.mqtt_base_topic, "/remotesinfo");

  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();

  getRemotesInfoJSON(root);

  if (doc.overflowed())
    E_LOG("API: mqttSendRemotesInfo overflowed!");

  MQTTSendBuffered(doc, remotesinfotopic);
}

void mqttPublishLastcmd()
{
  char lastcmdtopic[140]{};
  snprintf(lastcmdtopic, sizeof(lastcmdtopic), "%s%s", systemConfig.mqtt_base_topic, "/lastcmd");
  JsonDocument doc;

  JsonObject root = doc.to<JsonObject>();

  getLastCMDinfoJSON(root);

  if (doc.overflowed())
    E_LOG("API: mqttSendRemotesInfo overflowed!");

  MQTTSendBuffered(doc, lastcmdtopic);
}

void mqttPublishDeviceInfo()
{
  char deviceinfotopic[140]{};
  snprintf(deviceinfotopic, sizeof(deviceinfotopic), "%s%s", systemConfig.mqtt_base_topic, "/deviceinfo");
  JsonDocument doc;

  JsonObject root = doc.to<JsonObject>();

  getDeviceInfoJSON(root);

  if (doc.overflowed())
    E_LOG("API: mqttSendRemotesInfo overflowed!");

  MQTTSendBuffered(doc, deviceinfotopic);
}

void updateState(uint16_t newState)
{

  // systemConfig.itho_fallback = newState; FIXME: no idea why this is in here

  if (mqttClient.connected())
  {
    char buffer[512]{};

    if (systemConfig.mqtt_domoticz_active)
    {
      int nvalue = 1;
      float state = 0.0;
      if (newState > 0.5)
      {
        state = (newState / 2.55) + 0.5;
      }
      else
      {
        state = 0.0;
        nvalue = 0;
      }
      newState = uint16_t(state);
      char buf[10]{};
      snprintf(buf, sizeof(buf), "%d", newState);

      JsonDocument root;
      root["command"] = "switchlight";
      root["idx"] = systemConfig.mqtt_idx;
      root["nvalue"] = nvalue;
      root["switchcmd"] = "Set Level";
      root["level"] = buf;
      serializeJson(root, buffer);
      mqttClient.publish(systemConfig.mqtt_domoticzin_topic, buffer, true);
    }

    snprintf(buffer, sizeof(buffer), "%d", newState);
    const std::string topic = std::string(systemConfig.mqtt_base_topic) + "/state";
    mqttClient.publish(topic.c_str(), buffer, true);
  }
}

void mqttHomeAssistantDiscovery()
{
  if (!systemConfig.mqtt_active || !mqttClient.connected() || !systemConfig.mqtt_ha_active)
    return;
  if (!ithoStatusReady())
    return;

  // Pre-flight gate: skip if conditions clearly can't support the build.
  // Total free guards against an exhausted heap; largest contiguous block
  // guards against fragmentation that lets total free look fine while no
  // single allocation can land. Thresholds are loose on purpose — the real
  // safety net is the try/catch around the build below, which catches the
  // case where fragmentation tips us over mid-run. A healthy CVE-Silent
  // sits around 80 KB usable free / 43 KB largest block in steady state, so the
  // floor must stay well under that to avoid locking out healthy devices.
  // Clear the trigger flag here too so a persistently low-heap device
  // doesn't spam the log on every TaskMQTT iteration.
  size_t largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  size_t totalFree = heap_caps_get_free_size(MALLOC_CAP_8BIT);
  if (totalFree < 30000 || largestBlock < 20000)
  {
    W_LOG("HAD: skipping HA Discovery, heap too tight (largest block %lu, total free %lu)",
          (unsigned long)largestBlock, (unsigned long)totalFree);
    sendHomeAssistantDiscovery = false;
    return;
  }

  sendHomeAssistantDiscovery = false;
  N_LOG("HAD: publishing HA Discovery");

  // Defense in depth: if the build or publish still hits std::bad_alloc
  // (fragmentation during the run, not visible at the gate above), log and
  // bail instead of taking the whole device down via std::terminate.
  try
  {
    JsonDocument configDoc;
    JsonObject configObj = configDoc.to<JsonObject>();

    haDiscConfig.get(configObj);

    JsonDocument outputDoc;
    JsonObject outputObj = outputDoc.to<JsonObject>();

    generateHADiscoveryJson(configObj, outputObj);

    // config doc is no longer needed, manually clear memory before next step
    configDoc.clear();

    char devicetopic[160]{};

    snprintf(devicetopic, sizeof(devicetopic), "%s%s%s%s", systemConfig.mqtt_ha_topic, "/device/", hostName(), "/config");

    if (outputDoc.overflowed())
      E_LOG("HAD: generateHADiscoveryJson overflowed!");

    // First publish empty payload to remove all previously discovered entities
    mqttClient.publish(devicetopic, "", true);

    // Firmware up to 2.8.0 used one discovery topic per entity; clear those retained configs
    static const char *const legacyTopics[] = {"/fan/%s/config", "/sensor/%s/temp/config", "/sensor/%s/hum/config"};
    for (const char *fmt : legacyTopics)
    {
      char path[100]{};
      char legacytopic[240]{};
      snprintf(path, sizeof(path), fmt, hostName());
      snprintf(legacytopic, sizeof(legacytopic), "%s%s", systemConfig.mqtt_ha_topic, path);
      mqttClient.publish(legacytopic, "", true);
    }

    MQTTSendBuffered(outputDoc, devicetopic);
  }
  catch (const std::bad_alloc &e)
  {
    E_LOG("HAD: out of memory during HA Discovery (largest free block now %lu), skipping",
          (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  }
}

// Settings the current MQTT session was set up with. PubSubClient::connect() is a no-op
// while connected, so a changed server, port, login or topic needs a disconnect first.
static uint32_t mqttSessionSettings = 0;
static char mqttSessionLwt[140]{};

static uint32_t mqttSettingsHash()
{
  uint32_t h = 2166136261u; // FNV-1a
  auto add = [&h](const char *s)
  {
    for (; *s; s++)
    {
      h ^= (uint8_t)*s;
      h *= 16777619u;
    }
    h ^= 0xFF; // field separator
    h *= 16777619u;
  };
  char port[8];
  snprintf(port, sizeof(port), "%d", systemConfig.mqtt_port);
  add(systemConfig.mqtt_serverName);
  add(port);
  add(systemConfig.mqtt_username);
  add(systemConfig.mqtt_password);
  add(systemConfig.mqtt_base_topic);
  add(systemConfig.mqtt_domoticz_active ? systemConfig.mqtt_domoticzout_topic : "");
  return h;
}

bool setupMQTTClient()
{
  char cmdtopic[140]{};
  char lwttopic[140]{};
  snprintf(cmdtopic, sizeof(cmdtopic), "%s%s", systemConfig.mqtt_base_topic, "/cmd");
  snprintf(lwttopic, sizeof(lwttopic), "%s%s", systemConfig.mqtt_base_topic, "/lwt");

  if (systemConfig.mqtt_active)
  {
    if (strcmp(systemConfig.mqtt_serverName, "") != 0)
    {
      int connectResult;
      const uint32_t settings = mqttSettingsHash();
      const bool changed = mqttClient.connected() && settings != mqttSessionSettings;
      if (changed)
      {
        N_LOG("API: mqtt settings changed, reconnecting");
        mqttClient.publish(mqttSessionLwt, "offline", true);
        mqttClient.disconnect();
      }

      mqttClient.setServer(systemConfig.mqtt_serverName, systemConfig.mqtt_port);
      mqttClient.setCallback(mqttCallback);
      mqttClient.setBufferSize(MQTT_BUFFER_SIZE);

      if (strcmp(systemConfig.mqtt_username, "") == 0)
      {
        connectResult = mqttClient.connect(hostName(), lwttopic, 0, true, "offline");
      }
      else
      {
        connectResult = mqttClient.connect(hostName(), systemConfig.mqtt_username, systemConfig.mqtt_password, lwttopic, 0, true, "offline");
      }

      if (!connectResult)
      {
        return false;
      }

      if (mqttClient.connected())
      {
        mqttClient.subscribe(cmdtopic);
        if (systemConfig.mqtt_domoticz_active)
        {
          mqttClient.subscribe(systemConfig.mqtt_domoticzout_topic);
        }
        mqttClient.publish(lwttopic, "online", true);
        mqttSessionSettings = settings;
        strlcpy(mqttSessionLwt, lwttopic, sizeof(mqttSessionLwt));
        if (changed)
          sendHomeAssistantDiscovery = true; // possibly a new broker or base topic
        if (isWpuDevice())
          updateMQTTwpuFaults = true; // (re)publish the heat pump faults after every connect

        return true;
      }
    }
  }
  else
  {
    mqttClient.publish(lwttopic, "offline", true); // set to offline in case of graceful shutdown
    mqttClient.disconnect();
  }
  return false;
}

bool reconnect()
{
  setupMQTTClient();
  return mqttClient.connected();
}
