#include "config/Config.h"
#include "config/KwhMeterConfig.h"
#include "config/Co2ControlConfig.h"
#include "config/HumControlConfig.h"
#include "config/AutotempConfig.h"

// Write via <file>.tmp + rename: a reset during the write leaves the old file intact instead of an empty one
template <typename TWrite>
static bool writeFileAtomic(const char *filename, TWrite write)
{
  char tmp[48];
  snprintf(tmp, sizeof(tmp), "%s.tmp", filename);
  File f = ACTIVE_FS.open(tmp, "w");
  if (!f)
    return false;
  const size_t written = write(f);
  f.close();
  if (written == 0)
  {
    ACTIVE_FS.remove(tmp);
    return false;
  }
  if (!ACTIVE_FS.rename(tmp, filename))
  {
    ACTIVE_FS.remove(filename); // in case rename does not replace an existing file
    if (!ACTIVE_FS.rename(tmp, filename))
    {
      ACTIVE_FS.remove(tmp);
      return false;
    }
  }
  return true;
}

// False if the file is empty or not valid JSON; open errors and oversize files are left to the caller
static bool configFileParses(const char *filename, size_t maxSize)
{
  File f = ACTIVE_FS.open(filename, "r");
  if (!f)
    return true;
  const size_t size = f.size();
  if (size > maxSize)
    return true;
  if (size == 0)
    return false;
  JsonDocument doc;
  return !deserializeJson(doc, f);
}

// Move an unreadable config file to <file>.bad so the caller starts from the backup or defaults, and saving works again
static void quarantineConfigFile(const char *filename)
{
  char bad[48];
  snprintf(bad, sizeof(bad), "%s.bad", filename);
  ACTIVE_FS.remove(bad);
  if (!ACTIVE_FS.rename(filename, bad))
    ACTIVE_FS.remove(filename);
  E_LOG("SYS: error - %s unreadable, moved to %s, using defaults", filename, bad);
}

template <typename TRef>
bool saveConfigFile(const char *location, const char *filename, size_t size, const char *config_type, TRef &ref)
{
  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();

  ref.get(root);

  if (strcmp("flash", location) == 0)
  {
    if (!writeFileAtomic(filename, [&](File &f) { return serializeJson(root, f); }))
    {
      E_LOG("SYS: error - failed to write %s file", filename);
      return false;
    }
  }
  else if (strcmp("nvs", location) == 0)
  {
    std::string conf;
    serializeJson(root, conf);
    NVS.setString(config_type, conf);
  }
  else
  {
    return false;
  }
  I_LOG("SYS: %s config saved on %s", config_type, location);
  return true;
}

template <typename TRef>
bool loadConfigFile(const char *location, const char *nvs_backup_key, const char *filename, size_t size, const char *config_type, TRef &ref)
{
  if (strcmp("flash", location) == 0)
  {
    if (ACTIVE_FS.exists(filename) && !configFileParses(filename, size))
      quarantineConfigFile(filename);
    if (!ACTIVE_FS.exists(filename))
    {
      D_LOG("SYS: loadConfigFile %s:%d", nvs_backup_key, static_cast<uint8_t>(NVS.getInt(nvs_backup_key)));
      if (NVS.getInt(nvs_backup_key) == 1)
      {
        NVS.setInt(nvs_backup_key, static_cast<uint8_t>(0));
        D_LOG("SYS: loading %s config from nvs backup", config_type);
        loadConfigFile("nvs", nvs_backup_key, filename, size, config_type, ref);
      }
      else
      {
        D_LOG("SYS: writing initial %s config", config_type);
      }
      if (!saveConfigFile(location, filename, size, config_type, ref))
      {
        return false;
      }
    }

    File configFile = ACTIVE_FS.open(filename, "r");
    if (!configFile)
    {
      E_LOG("SYS: error - failed to open %s file", config_type);
      return false;
    }

    size_t filesize = configFile.size();
    if (filesize > size)
    {
      E_LOG("SYS: error - %s config file size is too large", config_type);
      return false;
    }

    JsonDocument root;
    DeserializationError error = deserializeJson(root, configFile);
    configFile.close(); // LittleFS cannot replace a file that is still open, the save below needs that
    if (error)
      return false;

    ref.configLoaded = ref.set(root.as<JsonObject>());

    if (!ref.configLoaded)
    {
      W_LOG("SYS: %s config version mismatch, resetting config...", config_type);
      saveConfigFile(location, filename, size, config_type, ref);
      delay(1000);
      ESP.restart();
    }

    D_LOG("SYS: %s config loaded successful from %s", config_type, location);
  }
  else if (strcmp("nvs", location) == 0)
  {
    std::string conf = NVS.getstring(config_type);
    if (conf.empty())
      return false;

    JsonDocument root;
    DeserializationError error = deserializeJson(root, conf);
    if (error)
      return false;

    ref.set(root.as<JsonObject>());
  }
  else
  {
    return false;
  }

  return true;
}

bool resetConfigFile(const char *filename)
{
  if (!ACTIVE_FS.remove(filename))
  {
    return false;
  }
  if (!ACTIVE_FS.exists(filename))
  {
    return true;
  }
  return false;
}

bool loadWifiConfig(const char *location)
{
  return loadConfigFile(location, "usewificonfb", "/wifi.json", 2048, "wificonfig", wifiConfig);
}

bool saveWifiConfig(const char *location)
{
  return saveConfigFile(location, "/wifi.json", 2048, "wificonfig", wifiConfig);
}

bool resetWifiConfig()
{
  return resetConfigFile("/wifi.json");
}

bool loadSystemConfig(const char *location)
{
  return loadConfigFile(location, "usesysconfb", "/config.json", 4096, "systemconfig", systemConfig);
}

bool saveSystemConfig(const char *location)
{
  return saveConfigFile(location, "/config.json", 4096, "systemconfig", systemConfig);
}

bool resetSystemConfig()
{
  return resetConfigFile("/config.json");
}

bool loadLogConfig(const char *location)
{
  return loadConfigFile(location, "uselogconfb", "/syslog.json", 2048, "logconfig", logConfig);
}

bool saveLogConfig(const char *location)
{
  return saveConfigFile(location, "/syslog.json", 2048, "logconfig", logConfig);
}

bool resetLogConfig()
{
  return resetConfigFile("/syslog.json");
}

bool loadHADiscConfig(const char *location)
{
  return loadConfigFile(location, "usehsdiscconfb", "/hadisc.json", 8192, "hadiscconfig", haDiscConfig);
}

bool saveHADiscConfig(const char *location)
{
  return saveConfigFile(location, "/hadisc.json", 8192, "hadiscconfig", haDiscConfig);
}

bool loadKwhMeterConfig(const char *location)
{
  return loadConfigFile(location, "usekwhmconfb", "/kwhmeters.json", 2048, "kwhmeterconfig", kwhMeterConfig);
}

bool saveKwhMeterConfig(const char *location)
{
  return saveConfigFile(location, "/kwhmeters.json", 2048, "kwhmeterconfig", kwhMeterConfig);
}

bool resetKwhMeterConfig()
{
  return resetConfigFile("/kwhmeters.json");
}

bool loadCo2ControlConfig(const char *location)
{
  return loadConfigFile(location, "useco2cconfb", "/co2control.json", 1024, "co2ctlconfig", co2ControlConfig);
}

bool saveCo2ControlConfig(const char *location)
{
  return saveConfigFile(location, "/co2control.json", 1024, "co2ctlconfig", co2ControlConfig);
}

bool loadHumControlConfig(const char *location)
{
  return loadConfigFile(location, "usehumcconfb", "/humcontrol.json", 1024, "humctlconfig", humControlConfig);
}

bool saveHumControlConfig(const char *location)
{
  return saveConfigFile(location, "/humcontrol.json", 1024, "humctlconfig", humControlConfig);
}

bool loadAutotempConfig(const char *location)
{
  return loadConfigFile(location, "useatconfb", "/autotemp.json", 1024, "autotempconfig", autotempConfig);
}

bool saveAutotempConfig(const char *location)
{
  return saveConfigFile(location, "/autotemp.json", 1024, "autotempconfig", autotempConfig);
}

bool resetAutotempConfig()
{
  return resetConfigFile("/autotemp.json");
}

bool resetHADiscConfig()
{
  bool res = resetConfigFile("/hadisc.json");
  haDiscConfig.reset();
  if (currentItho_fwversion() > 0)
  {
    strlcpy(haDiscConfig.d, getIthoType(), sizeof(haDiscConfig.d));
  }
  saveHADiscConfig("flash");
  return res;
}

bool saveSystemConfigs()
{
  bool res = false;
  res = saveSystemConfig("flash");
  res = saveLogConfig("flash");
  res = saveHADiscConfig("flash");
  res = saveRemotesConfig("flash");
  res = saveVirtualRemotesConfig("flash");
  return res;
}

bool resetSystemConfigs()
{
  bool res = false;
  res = resetConfigFile("/config.json");
  res = resetConfigFile("/syslog.json");
  res = resetConfigFile("/hadisc.json");
  res = resetConfigFile("/kwhmeters.json");
  res = resetConfigFile("/co2control.json");
  res = resetConfigFile("/humcontrol.json");
  res = resetConfigFile("/autotemp.json");
  res = resetConfigFile("/remotes.json");
  res = resetConfigFile("/vremotes.json");
  return res;
}

template <typename TDst>
uint16_t serializeRemotes(const char *filename, const IthoRemote &remotes, TDst &dst)
{
  JsonDocument doc;

  JsonObject root = doc.to<JsonObject>();

  std::string tempStr = filename;
  if (tempStr.find(".json") == std::string::npos)
    return 0;

  std::string rootName = tempStr.substr(1, static_cast<char>(tempStr.find(".json")));
  remotes.get(root, rootName.c_str(), true);

  return serializeJson(doc, dst);
}

bool saveRemotesConfig(const char *location)
{
  return saveFileRemotes(location, "/remotes.json", "remotesconfig", remotes);
}

bool saveVirtualRemotesConfig(const char *location)
{
  return saveFileRemotes(location, "/vremotes.json", "vremotesconfig", virtualRemotes);
}

bool saveFileRemotes(const char *location, const char *filename, const char *config_type, const IthoRemote &remotes)
{
  if (strcmp("flash", location) == 0)
  {
    if (!writeFileAtomic(filename, [&](File &f) { return serializeRemotes(filename, remotes, f); }))
    {
      E_LOG("SYS: error - failed to write %s file", filename);
      return false;
    }
  }
  else if (strcmp("nvs", location) == 0)
  {
    std::string conf;
    serializeRemotes(filename, remotes, conf);
    NVS.setString(config_type, conf);
  }

  D_LOG("SYS: Config %s saved on %s", filename, location);
  return true;
}

template <typename TDst>
bool deserializeRemotes(const char *filename, const char *config_type, TDst &src, IthoRemote &remotes)
{
  JsonDocument doc;

  DeserializationError err = deserializeJson(doc, src);
  if (err)
  {
    E_LOG("SYS: error - failed to deserialize remotes config %s", filename);
    return false;
  }

  doc.shrinkToFit();

  std::string tempStr = filename;
  if (tempStr.find(".json") == std::string::npos)
    return false;

  std::string rootName = tempStr.substr(1, static_cast<char>(tempStr.find(".json")));

  remotes.configLoaded = remotes.set(doc.as<JsonObject>(), rootName.c_str());
  if (!remotes.configLoaded)
  {
    W_LOG("SYS: remotes config version mismatch, resetting config...");
    saveFileRemotes("flash", filename, config_type, remotes);
    delay(1000);
    ESP.restart();
  }

  return true;
}

// Saves only hold the config (at most about 2.6 KB); files from before that also hold live values, up to about 6.3 KB
#define REMOTES_FILE_MAX_SIZE 8192

bool loadRemotesConfig(const char *location)
{
  return loadFileRemotes(location, "/remotes.json", "remotesconfig", "useremconfb", remotes);
}

bool loadVirtualRemotesConfig(const char *location)
{
  return loadFileRemotes(location, "/vremotes.json", "vremotesconfig", "usevremconfb", virtualRemotes);
}

bool loadFileRemotes(const char *location, const char *filename, const char *config_type, const char *nvs_backup_key, IthoRemote &remotes)
{
  if (strcmp("flash", location) == 0)
  {
    if (ACTIVE_FS.exists(filename) && !configFileParses(filename, REMOTES_FILE_MAX_SIZE))
      quarantineConfigFile(filename);
    if (!ACTIVE_FS.exists(filename))
    {
      if (NVS.getInt(nvs_backup_key) == 1)
      {
        NVS.setInt(nvs_backup_key, static_cast<uint8_t>(0));
        loadFileRemotes("nvs", filename, config_type, nvs_backup_key, remotes);
      }
      else
      {
        D_LOG("SYS: writing initial %s config", config_type);
      }
      if (!saveFileRemotes("flash", filename, config_type, remotes))
      {
        return false;
      }
    }

    File configFile = ACTIVE_FS.open(filename, "r");
    if (!configFile)
    {
      D_LOG("SYS: failed to open %s config file", config_type);
      return false;
    }

    size_t size = configFile.size();
    if (size > REMOTES_FILE_MAX_SIZE)
    {
      E_LOG("SYS: error - %s config file size is too large", config_type);
      return false;
    }

    // Read into memory and close first: LittleFS cannot replace a file that is still open,
    // and deserializeRemotes saves on a version mismatch
    std::string conf(size, '\0');
    conf.resize(configFile.readBytes(&conf[0], size));
    configFile.close();

    bool success = deserializeRemotes(filename, config_type, conf, remotes);

    if (!success)
    {
      E_LOG("SYS: error - failed to deserialize %s configuration from %s", config_type, location);
      return false;
    }
  }
  else if (strcmp("nvs", location) == 0)
  {
    std::string conf = NVS.getstring(config_type);
    if (conf.empty())
      return false;

    bool success = deserializeRemotes(filename, config_type, conf, remotes);

    if (!success)
    {
      E_LOG("SYS: failed to deserialize %s configuration from %s", config_type, location);
      return false;
    }
  }
  else
  {
    return false;
  }

  D_LOG("SYS: %s config loaded successful from %s", config_type, location);
  return true;
}
