

#include "tasks/task_syscontrol.h"
#include "tasks/boot_phases.h"
#include "../sys_log.h"
#include "generic_functions.h"
#include "ithodevice/RFKwhMeters.h"
#include "ithodevice/Co2Control.h"
#include "ithodevice/HumControl.h"
#include "ithodevice/FilterReset.h"
#include <esp_heap_caps.h>
#include "simulation/SimulatedDevice.h"

#define TASK_SYS_CONTROL_PRIO 6
// globals
uint32_t TaskSysControlHWmark = 0;
bool runscan = false;
bool saveSystemConfigflag = false;
bool saveLogConfigflag = false;
bool saveWifiConfigflag = false;
bool saveHADiscConfigflag = false;
bool resetWifiConfigflag = false;
bool resetSystemConfigflag = false;
bool resetHADiscConfigflag = false;
bool clearQueue = false;
bool shouldReboot = false;
bool restest = false;
bool i2c_safe_guard_log = true;
unsigned long getFWupdateInfo = 0;
struct firmwareinfo firmwareInfo;

#define FW_CHECK_INTERVAL_MS (24UL * 60 * 60 * 1000)
#define FW_CHECK_RETRY_MS (10UL * 60 * 1000)
// Estimate: the TLS handshake takes ~40-45 KB (two 16.7 KB record buffers), keep room for the web server.
// Byte-addressable heap only: ESP.getFreeHeap() also counts ~60 KB of IRAM that malloc cannot use.
#define FW_CHECK_MIN_FREE_HEAP 45000
#define FW_CHECK_MIN_HEAP_BLOCK 17000

// locals
StaticTask_t xTaskSysControlBuffer;
StackType_t xTaskSysControlStack[STACK_SIZE_MEDIUM];
TaskHandle_t xTaskSysControlHandle = NULL;

Ticker scan;

unsigned long lastWIFIReconnectAttempt = 0;
unsigned long wifiLedUpdate = 0;
unsigned long SHT3x_readout = 0;
unsigned long query2401tim = 0;
unsigned long query4210tim = 0;
unsigned long mqttUpdatetim = 0;
unsigned long lastVersionCheck = 0;
unsigned long lastIthoStatusFormatCheck = 0;
bool ithoStatusFormatRetryLogged = false;

void startTaskSysControl()
{
  xTaskSysControlHandle = xTaskCreateStaticPinnedToCore(
      TaskSysControl,
      "TaskSysControl",
      STACK_SIZE_MEDIUM,
      (void *)1,
      TASK_SYS_CONTROL_PRIO,
      xTaskSysControlStack,
      &xTaskSysControlBuffer,
      CONFIG_ARDUINO_RUNNING_CORE);
}

void TaskSysControl(void *pvParameters)
{
  configASSERT((uint32_t)pvParameters == 1UL);
  Ticker TaskTimeout;
  Ticker queueUpdater;

  waitPhase(PHASE_CONFIG); // needs systemConfig/wifiConfig/logConfig loaded

  networkManager.initialize();

  delay(2000);
  wifiInit();
  delay(2000);

  setPhase(PHASE_NET); // networkManager + WiFi are up (MQTT/Web depend on this)

  syslog.appName(logConfig.logref);
  syslog.deviceHostname(hostName());
  syslog.server(logConfig.logserver, logConfig.logport);
  syslog.defaultPriority(LOG_KERN);

  // config is loaded before this task starts (TaskConfigAndLog), so the
  // simulated device can take over the I2C transport before any device I/O
#ifdef SIM_DEVICE
  if (systemConfig.sim_active == 1 && systemConfig.itho_rf_standalone != 1)
  {
    simulatedDevice.begin(systemConfig.sim_profile, systemConfig.sim_seed, systemConfig.sim_scenario, millis());
    N_LOG("SIM: device simulation active - profile:%s scenario:%s seed:%lu",
          simulatedDevice.profileName(), simulatedDevice.scenarioName(),
          static_cast<unsigned long>(simulatedDevice.seed()));
  }
#endif

  init_vRemote();

  initSensor();

  esp_task_wdt_add(NULL);

  queueUpdater.attach_ms(QUEUE_UPDATE_MS, updateQueue);

  for (;;)
  {
    yield();
    esp_task_wdt_reset();

    TaskTimeout.once_ms(TASK_SYSCONTROL_TIMEOUT_MS, []()
                        { W_LOG("SYS: warning - Task SysControl timed out!"); });

    execSystemControlTasks();

    if (shouldReboot)
    {
      TaskTimeout.detach();
      N_LOG("SYS: reboot requested");
      delay(1000);
      ACTIVE_FS.end();
      esp_restart();
    }

    TaskSysControlHWmark = uxTaskGetStackHighWaterMark(NULL);
    vTaskDelay(25 / portTICK_PERIOD_MS);
  }

  // else delete task
  vTaskDelete(NULL);
}

void execSystemControlTasks()
{
  if (otaUpdateRequested)
  {
    otaUpdateRequested = false;
    if (otaUpdateURL[0] != '\0')
      performOTAUpdateFromURL(otaUpdateURL);
    else
      performOTAUpdate(otaUpdateBeta);
  }

  i2cManager.processQueue();

  if (systemConfig.itho_rf_standalone == 1)
  {
    // RF standalone mode: skip I2C, mark init done
    if (!i2c_init_functions_done)
    {
      i2c_init_functions_done = true;
      ithoInitResult = 2; // 2 = RF standalone (not I2C), avoids low-power TX path
      I_LOG("SYS: RF standalone mode - I2C disabled");
      sendHomeAssistantDiscovery = true;
    }
  }

  // RF CO2 control mode can poll the status on the user's selected RFT CO2
  // send remote. Runs independently of standalone: with its status request on
  // it replaces the general poll below; in I2C + RF CO2 mode it adds an RF
  // poll on top of the I2C status traffic.
  bool rfco2ModeActive = (systemConfig.itho_control_interface == 1
                          && systemConfig.rfInitOK
                          && rfco2RemoteValid(systemConfig.itho_rf_co2_remote_idx));
  // Only skip the general poll when the CO2 poll runs: 31D9 (speed status,
  // fault, filter) only comes as a reply to a status request
  const bool rfco2Polls = rfco2ModeActive && systemConfig.itho_rf_co2_status_req == 1;
  if (rfco2ModeActive)
  {
    const uint8_t idx = systemConfig.itho_rf_co2_remote_idx;

    static unsigned long rfco2StatusReqTim = 0;
    if (systemConfig.itho_rf_co2_status_req == 1
        && systemConfig.itho_updatefreq > 0
        && millis() - rfco2StatusReqTim >= systemConfig.itho_updatefreq * 1000UL)
    {
      rfco2StatusReqTim = millis();
      sendRFStatusRequest(idx);
    }

    static unsigned long rfco2KeepaliveTim = 0;
    if ((systemConfig.itho_rf_co2_keepalive_demand == 1 || systemConfig.itho_rf_co2_keepalive_co2 == 1)
        && systemConfig.itho_rf_co2_keepalive_freq > 0
        && millis() - rfco2KeepaliveTim >= systemConfig.itho_rf_co2_keepalive_freq * 1000UL)
    {
      rfco2KeepaliveTim = millis();
      if (systemConfig.itho_rf_co2_keepalive_demand == 1)
      {
        // Last-known demand if we have one, otherwise the user-configured
        // fallback. ithoFanDemand stays at 0 until something has actually
        // sent a demand value during this boot.
        uint8_t v = ithoFanDemand > 0 ? ithoFanDemand : systemConfig.itho_rf_co2_default_demand;
        ithoSendRFDemand(idx, v, 0, cmdOrigin::KEEPALIVE);
      }
      if (systemConfig.itho_rf_co2_keepalive_co2 == 1)
      {
        uint16_t v = ithoLastSentCO2level > 0 ? ithoLastSentCO2level : systemConfig.itho_rf_co2_default_co2;
        ithoSendRFCO2(idx, v, cmdOrigin::KEEPALIVE);
      }
    }
  }
  if (!rfco2Polls)
  {
    // General RF status-request poll. Runs when the user explicitly enables the
    // dedicated toggle, OR implicitly in RF standalone mode (RF-only device must
    // actively pull 31DA + 31D9 from the Itho). Unlike the RF CO2 poll above it
    // is type-agnostic: any bi-directional SEND remote works, so an RFT Spider
    // (or any two-way remote a CO2 remote can't cover) can drive it. When the
    // toggle is on it uses the user-selected remote; standalone mode falls back
    // to the first bi-directional send remote. Skipped silently when disabled,
    // no qualifying remote is joined/selected, or the update frequency is 0.
    static unsigned long rfStatusReqTim = 0;
    if ((systemConfig.itho_rf_status_poll == 1 || systemConfig.itho_rf_standalone == 1)
        && systemConfig.rfInitOK
        && systemConfig.itho_updatefreq > 0
        && millis() - rfStatusReqTim >= systemConfig.itho_updatefreq * 1000UL)
    {
      rfStatusReqTim = millis();
      int idx = -1;
      if (systemConfig.itho_rf_status_poll == 1 && statusPollRemoteValid(systemConfig.itho_rf_status_poll_idx))
        idx = systemConfig.itho_rf_status_poll_idx;
      else if (systemConfig.itho_rf_standalone == 1)
        idx = findFirstBidirectionalSendRemote();
      if (idx >= 0)
        sendRFStatusRequest(static_cast<uint8_t>(idx));
    }
    pollRFKwhMeters();
  }

  // RF filter status of the monitored fans: 2 minutes after boot, then every interval (hours).
  // Until a monitored fan has been heard the first request is tried again every 2 minutes.
  if (systemConfig.itho_rf_filter_poll > 0 && systemConfig.rfInitOK)
  {
    static unsigned long lastFilterReq = 0;
    static bool filterAsked = false;
    const unsigned long now = millis();
    const unsigned long wait = filterAsked ? systemConfig.itho_rf_filter_poll * 3600000UL : 120000UL;
    if (now - lastFilterReq >= wait)
    {
      lastFilterReq = now;
      if (requestRFFilterStatus(systemConfig.itho_rf_filter_poll_idx) > 0)
        filterAsked = true;
    }
  }

  humControlLoop(); // first: a boost that starts is picked up by the CO2 control in the same pass
  co2ControlLoop();

  if (systemConfig.itho_rf_standalone != 1)
  {
    if (!i2c_init_functions_done)
    {
      initI2cFunctions();
      if (i2c_init_functions_done)
      {
        // Reset timers so normal intervals start from init completion
        query4210tim = millis();
        query2401tim = millis();
      }
    }
    // request itho counter status every systemConfig.itho_counter_updatefreq sec.
    else if (millis() - query4210tim >= systemConfig.itho_counter_updatefreq * 1000UL)
    {
      query4210tim = millis();
      if (systemConfig.itho_4210 == 1)
      {
        i2cQueueAddCmd([]()
                          { sendQueryCounters(false); });
        i2cQueueAddCmd([]()
                          { updateMQTTihtoStatus = true; });
      }
    }
    // request itho status every systemConfig.itho_updatefreq sec.
    else if (millis() - query2401tim >= systemConfig.itho_updatefreq * 1000UL)
    {
      query2401tim = millis();
      bool _updateMQTT = false;
      if (systemConfig.itho_2401 == 1)
      {
        _updateMQTT = true;
        i2cQueueAddCmd([]()
                          { sendQueryStatus(false); });
        // Heat pump only: also read the active/reported fault flags (0x4220).
        // Never true for other devices, see wpuFaultsPollEnabled().
        if (wpuFaultsPollEnabled())
          i2cQueueAddCmd([]()
                            { sendQueryWpuFaults(); });
      }
      if (systemConfig.itho_31da == 1)
      {
        _updateMQTT = true;
        i2cQueueAddCmd([]()
                          { sendQuery31DA(false); });
      }
      if (systemConfig.itho_31d9 == 1)
      {
        _updateMQTT = true;
        i2cQueueAddCmd([]()
                          { sendQuery31D9(false); });
      }
      if (_updateMQTT)
      {
        i2cQueueAddCmd([]()
                          { updateMQTTihtoStatus = true; });
      }
    }

    filterResetLoop();

    if (systemConfig.itho_sendjoin > 0 && !joinSend && ithoInitResult == 1)
    {
      joinSend = true;
      const uint8_t joinIdx = systemConfig.itho_sendjoin_idx < systemConfig.itho_numvrem ? systemConfig.itho_sendjoin_idx : 0;
      i2cQueueAddCmd([joinIdx]()
                        { sendRemoteCmd(joinIdx, IthoJoin); });

      I_LOG("I2C init: Virtual remote %d join command send", joinIdx);

      if (systemConfig.itho_sendjoin == 1)
      {
        systemConfig.itho_sendjoin = 0;
        saveSystemConfig("flash");
      }
    }

    // Itho queue (I2C PWM control)
    if (clearQueue)
    {
      clearQueue = false;
      ithoQueue.clearQueue();
    }
    if (ithoQueue.ithoSpeedUpdated)
    {
      ithoQueue.ithoSpeedUpdated = false;
      uint16_t speed = ithoQueue.get_itho_speed();
      char buf[32]{};
      snprintf(buf, sizeof(buf), "speed:%d", speed);

      if (writeIthoVal(speed, &ithoCurrentVal, &updateIthoMQTT))
      {
        if (strcmp(lastCmd.source, "") == 0)
          logLastCommand(buf, "ithoQueue");
        sysStatReq = true;
      }
      else
      {
        logLastCommand(buf, "ithoQueue_error");
      }
    }
  }
  // System control tasks

  if (wifiModeAP)
  {
    if (wifiConfig.aptimeout > 0 && wifiConfig.aptimeout < 255)
    {
      if (millis() - APmodeTimeout > (wifiConfig.aptimeout * 60 * 1000))
      {
        if (!wifiSTAconnected) // reset timout
          APmodeTimeout = millis();
        else // disable AP after wifiConfig.aptimeout min
          WiFi.enableAP(false);
      }
    }
    dnsServer.processNextRequest();
    if (!wifiSTAconnected && !wifiSTAconnecting)
    {
      if (millis() - wifiLedUpdate >= 500)
      {
        wifiLedUpdate = millis();
        if (digitalRead(hardwareManager.wifi_led_pin) == LOW)
        {
          digitalWrite(hardwareManager.wifi_led_pin, HIGH);
        }
        else
        {
          digitalWrite(hardwareManager.wifi_led_pin, LOW);
        }
      }
    }
  }
  if (WiFi.status() != WL_CONNECTED && wifiSTAshouldConnect && !wifiSTAconnecting)
  {
    if (digitalRead(hardwareManager.wifi_led_pin) == LOW)
    {
      digitalWrite(hardwareManager.wifi_led_pin, HIGH);
    }
    if (millis() - lastWIFIReconnectAttempt > WIFI_RECONNECT_INTERVAL_MS)
    {
      I_LOG("NET: attempt to reconnect WiFi");
      lastWIFIReconnectAttempt = millis();
      // Attempt to reconnect, the result is picked up below. Not connectWiFiSTA():
      // that waits up to 32 s, and this loop also runs the I2C queue and the fan speed updates.
      startWiFiReconnect();
    }
  }
  switch (pollWiFiReconnect())
  {
  case WiFiReconnectState::CONNECTED:
    I_LOG("NET: WiFi reconnect successful");
    lastWIFIReconnectAttempt = 0;
    break;
  case WiFiReconnectState::FAILED:
    E_LOG("NET: error - WiFi reconnect failed!");
    break;
  default:
    break;
  }
  // led on (LOW) while connected; with wifi_led_off set it goes off that many minutes after connecting
  static unsigned long wifiConnectedSince = 0;
  static bool wifiWasConnected = false;
  if (WiFi.status() == WL_CONNECTED && wifiSTAshouldConnect)
  {
    if (!wifiWasConnected)
    {
      wifiWasConnected = true;
      wifiConnectedSince = millis();
    }
    const bool ledOff = systemConfig.wifi_led_off > 0 && millis() - wifiConnectedSince >= systemConfig.wifi_led_off * 60000UL;
    const int level = ledOff ? HIGH : LOW;
    if (digitalRead(hardwareManager.wifi_led_pin) != level)
    {
      digitalWrite(hardwareManager.wifi_led_pin, level);
    }
  }
  else
  {
    wifiWasConnected = false;
  }
  static unsigned long lastScanPoll = 0;
  if (runscan && !wifiSTAconnecting && millis() - lastScanPoll > 250) // a scan would break off a reconnect that is still running
  {
    lastScanPoll = millis();
    runscan = false;
    scan.once_ms(10, wifiScan);
  }

  // If the status format was not retrieved at boot, or is lost during runtime; resend the query every 60 s until it works.
  // Needs a known device, the query cannot succeed without one (RF standalone, no Itho connected).
  if ((ithoStatus.empty() && systemConfig.itho_2401 == 1) && currentItho_fwversion() > 0 && millis() - lastIthoStatusFormatCheck > 60000)
  {
    lastIthoStatusFormatCheck = millis();
    sendQueryStatusFormat(false);
    if (ithoStatus.size())
    {
      ithoStatusFormatRetryLogged = false;
      N_LOG("I2C: StatusFormat retrieved by retry, items:%lu", static_cast<unsigned long>(ithoStatus.size()));
    }
    else if (!ithoStatusFormatRetryLogged)
    {
      ithoStatusFormatRetryLogged = true;
      E_LOG("I2C: error - StatusFormat empty, retrying every 60 s");
    }
  }

  if (!(currentItho_fwversion() > 0) && millis() - lastVersionCheck > 60000)
  {
    lastVersionCheck = millis();
    i2cQueueAddCmd([]()
                      { sendQueryDevicetype(false); });
  }

  if (ithoInitResult == -1)
  {
    if (millis() - mqttUpdatetim >= systemConfig.itho_updatefreq * 1000UL)
    {
      mqttUpdatetim = millis();
      updateMQTTihtoStatus = true;
    }
  }
  if (systemConfig.syssht30 == 1)
  {
    if (millis() - SHT3x_readout >= systemConfig.itho_updatefreq * 1000UL && (SHT3x_original || SHT3x_alternative))
    {
      SHT3x_readout = millis();

      if (SHT3x_original || SHT3x_alternative)
      {
        i2cQueueAddCmd([]()
                          { updateShtSensor(); });
      }
    }
  }
  if (reset_sht_sensor && (!SHT3x_alternative && !SHT3x_original))
  {
    reset_sht_sensor = false;
    triggerShtSensorReset();
    ithoInitResult = 0;
    ithoInitResultLogEntry = true;
    i2c_init_functions_done = false;
    sysStatReq = true;
    N_LOG("SYS: SHT3x sensor reset: executed");
    jsonSysmessage("i2c_sht_reset", "Done");
  }
  if (WiFi.status() == WL_CONNECTED && systemConfig.fw_check && (millis() - getFWupdateInfo > FW_CHECK_INTERVAL_MS))
  {
    getFWupdateInfo = millis();
    const bool otaBusy = otaUpdateProgress >= 0 && otaUpdateProgress <= 100;
    const size_t freeHeap = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    const size_t maxBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    if (otaBusy || freeHeap < FW_CHECK_MIN_FREE_HEAP || maxBlock < FW_CHECK_MIN_HEAP_BLOCK)
    {
      W_LOG("SYS: firmware check postponed, %s (free:%u block:%u)", otaBusy ? "OTA in progress" : "low memory", freeHeap, maxBlock);
      scheduleFirmwareCheck(FW_CHECK_RETRY_MS);
    }
    else
    {
      checkFirmwareUpdate();
    }
  }
}

// Run the firmware check delayMs from now instead of at the next 24 hour interval
void scheduleFirmwareCheck(unsigned long delayMs)
{
  getFWupdateInfo = millis() - FW_CHECK_INTERVAL_MS + delayMs;
}

void updateQueue()
{
  ithoQueue.updateQueue();
}
// Update itho Value
bool writeIthoVal(uint16_t value, volatile uint16_t *ithoCurrentVal, bool *updateIthoMQTT)
{
  if (systemConfig.itho_pwm2i2c != 1)
    return false;
  if (value > 256)
    return false;

  if (*ithoCurrentVal != value)
  {

    i2cQueueAddCmd([value, ithoCurrentVal, updateIthoMQTT]()
                      { IthoPWMcommand(value, ithoCurrentVal, updateIthoMQTT); });

    return true;
  }
  return false;
}

bool ithoI2CCommand(uint8_t remoteIndex, const char *command, cmdOrigin origin, uint16_t duration, const char **failreason)
{
  D_LOG("EXEC VREMOTE BUTTON COMMAND:%s remote:%d", command, remoteIndex);

  bool updateweb = false;
  bool updatefanstatus = false;
  bool known = true;

  if (origin == WEB)
    updateweb = true;

  if (strcmp(command, "timer1") == 0 || strcmp(command, "timer2") == 0 || strcmp(command, "timer3") == 0 || strcmp(command, "timer") == 0)
  {
    uint16_t minutes = ithoTimerDuration(command, duration);
    if (minutes == 0)
    {
      if (failreason != nullptr)
        *failreason = "timer duration must be 1 to 255 minutes";
      return false;
    }
    IthoCommand tcmd = strcmp(command, "timer2") == 0 ? IthoTimer2 : strcmp(command, "timer3") == 0 ? IthoTimer3 : IthoTimer1;
    uint8_t m = (uint8_t)minutes;
    i2cQueueAddCmd([remoteIndex, tcmd, m]()
                   { sendRemoteCmd(remoteIndex, tcmd, m); });
    updatefanstatus = true;
  }
  else if (strcmp(command, "away") == 0)
  {
    i2cQueueAddCmd([remoteIndex]()
                      { sendRemoteCmd(remoteIndex, IthoAway); });
    updatefanstatus = true;
  }
  else if (strcmp(command, "low") == 0)
  {
    i2cQueueAddCmd([remoteIndex]()
                      { sendRemoteCmd(remoteIndex, IthoLow); });
    updatefanstatus = true;
  }
  else if (strcmp(command, "medium") == 0)
  {
    i2cQueueAddCmd([remoteIndex]()
                      { sendRemoteCmd(remoteIndex, IthoMedium); });
    updatefanstatus = true;
  }
  else if (strcmp(command, "high") == 0)
  {
    i2cQueueAddCmd([remoteIndex]()
                      { sendRemoteCmd(remoteIndex, IthoHigh); });
    updatefanstatus = true;
  }
  else if (strcmp(command, "cook30") == 0)
  {
    i2cQueueAddCmd([remoteIndex]()
                      { sendRemoteCmd(remoteIndex, IthoCook30); });
    updatefanstatus = true;
  }
  else if (strcmp(command, "cook60") == 0)
  {
    i2cQueueAddCmd([remoteIndex]()
                      { sendRemoteCmd(remoteIndex, IthoCook60); });
    updatefanstatus = true;
  }
  else if (strcmp(command, "auto") == 0)
  {
    i2cQueueAddCmd([remoteIndex]()
                      { sendRemoteCmd(remoteIndex, IthoAuto); });
    updatefanstatus = true;
  }
  else if (strcmp(command, "autonight") == 0)
  {
    i2cQueueAddCmd([remoteIndex]()
                      { sendRemoteCmd(remoteIndex, IthoAutoNight); });
    updatefanstatus = true;
  }
  else if (strcmp(command, "join") == 0)
  {
    i2cQueueAddCmd([remoteIndex]()
                      { sendRemoteCmd(remoteIndex, IthoJoin); });
    updatefanstatus = true;
  }
  else if (strcmp(command, "leave") == 0)
  {
    i2cQueueAddCmd([remoteIndex]()
                      { sendRemoteCmd(remoteIndex, IthoLeave); });
    updatefanstatus = true;
  }
  else if (strcmp(command, "type") == 0)
  {
    i2cQueueAddCmd([updateweb]()
                      { sendQueryDevicetype(updateweb); });
  }
  else if (strcmp(command, "status") == 0)
  {
    i2cQueueAddCmd([updateweb]()
                      { sendQueryStatus(updateweb); });
  }
  else if (strcmp(command, "statusformat") == 0)
  {
    i2cQueueAddCmd([updateweb]()
                      { sendQueryStatusFormat(updateweb); });
  }
  else if (strcmp(command, "31DA") == 0)
  {
    i2cQueueAddCmd([updateweb]()
                      { sendQuery31DA(updateweb); });
  }
  else if (strcmp(command, "31D9") == 0)
  {
    i2cQueueAddCmd([updateweb]()
                      { sendQuery31D9(updateweb); });
  }
  else if (strcmp(command, "10D0") == 0)
  {
    i2cQueueAddCmd([]()
                      { filterReset(); });
  }
  else if (strcmp(command, "shtreset") == 0)
  {
    reset_sht_sensor = true;
  }
  else
  {
    known = false;
    if (failreason != nullptr)
      *failreason = "vremote command unknown, options: away, low, medium, high, timer1, timer2, timer3, timer, cook30, cook60, auto, autonight, join, leave";
  }

  if (updatefanstatus)
  {
    i2cQueueAddCmd([]()
                      { sendQuery31DA(false); });
    i2cQueueAddCmd([]()
                      { sendQuery31D9(false); });
    i2cQueueAddCmd([]()
                      { updateMQTTihtoStatus = true; });
  }

  const char *source;
  auto it = cmdOriginMap.find(origin);
  if (it != cmdOriginMap.end())
    source = it->second;
  else
    source = cmdOriginMap.rbegin()->second;

  char originchar[30]{};
  snprintf(originchar, sizeof(originchar), "%s-vremote-%d", source, remoteIndex);

  if (known)
  {
    co2ControlManualCommand(origin);
    logLastCommand(command, originchar);
  }
  return known;
}
