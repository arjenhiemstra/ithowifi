#include "config/SystemConfig.h"

SystemConfig systemConfig;

// default constructor
SystemConfig::SystemConfig()
{
  // default config
  strlcpy(config_struct_version, CONFIG_VERSION, sizeof(config_struct_version));
  strlcpy(sys_username, "admin", sizeof(sys_username));
  strlcpy(sys_password, "admin", sizeof(sys_password));
  syssec_web = 0;
  syssec_api = 0;
  syssec_edit = 0;
  api_normalize = 0;
  api_settings = 0;
  api_reboot = 0;
  itho_rf_co2_join = 0;
  itho_control_interface = 0;
  itho_rf_standalone = 0;
  itho_rf_status_poll = 0;
  itho_rf_kwh = 0;
  itho_rf_status_poll_idx = 0;
  sim_active = 0;
  sim_profile = 0;
  sim_seed = 12345;
  sim_scenario = 0;
  itho_rf_filter_poll = 0;
  itho_rf_filter_poll_idx = 0;
  itho_rf_co2_status_req = 0;
  itho_rf_co2_keepalive_demand = 0;
  itho_rf_co2_keepalive_co2 = 0;
  itho_rf_co2_remote_idx = 0;
  itho_rf_co2_keepalive_freq = 300;
  itho_rf_co2_default_demand = 50;
  itho_rf_co2_default_co2 = 500;
  syssht30 = 0;
  wifi_led_off = 0;
  mqtt_active = 0;
  strlcpy(mqtt_serverName, "192.168.1.123", sizeof(mqtt_serverName));
  strlcpy(mqtt_username, "", sizeof(mqtt_username));
  strlcpy(mqtt_password, "", sizeof(mqtt_password));
  mqtt_port = 1883;
  mqtt_version = 1;
  strlcpy(mqtt_base_topic, "itho", sizeof(mqtt_base_topic));
  strlcpy(mqtt_ha_topic, "homeassistant", sizeof(mqtt_ha_topic));
  strlcpy(mqtt_state_retain, "yes", sizeof(mqtt_state_retain));
  mqtt_domoticz_active = 0;
  mqtt_ha_active = 0;
  strlcpy(mqtt_domoticzin_topic, "domoticz/in", sizeof(mqtt_domoticzin_topic));
  strlcpy(mqtt_domoticzout_topic, "domoticz/out", sizeof(mqtt_domoticzout_topic));
  mqtt_idx = 1;
  sensor_idx = 1;
  JsonArray arr __attribute__((unused)) = api_settings_activated.to<JsonArray>();

  itho_fallback = 20;
  itho_low = 20;
  itho_medium = 120;
  itho_high = 220;
  itho_timer1 = 10;
  itho_timer2 = 20;
  itho_timer3 = 30;
  itho_numvrem = 1;
  itho_numrfrem = 10;
  itho_updatefreq = 10;
  itho_counter_updatefreq = 3600;
  itho_sendjoin = 0;
  itho_sendjoin_idx = 0;
  itho_pwm2i2c = 1;
  itho_31da = 0;
  itho_31d9 = 0;
  itho_2401 = 1;
  itho_4210 = 0;
  itho_4f33 = 0;
  itho_forcemedium = 0;
  itho_vremoteapi = 0;
  itho_rf_support = 1;
  i2cmenu = 0;
  i2c_safe_guard = 2;
  i2c_sniffer = 0;
  fw_check = 1;
  rfInitOK = false;
  nonQ_cmd_clearsQ = 1;

  itho_updated = false;
  mqtt_updated = false;
  get_mqtt_settings = false;
  get_sys_settings = false;
  get_rf_settings = false;

  configLoaded = false;

} // SystemConfig

// default destructor
SystemConfig::~SystemConfig()
{
} //~SystemConfig

bool SystemConfig::set(JsonObject obj)
{
  bool updated = false;

  if (!configLoaded)
  {
    if (obj["version_of_program"] != CONFIG_VERSION)
    {
      return false;
    }
  }
  if (!obj["sys_username"].isNull())
  {
    updated = true;
    strlcpy(sys_username, obj["sys_username"] | "", sizeof(sys_username));
  }
  if (!obj["sys_password"].isNull())
  {
    const char* new_password = obj["sys_password"] | "";

    // SECURITY: Ignore placeholder, only update if actual new password
    if (strcmp(new_password, "********") != 0 && strlen(new_password) > 0)
    {
      updated = true;
      strlcpy(sys_password, new_password, sizeof(sys_password));
    }
    // If empty string sent, means user wants to clear password
    else if (strlen(new_password) == 0)
    {
      updated = true;
      memset(sys_password, 0, sizeof(sys_password));
    }
    // If "********", ignore (user didn't change the password field)
  }
  if (!obj["syssec_web"].isNull())
  {
    updated = true;
    syssec_web = obj["syssec_web"];
  }
  if (!obj["syssec_api"].isNull())
  {
    updated = true;
    syssec_api = obj["syssec_api"];
  }
  if (!obj["syssec_edit"].isNull())
  {
    updated = true;
    syssec_edit = obj["syssec_edit"];
  }
  if (!obj["api_normalize"].isNull())
  {
    updated = true;
    api_normalize = obj["api_normalize"];
  }
  if (!obj["api_settings"].isNull())
  {
    updated = true;
    api_settings = obj["api_settings"];
  }
  if (!obj["api_reboot"].isNull())
  {
    updated = true;
    api_reboot = obj["api_reboot"];
  }
  if (!obj["itho_rf_co2_join"].isNull())
  {
    updated = true;
    itho_rf_co2_join = obj["itho_rf_co2_join"];
  }
  if (!obj["itho_control_interface"].isNull())
  {
    updated = true;
    itho_control_interface = obj["itho_control_interface"];
  }
  if (!obj["itho_rf_standalone"].isNull())
  {
    updated = true;
    itho_rf_standalone = obj["itho_rf_standalone"];
  }
  if (!obj["itho_rf_status_poll"].isNull())
  {
    updated = true;
    itho_rf_status_poll = obj["itho_rf_status_poll"];
  }
  if (!obj["itho_rf_kwh"].isNull())
  {
    updated = true;
    itho_rf_kwh = obj["itho_rf_kwh"];
  }
  if (!obj["itho_rf_status_poll_idx"].isNull())
  {
    updated = true;
    itho_rf_status_poll_idx = obj["itho_rf_status_poll_idx"];
  }
  if (!obj["sim_active"].isNull())
  {
    updated = true;
    sim_active = obj["sim_active"];
  }
  if (!obj["sim_profile"].isNull())
  {
    updated = true;
    sim_profile = obj["sim_profile"];
  }
  if (!obj["sim_seed"].isNull())
  {
    updated = true;
    sim_seed = obj["sim_seed"];
  }
  if (!obj["sim_scenario"].isNull())
  {
    updated = true;
    sim_scenario = obj["sim_scenario"];
  }
  // device simulation and RF standalone are mutually exclusive; RF standalone wins
  if (sim_active == 1 && itho_rf_standalone == 1)
  {
    sim_active = 0;
  }
  if (!obj["itho_rf_filter_poll"].isNull())
  {
    updated = true;
    itho_rf_filter_poll = obj["itho_rf_filter_poll"];
  }
  if (!obj["itho_rf_filter_poll_idx"].isNull())
  {
    updated = true;
    itho_rf_filter_poll_idx = obj["itho_rf_filter_poll_idx"];
  }
  if (!obj["itho_rf_co2_status_req"].isNull())
  {
    updated = true;
    itho_rf_co2_status_req = obj["itho_rf_co2_status_req"];
  }
  if (!obj["itho_rf_co2_keepalive_demand"].isNull())
  {
    updated = true;
    itho_rf_co2_keepalive_demand = obj["itho_rf_co2_keepalive_demand"];
  }
  if (!obj["itho_rf_co2_keepalive_co2"].isNull())
  {
    updated = true;
    itho_rf_co2_keepalive_co2 = obj["itho_rf_co2_keepalive_co2"];
  }
  if (!obj["itho_rf_co2_remote_idx"].isNull())
  {
    updated = true;
    itho_rf_co2_remote_idx = obj["itho_rf_co2_remote_idx"];
  }
  if (!obj["itho_rf_co2_keepalive_freq"].isNull())
  {
    updated = true;
    itho_rf_co2_keepalive_freq = obj["itho_rf_co2_keepalive_freq"];
  }
  if (!obj["itho_rf_co2_default_demand"].isNull())
  {
    updated = true;
    itho_rf_co2_default_demand = obj["itho_rf_co2_default_demand"];
  }
  if (!obj["itho_rf_co2_default_co2"].isNull())
  {
    updated = true;
    itho_rf_co2_default_co2 = obj["itho_rf_co2_default_co2"];
  }
  if (!obj["api_settings_activated"].isNull())
  {
    updated = true;
    JsonArray arr = obj["api_settings_activated"].as<JsonArray>();
    api_settings_activated.set(arr);
  }
  if (!obj["wifi_led_off"].isNull())
  {
    updated = true;
    wifi_led_off = obj["wifi_led_off"];
  }
  if (!obj["syssht30"].isNull())
  {
    updated = true;
    unsigned char value = obj["syssht30"];
    if (value == 0 && syssht30 == 1)
      value = 2; // reset itho setting if applicable
    syssht30 = value;
  }
  // MQTT Settings parse
  if (!obj["mqtt_active"].isNull())
  {
    mqtt_updated = true;
    updated = true;
    mqtt_active = obj["mqtt_active"];
  }
  if (!obj["mqtt_serverName"].isNull())
  {
    updated = true;
    strlcpy(mqtt_serverName, obj["mqtt_serverName"] | "", sizeof(mqtt_serverName));
  }
  if (!obj["mqtt_username"].isNull())
  {
    updated = true;
    strlcpy(mqtt_username, obj["mqtt_username"] | "", sizeof(mqtt_username));
  }
  if (!obj["mqtt_password"].isNull())
  {
    const char* new_password = obj["mqtt_password"] | "";

    // SECURITY: Ignore placeholder, only update if actual new password
    if (strcmp(new_password, "********") != 0 && strlen(new_password) > 0)
    {
      updated = true;
      strlcpy(mqtt_password, new_password, sizeof(mqtt_password));
    }
    // If empty string sent, clear password
    else if (strlen(new_password) == 0)
    {
      updated = true;
      memset(mqtt_password, 0, sizeof(mqtt_password));
    }
    // If "********", ignore
  }
  if (!obj["mqtt_port"].isNull())
  {
    updated = true;
    mqtt_port = obj["mqtt_port"];
  }
  if (!obj["mqtt_version"].isNull())
  {
    updated = true;
    mqtt_version = obj["mqtt_version"];
  }
  if (!obj["mqtt_base_topic"].isNull())
  {
    updated = true;
    strlcpy(mqtt_base_topic, obj["mqtt_base_topic"] | "", sizeof(mqtt_base_topic));
  }
  if (!obj["mqtt_ha_topic"].isNull())
  {
    updated = true;
    mqtt_updated = true;
    strlcpy(mqtt_ha_topic, obj["mqtt_ha_topic"] | "", sizeof(mqtt_ha_topic));
  }
  if (!obj["mqtt_state_retain"].isNull())
  {
    updated = true;
    strlcpy(mqtt_state_retain, obj["mqtt_state_retain"] | "", sizeof(mqtt_state_retain));
  }
  if (!obj["mqtt_domoticz_active"].isNull())
  {
    updated = true;
    mqtt_domoticz_active = obj["mqtt_domoticz_active"];
  }
  if (!obj["mqtt_ha_active"].isNull())
  {
    updated = true;
    mqtt_updated = true;
    mqtt_ha_active = obj["mqtt_ha_active"];
  }
  if (!obj["mqtt_domoticzin_topic"].isNull())
  {
    updated = true;
    strlcpy(mqtt_domoticzin_topic, obj["mqtt_domoticzin_topic"] | "", sizeof(mqtt_domoticzin_topic));
  }
  if (!obj["mqtt_domoticzout_topic"].isNull())
  {
    updated = true;
    strlcpy(mqtt_domoticzout_topic, obj["mqtt_domoticzout_topic"] | "", sizeof(mqtt_domoticzout_topic));
  }
  if (!obj["mqtt_idx"].isNull())
  {
    updated = true;
    mqtt_idx = obj["mqtt_idx"];
  }
  if (!obj["sensor_idx"].isNull())
  {
    updated = true;
    sensor_idx = obj["sensor_idx"];
  }
  if (!obj["itho_fallback"].isNull())
  {
    // itho_updated = true;
    updated = true;
    itho_fallback = obj["itho_fallback"];
  }
  if (!obj["itho_low"].isNull())
  {
    // itho_updated = true;
    updated = true;
    itho_low = obj["itho_low"];
  }
  if (!obj["itho_medium"].isNull())
  {
    updated = true;
    itho_medium = obj["itho_medium"];
  }
  if (!obj["itho_high"].isNull())
  {
    updated = true;
    itho_high = obj["itho_high"];
  }
  if (!obj["itho_timer1"].isNull())
  {
    updated = true;
    itho_timer1 = obj["itho_timer1"];
  }
  if (!obj["itho_timer2"].isNull())
  {
    updated = true;
    itho_timer2 = obj["itho_timer2"];
  }
  if (!obj["itho_timer3"].isNull())
  {
    updated = true;
    itho_timer3 = obj["itho_timer3"];
  }
  if (!obj["itho_updatefreq"].isNull())
  {
    updated = true;
    itho_updatefreq = obj["itho_updatefreq"];
  }
  if (!obj["itho_counter_updatefreq"].isNull())
  {
    updated = true;
    itho_counter_updatefreq = obj["itho_counter_updatefreq"];
  }
  if (!obj["itho_numvrem"].isNull())
  {
    updated = true;
    itho_numvrem = obj["itho_numvrem"];
  }
  if (!obj["itho_numrfrem"].isNull())
  {
    updated = true;
    itho_numrfrem = obj["itho_numrfrem"];
  }
  if (!obj["itho_numvrem_ext"].isNull())
  {
    itho_numvrem = obj["itho_numvrem_ext"];
  }
  if (!obj["itho_numrfrem_ext"].isNull())
  {
    itho_numrfrem = obj["itho_numrfrem_ext"];
  }
  if (!obj["itho_sendjoin"].isNull())
  {
    updated = true;
    itho_sendjoin = obj["itho_sendjoin"];
  }
  if (!obj["itho_sendjoin_idx"].isNull())
  {
    updated = true;
    itho_sendjoin_idx = obj["itho_sendjoin_idx"];
  }
  if (!obj["itho_pwm2i2c"].isNull())
  {
    updated = true;
    itho_pwm2i2c = obj["itho_pwm2i2c"];
  }
  if (!obj["itho_31da"].isNull())
  {
    updated = true;
    itho_31da = obj["itho_31da"];
  }
  if (!obj["itho_31d9"].isNull())
  {
    updated = true;
    itho_31d9 = obj["itho_31d9"];
  }
  if (!obj["itho_2401"].isNull())
  {
    updated = true;
    itho_2401 = obj["itho_2401"];
  }
  if (!obj["itho_4210"].isNull())
  {
    updated = true;
    itho_4210 = obj["itho_4210"];
  }
  if (!obj["itho_4f33"].isNull())
  {
    updated = true;
    itho_4f33 = obj["itho_4f33"];
  }
  if (!obj["itho_forcemedium"].isNull())
  {
    updated = true;
    itho_forcemedium = obj["itho_forcemedium"];
  }
  if (!obj["itho_vremoteapi"].isNull())
  {
    updated = true;
    itho_vremoteapi = obj["itho_vremoteapi"];
  }
  if (!obj["itho_rf_support"].isNull())
  {
    updated = true;
    itho_rf_support = obj["itho_rf_support"];
  }
  if (!obj["module_rf_id"].isNull())
  {
    copyArray(obj["module_rf_id"].as<JsonArray>(), module_rf_id);
  }
  if (!obj["i2cmenu"].isNull())
  {
    updated = true;
    i2cmenu = obj["i2cmenu"];
  }
  if (!obj["i2c_safe_guard"].isNull())
  {
    updated = true;
    i2c_safe_guard = obj["i2c_safe_guard"];
  }
  if (!obj["i2c_sniffer"].isNull())
  {
    updated = true;
    i2c_sniffer = obj["i2c_sniffer"];
  }
  if (!obj["fw_check"].isNull())
  {
    updated = true;
    fw_check = obj["fw_check"];
  }
  if (!obj["rfInitOK"].isNull())
  {
    updated = true;
    rfInitOK = obj["rfInitOK"];
  }
  if (!obj["nonQ_cmd_clearsQ"].isNull())
  {
    updated = true;
    nonQ_cmd_clearsQ = obj["nonQ_cmd_clearsQ"];
  }
  return updated;
}

// Older firmware has 12 remote slots and does not cap the number from the config, so it must never read
// more than 12. A higher number goes in the _ext key, which it ignores.
static void putNumRemotes(JsonObject obj, const char *key, const char *extKey, uint8_t number)
{
  obj[key] = number > 12 ? 12 : number;
  if (number > 12)
    obj[extKey] = number;
}

void SystemConfig::get(JsonObject obj) const
{

  bool complete = true;
  if (get_sys_settings || get_mqtt_settings || get_rf_settings)
  {
    complete = false;
  }
  if (complete || get_sys_settings)
  {
    get_sys_settings = false;
    obj["sys_username"] = sys_username;
    obj["sys_password"] = sys_password;

    obj["syssec_web"] = syssec_web;
    obj["syssec_api"] = syssec_api;
    obj["syssec_edit"] = syssec_edit;
    obj["api_normalize"] = api_normalize;
    obj["syssht30"] = syssht30;
    obj["wifi_led_off"] = wifi_led_off;
    obj["itho_rf_support"] = itho_rf_support;
    obj["rfInitOK"] = rfInitOK;
    obj["itho_fallback"] = itho_fallback;
    obj["itho_low"] = itho_low;
    obj["itho_medium"] = itho_medium;
    obj["itho_high"] = itho_high;
    obj["itho_timer1"] = itho_timer1;
    obj["itho_timer2"] = itho_timer2;
    obj["itho_timer3"] = itho_timer3;
    obj["itho_updatefreq"] = itho_updatefreq;
    obj["itho_counter_updatefreq"] = itho_counter_updatefreq;
    putNumRemotes(obj, "itho_numvrem", "itho_numvrem_ext", itho_numvrem);
    putNumRemotes(obj, "itho_numrfrem", "itho_numrfrem_ext", itho_numrfrem);
    obj["itho_sendjoin"] = itho_sendjoin;
    obj["itho_sendjoin_idx"] = itho_sendjoin_idx;
    obj["itho_pwm2i2c"] = itho_pwm2i2c;
    obj["itho_31da"] = itho_31da;
    obj["itho_31d9"] = itho_31d9;
    obj["itho_2401"] = itho_2401;
    obj["itho_4210"] = itho_4210;
    obj["itho_4f33"] = itho_4f33;
    obj["itho_forcemedium"] = itho_forcemedium;
    obj["itho_vremoteapi"] = itho_vremoteapi;
    obj["nonQ_cmd_clearsQ"] = nonQ_cmd_clearsQ;
    obj["i2cmenu"] = i2cmenu;
    obj["i2c_safe_guard"] = i2c_safe_guard;
    obj["i2c_sniffer"] = i2c_sniffer;
    obj["fw_check"] = fw_check;
    obj["api_settings"] = api_settings;
    obj["api_reboot"] = api_reboot;
    obj["itho_rf_co2_join"] = itho_rf_co2_join;
    obj["itho_control_interface"] = itho_control_interface;
    obj["itho_rf_standalone"] = itho_rf_standalone;
    obj["itho_rf_status_poll"] = itho_rf_status_poll;
    obj["itho_rf_kwh"] = itho_rf_kwh;
    obj["itho_rf_status_poll_idx"] = itho_rf_status_poll_idx;
    obj["sim_active"] = sim_active;
    obj["sim_profile"] = sim_profile;
    obj["sim_seed"] = sim_seed;
    obj["sim_scenario"] = sim_scenario;
    obj["itho_rf_filter_poll"] = itho_rf_filter_poll;
    obj["itho_rf_filter_poll_idx"] = itho_rf_filter_poll_idx;
    obj["itho_rf_co2_status_req"] = itho_rf_co2_status_req;
    obj["itho_rf_co2_keepalive_demand"] = itho_rf_co2_keepalive_demand;
    obj["itho_rf_co2_keepalive_co2"] = itho_rf_co2_keepalive_co2;
    obj["itho_rf_co2_remote_idx"] = itho_rf_co2_remote_idx;
    obj["itho_rf_co2_keepalive_freq"] = itho_rf_co2_keepalive_freq;
    obj["itho_rf_co2_default_demand"] = itho_rf_co2_default_demand;
    obj["itho_rf_co2_default_co2"] = itho_rf_co2_default_co2;
    obj["api_settings_activated"].set(api_settings_activated.as<JsonArrayConst>());
  }
  if (complete || get_mqtt_settings)
  {
    get_mqtt_settings = false;
    obj["mqtt_active"] = mqtt_active;
    obj["mqtt_serverName"] = mqtt_serverName;
    obj["mqtt_username"] = mqtt_username;
    obj["mqtt_password"] = mqtt_password;

    obj["mqtt_port"] = mqtt_port;
    obj["mqtt_version"] = mqtt_version;
    obj["mqtt_base_topic"] = mqtt_base_topic;
    obj["mqtt_state_retain"] = mqtt_state_retain;
    obj["mqtt_domoticz_active"] = mqtt_domoticz_active;
    obj["mqtt_ha_topic"] = mqtt_ha_topic;
    obj["mqtt_domoticzin_topic"] = mqtt_domoticzin_topic;
    obj["mqtt_domoticzout_topic"] = mqtt_domoticzout_topic;
    obj["mqtt_idx"] = mqtt_idx;
    obj["sensor_idx"] = sensor_idx;
  }
  if (complete || get_rf_settings)
  {
    get_rf_settings = false;
    obj["itho_rf_support"] = itho_rf_support;
    obj["rfInitOK"] = rfInitOK;
    obj["itho_rf_kwh"] = itho_rf_kwh;
    JsonArray id = obj["module_rf_id"].to<JsonArray>();
    for (uint8_t y = 0; y < 3; y++)
    {
      id.add(module_rf_id[y]);
    }
    char module_rf_id_str[9];
    snprintf(module_rf_id_str, sizeof(module_rf_id_str), "%02X,%02X,%02X", module_rf_id[0], module_rf_id[1], module_rf_id[2]);
    obj["module_rf_id_str"] = module_rf_id_str;
    putNumRemotes(obj, "itho_numrfrem", "itho_numrfrem_ext", itho_numrfrem);
  }
  obj["mqtt_ha_active"] = mqtt_ha_active;
  obj["version_of_program"] = config_struct_version;
}
