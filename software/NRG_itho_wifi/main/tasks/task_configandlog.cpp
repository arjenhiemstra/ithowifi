#include "tasks/task_configandlog.h"
#include "tasks/boot_phases.h"
#include "ithodevice/IthoDevice.h"

#define TASK_CONFIG_AND_LOG_PRIO 5

// globals
Ticker TaskConfigAndLogTimeout;
TaskHandle_t xTaskConfigAndLogHandle = NULL;
uint32_t TaskConfigAndLogHWmark = 0;
volatile bool saveRemotesflag = false;
volatile bool saveVremotesflag = false;
volatile bool saveRFTrackedConfigflag = false;
volatile bool saveKwhMeterConfigflag = false;
volatile bool saveCo2ControlConfigflag = false;
volatile bool saveHumControlConfigflag = false;
volatile bool saveAutotempConfigflag = false;
bool chkpartition = false;
int chk_partition_res = -1;
bool formatFileSystem = false;
bool flashLogInitReady = false;
char uuid[UUID_STR_LEN]{};

// locals
FSFilePrint filePrint(ACTIVE_FS, "/logfile", 2, 10000);

StaticTask_t xTaskConfigAndLogBuffer;
StackType_t xTaskConfigAndLog[STACK_SIZE_MEDIUM];

Ticker DelayedSaveRemotes;
Ticker DelayedSaveVremotes;

unsigned long lastLog = 0;

void startTaskConfigAndLog()
{
  xTaskConfigAndLogHandle = xTaskCreateStaticPinnedToCore(
      TaskConfigAndLog,
      "TaskConfigAndLog",
      STACK_SIZE_MEDIUM,
      (void *)1,
      TASK_CONFIG_AND_LOG_PRIO,
      xTaskConfigAndLog,
      &xTaskConfigAndLogBuffer,
      CONFIG_ARDUINO_RUNNING_CORE);
}

void TaskConfigAndLog(void *pvParameters)
{
  configASSERT((uint32_t)pvParameters == 1UL);

  waitPhase(PHASE_HW); // needs mutexes + hardware from TaskInit

  syslog_queueSemaphore = xSemaphoreCreateBinary();
  xSemaphoreGive(syslog_queueSemaphore);

  syslogQueueWorker();

  initFileSystem();
  syslogQueueWorker();

  // set provisional timezone
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();

  logInit();
  syslogQueueWorker();

  logConfigLoaded = loadLogConfig("flash");
  syslogQueueWorker();
  if (logConfig.esplog_active == 1)
  {
    esp_log_level_set("*", ESP_LOG_ERROR);
    esp_log_set_vprintf(&esp_vprintf);
    log_e("loge_e test %d", 1);
  }

  SystemConfigLoaded = loadSystemConfig("flash");
  ithoQueue.set_itho_fallback_speed(systemConfig.itho_fallback);
  if (systemConfig.fw_check)
    scheduleFirmwareCheck(2UL * 60 * 1000); // not right at boot, when the web UI is often being loaded
  if (systemConfig.i2cmenu)
    W_LOG("I2C: debug mode is on (halts I2C on errors), turn it off when debugging is done");
  if (systemConfig.i2c_sniffer && hardwareManager.i2c_sniffer_capable)
    W_LOG("I2C: sniffer is on, turn it off when debugging is done");
  syslogQueueWorker();

  HADiscConfigLoaded = loadHADiscConfig("flash");

  loadRFTrackedSources();
  loadKwhMeterConfig("flash");
  loadCo2ControlConfig("flash");
  loadHumControlConfig("flash");
  loadAutotempConfig("flash");

  setPhase(PHASE_CONFIG); // filesystem mounted + config loaded + logging up
  syslogQueueWorker();

  esp_task_wdt_add(NULL);

  for (;;)
  {
    yield();
    esp_task_wdt_reset();

    TaskConfigAndLogTimeout.once_ms(TASK_CONFIGLOG_TIMEOUT_MS, []()
                                    { W_LOG("SYS: warning - Task ConfigAndLog timed out!"); });

    execLogAndConfigTasks();

    TaskConfigAndLogHWmark = uxTaskGetStackHighWaterMark(NULL);
    vTaskDelay(25 / portTICK_PERIOD_MS);
  }

  // else delete task
  TaskHandle_t xTempTask = xTaskConfigAndLogHandle;
  xTaskConfigAndLogHandle = NULL;
  vTaskDelete(xTempTask);
}

void execLogAndConfigTasks()
{
  syslogQueueWorker();
  // Logging and config tasks
  if (saveSystemConfigflag && SystemConfigLoaded)
  {
    saveSystemConfigflag = false;
    if (saveSystemConfig("flash"))
    {
      logMessagejson("System settings saved", WEBINTERFACE);
    }
    else
    {
      logMessagejson("Failed saving System settings: Unable to write config file", WEBINTERFACE);
    }
  }
  if (saveLogConfigflag && logConfigLoaded)
  {
    saveLogConfigflag = false;
    if (saveLogConfig("flash"))
    {
      logMessagejson("Log settings saved", WEBINTERFACE);
    }
    else
    {
      logMessagejson("Failed saving Log settings: Unable to write config file", WEBINTERFACE);
    }
  }
  if (saveHADiscConfigflag && HADiscConfigLoaded)
  {
    saveHADiscConfigflag = false;
    if (saveHADiscConfig("flash"))
    {
      logMessagejson("HA Discovery settings saved", WEBINTERFACE);
      sendHomeAssistantDiscovery = true;
    }
    else
    {
      logMessagejson("Failed saving HA Discovery settings: Unable to write config file", WEBINTERFACE);
    }
  }
  if (saveWifiConfigflag && WifiConfigLoaded)
  {
    saveWifiConfigflag = false;

    bool reconnect = false;
    JsonDocument root;
    File configFile = ACTIVE_FS.open("/wifi.json", "r");
    if (configFile)
    {
      DeserializationError error = deserializeJson(root, configFile);
      if (!error)
      {
        if ((strcmp(root["ssid"].as<const char *>(), wifiConfig.ssid) != 0 && strcmp(root["ssid"].as<const char *>(), "") != 0) || (strcmp(root["passwd"].as<const char *>(), wifiConfig.passwd) != 0))
        {
          reconnect = true;
        }
      }
      configFile.close(); // LittleFS cannot replace a file that is still open
    }

    if (saveWifiConfig("flash"))
    {

      if (reconnect)
      {
        char buf[128]{};
        snprintf(buf, sizeof(buf), "Wifi settings changed, connecting to %s", wifiConfig.ssid);
        logMessagejson(buf, WEBINTERFACE);
        wifiLastDisconnectReason = 0; // the web interface reports why this attempt fails
        connectWiFiSTA();
      }
      else
      {
        logMessagejson("Wifi settings saved...", WEBINTERFACE);
      }
    }
    else
    {
      logMessagejson("Failed saving Wifi settings: Unable to write config file", WEBINTERFACE);
    }
  }

  if (saveRemotesflag && RemotesConfigLoaded)
  {
    saveRemotesflag = false;
    DelayedSaveRemotes.once_ms(150, []()
                        {
      saveRemotesConfig("flash");
      jsonWsSend("remotes"); });
    logMessagejson("RF Config saved", WEBINTERFACE);
  }
  if (saveVremotesflag && VirtualRemotesConfigLoaded)
  {
    saveVremotesflag = false;
    DelayedSaveVremotes.once_ms(150, []()
                        {
      saveVirtualRemotesConfig("flash");
      jsonWsSend("vremotes"); });
    logMessagejson("Virtual remotes config saved", WEBINTERFACE);
  }
  if (saveRFTrackedConfigflag)
  {
    saveRFTrackedConfigflag = false;
    if (saveRFTrackedSources())
      logMessagejson("RF tracked sources saved", WEBINTERFACE);
    else
      logMessagejson("Failed saving RF tracked sources", WEBINTERFACE);
  }
  if (saveKwhMeterConfigflag)
  {
    saveKwhMeterConfigflag = false;
    if (saveKwhMeterConfig("flash"))
      logMessagejson("kWh meter settings saved", WEBINTERFACE);
    else
      logMessagejson("Failed saving kWh meter settings: Unable to write config file", WEBINTERFACE);
  }
  if (saveCo2ControlConfigflag)
  {
    saveCo2ControlConfigflag = false;
    if (saveCo2ControlConfig("flash"))
      logMessagejson("CO2 control settings saved", WEBINTERFACE);
    else
      logMessagejson("Failed saving CO2 control settings: Unable to write config file", WEBINTERFACE);
  }
  if (saveHumControlConfigflag)
  {
    saveHumControlConfigflag = false;
    if (saveHumControlConfig("flash"))
      logMessagejson("Humidity control settings saved", WEBINTERFACE);
    else
      logMessagejson("Failed saving humidity control settings: Unable to write config file", WEBINTERFACE);
  }
  if (saveAutotempConfigflag)
  {
    saveAutotempConfigflag = false;
    if (saveAutotempConfig("flash"))
      logMessagejson("Autotemp room names saved", WEBINTERFACE);
    else
      logMessagejson("Failed saving Autotemp room names: Unable to write config file", WEBINTERFACE);
  }
  if (resetWifiConfigflag)
  {
    resetWifiConfigflag = false;
    if (resetWifiConfig())
    {
      logMessagejson("Wifi settings restored, reboot the device", WEBINTERFACE);
    }
    else
    {
      logMessagejson("Failed restoring Wifi settings, please try again", WEBINTERFACE);
    }
  }
  if (resetSystemConfigflag)
  {
    resetSystemConfigflag = false;

    if (resetSystemConfigs())
    {
      logMessagejson("System settings restored, reboot the device", WEBINTERFACE);
    }
    else
    {
      logMessagejson("Failed restoring System settings, please try again", WEBINTERFACE);
    }
  }
  if (resetHADiscConfigflag)
  {
    resetHADiscConfigflag = false;

    if (resetHADiscConfig())
    {
      logMessagejson("HA Discovery settings reset to default", WEBINTERFACE);
    }
    else
    {
      logMessagejson("Failed resetting HA Discovery settings", WEBINTERFACE);
    }
  }
  if (saveAllConfigsflag)
  {
    saveAllConfigsflag = false;

    if (saveSystemConfigs())
    {
      logMessagejson("All system config files saved", WEBINTERFACE);
    }
    else
    {
      logMessagejson("Failed saving system config files, please try again", WEBINTERFACE);
    }
  }

  if (millis() - lastLog > LOGGING_INTERVAL)
  {
    logMemInfo();
    lastLog = millis();
  }

  if (formatFileSystem)
  {
    formatFileSystem = false;
    char logBuff[LOG_BUF_SIZE]{};
    JsonDocument root;
    JsonObject systemstat = root["systemstat"].to<JsonObject>();

    if (ACTIVE_FS.format())
    {
      systemstat["format"] = 1;
      notifyClients(root.as<JsonObject>());
      strlcpy(logBuff, "Filesystem format done", sizeof(logBuff));
      logMessagejson(logBuff, WEBINTERFACE);
      strlcpy(logBuff, "Device rebooting, connect to accesspoint to setup the device", sizeof(logBuff));
      logMessagejson(logBuff, WEBINTERFACE);
      delay(3000);
      shouldReboot = true;
    }
    else
    {
      systemstat["format"] = 0;
      strlcpy(logBuff, "Unable to format", sizeof(logBuff));
      logMessagejson(logBuff, WEBINTERFACE);
      notifyClients(root.as<JsonObject>());
    }
    strlcpy(logBuff, "", sizeof(logBuff));
  }
  if (chkpartition)
  {
    chkpartition = false;
    chk_partition_res = currentPartitionScheme();
    if (chk_partition_res == -1)
    {
      D_LOG("SYS: chkpartition error");
    }
    else
    {
      jsonWsSend("chkpart");
    }
  }
}

void syslogQueueWorker()
{

  log_msg input;
  while (syslogPop(input))
  {

    if (flashLogInitReady)
    {
      // yield();

      if (input.code <= SYSLOG_CRIT && logConfig.loglevel >= SYSLOG_CRIT)
      {
        filePrint.open();
        Log.fatalln(input.msg.c_str());
        filePrint.close();
      }
      else if (input.code == SYSLOG_ERR && logConfig.loglevel >= SYSLOG_ERR)
      {
        filePrint.open();
        Log.errorln(input.msg.c_str());
        filePrint.close();
      }
      else if (input.code == SYSLOG_WARNING && logConfig.loglevel >= SYSLOG_WARNING)
      {
        filePrint.open();
        Log.warningln(input.msg.c_str());
        filePrint.close();
      }
      else if (input.code == SYSLOG_NOTICE && logConfig.loglevel >= SYSLOG_NOTICE)
      {
        filePrint.open();
        Log.noticeln(input.msg.c_str());
        filePrint.close();
      }
      else if (input.code == SYSLOG_INFO && logConfig.loglevel >= SYSLOG_INFO)
      {
        filePrint.open();
        Log.infoln(input.msg.c_str());
        filePrint.close();
      }
      // Do not log DEBUG level to Flash to prevent excessive wear
      // else if (input.code == SYSLOG_DEBUG && logConfig.loglevel >= SYSLOG_DEBUG)
      // {
      //   Log.verboseln(input.msg.c_str());
      // }
      else if (input.code == ESP_SYSLOG_ERR)
      {
        Log.setPrefix(LogPrefixESP);
        Log.setShowLevel(false);
        // Log.clearSuffix();
        filePrint.open();
        Log.noticeln(input.msg.c_str());
        filePrint.close();
        Log.setPrefix(printTimestamp);
        Log.setShowLevel(true);
        // Log.setSuffix(printNewline);
      }
    }
    if (WiFi.status() == WL_CONNECTED && logConfig.syslog_active == 1)
    {
      syslog.log(input.code, input.msg.c_str());
    }
    if (WiFi.status() == WL_CONNECTED && logConfig.webserial_active && webSerial != nullptr)
    {
      webSerial->print(input.msg.c_str());
    }

    // Also update webinterface
    // JsonDocument root;
    // root["dblog"] = inputString;
    // notifyClients(root.as<JsonObject>());

    // do something
  }
}

bool initFileSystem()
{

  D_LOG("SYS: Mounting FS...");

  NVS.begin();

  // NVS.erase("uuid");
  std::string uuidstr = NVS.getstring("uuid");
  if (uuidstr.empty())
  {
    uuid_t uu;

    uuidGenerate(uu);
    uuidUnparse(uu, uuid);
    NVS.setString("uuid", uuid);
  }
  else
  {
    strlcpy(uuid, uuidstr.c_str(), sizeof(uuid));
  }

  ACTIVE_FS.begin(true);

  checkPartitionTables();

  return true;
}

void logInit()
{
  // log_msg

  filePrint.open();

  Log.begin(LOG_LEVEL_NOTICE, &filePrint);
  Log.setPrefix(printTimestamp);
  Log.setSuffix(printNewline);

  filePrint.close();

  delay(100);

  flashLogInitReady = true;

  // esp_reset_reason() values (esp_reset_reason_t), not the ROM rtc reset codes
  const char *buf;
  switch (esp_reset_reason())
  {
  case ESP_RST_POWERON: buf = "POWERON_RESET"; break;
  case ESP_RST_EXT: buf = "EXT_RESET"; break;
  case ESP_RST_SW: buf = "SW_RESET"; break;
  case ESP_RST_PANIC: buf = "PANIC_RESET (crash, coredump stored)"; break;
  case ESP_RST_INT_WDT: buf = "INT_WDT_RESET"; break;
  case ESP_RST_TASK_WDT: buf = "TASK_WDT_RESET"; break;
  case ESP_RST_WDT: buf = "WDT_RESET"; break;
  case ESP_RST_DEEPSLEEP: buf = "DEEPSLEEP_RESET"; break;
  case ESP_RST_BROWNOUT: buf = "BROWNOUT_RESET"; break;
  case ESP_RST_SDIO: buf = "SDIO_RESET"; break;
  default: buf = "UNKNOWN_RESET"; break;
  }

  N_LOG("SYS: last reset reason: %s", buf);

  N_LOG("SYS: device UUID: %s", uuid);

  I_LOG("SYS: detected hardware: 0x%02X", hardwareManager.hardware_rev_det);

  N_LOG("SYS: hw rev: %s, fw ver.: %s", hardwareManager.hw_revision, fw_version);

  N_LOG("I2C: sniffer capable hardware: %s", hardwareManager.i2c_sniffer_capable ? "yes" : "no");

  D_LOG("I2C: master pins - SDA: %d SCL: %d", i2cManager.master_sda_pin, i2cManager.master_scl_pin);

  D_LOG("I2C: slave pins - SDA: %d SCL: %d", i2cManager.slave_sda_pin, i2cManager.slave_scl_pin);

  if (hardwareManager.i2c_sniffer_capable)
  {
    D_LOG("I2C: sniffer pins - SDA: %d SCL: %d", i2cManager.sniffer_sda_pin, i2cManager.sniffer_scl_pin);
  }
}

void logMemInfo()
{
  I_LOG("SYS: mem free: %d, mem low: %d, mem block: %u", sys.getMemHigh(), sys.getMemLow(), sys.getMaxFreeBlockSize());
}
