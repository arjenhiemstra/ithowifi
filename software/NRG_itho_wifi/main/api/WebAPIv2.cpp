#include "api/WebAPIv2.h"
#include <cmath>
#include "tasks/task_web.h"
#include "ithodevice/FilterReset.h"

// Process functions for the REST API v2 endpoints.
// Called by the REST route handlers in WebAPIv2Rest.cpp.
// Follow the JSend specification: https://github.com/omniti-labs/jsend

ApiResponse::api_response_status_t processGetCommands(JsonObject params, JsonDocument &response)
{
  const char *value = params["get"];

  if (value == nullptr)
    return ApiResponse::status::CONTINUE;

  response["cmdkey"] = "get";
  response["cmdvalue"] = value;

  if (strcmp(value, "currentspeed") == 0)
  {
    char ithoval[10]{};
    snprintf(ithoval, sizeof(ithoval), "%d", ithoCurrentVal);
    response["currentspeed"] = ithoval;
    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "deviceinfo") == 0)
  {
    JsonObject obj = response["deviceinfo"].to<JsonObject>();

    getDeviceInfoJSON(obj);

    response.add(obj);

    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "queue") == 0)
  {
    JsonArray arr = response["queue"].to<JsonArray>();
    ithoQueue.get(arr);

    response["ithoSpeed"] = ithoQueue.ithoSpeed;
    response["ithoOldSpeed"] = ithoQueue.ithoOldSpeed;
    response["fallBackSpeed"] = ithoQueue.fallBackSpeed;

    response.add(arr);

    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "ithostatus") == 0)
  {
    JsonObject obj = response["ithostatus"].to<JsonObject>();
    getIthoStatusJSON(obj);

    response.add(obj);

    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "rfstatus") == 0)
  {
    const char *nameFilter = params["name"] | nullptr;
    const char *idFilter = params["id"] | nullptr;
    if (nameFilter || idFilter)
    {
      // Find specific tracked source by id (wins) or name
      for (int i = 0; i < MAX_RF_STATUS_SOURCES; i++)
      {
        if (!rfStatusSources[i].active || !rfStatusSources[i].tracked)
          continue;
        if (!rfStatusSourceMatches(i, nameFilter, idFilter))
          continue;
        JsonObject obj = response["rfstatus"].to<JsonObject>();
        char idStr[10];
        snprintf(idStr, sizeof(idStr), "%02X:%02X:%02X",
                 rfStatusSources[i].id[0], rfStatusSources[i].id[1], rfStatusSources[i].id[2]);
        obj["id"] = idStr;
        obj["name"] = rfStatusSources[i].name;
        obj["lastSeen"] = static_cast<int32_t>(rfStatusSources[i].lastSeen);
        JsonObject data = obj["data"].to<JsonObject>();
        if (xSemaphoreTake(rfStatusMutex, pdMS_TO_TICKS(100)) == pdTRUE)
        {
          for (const auto &m : rfStatusSources[i].measurements31D9)
          {
            if (m.type == ithoDeviceMeasurements::is_int)
              data[m.name] = m.value.intval;
            else if (m.type == ithoDeviceMeasurements::is_float)
              data[m.name] = m.value.floatval;
            else if (m.type == ithoDeviceMeasurements::is_string)
              data[m.name] = m.value.stringval;
          }
          for (const auto &m : rfStatusSources[i].measurements31DA)
          {
            if (m.type == ithoDeviceMeasurements::is_int)
              data[m.name] = m.value.intval;
            else if (m.type == ithoDeviceMeasurements::is_float)
              data[m.name] = m.value.floatval;
            else if (m.type == ithoDeviceMeasurements::is_string)
              data[m.name] = m.value.stringval;
          }
          for (const auto &m : rfStatusSources[i].measurements10D0)
          {
            if (m.type == ithoDeviceMeasurements::is_int)
              data[m.name] = m.value.intval;
            else if (m.type == ithoDeviceMeasurements::is_float)
              data[m.name] = m.value.floatval;
            else if (m.type == ithoDeviceMeasurements::is_string)
              data[m.name] = m.value.stringval;
          }
          xSemaphoreGive(rfStatusMutex);
        }
        response.add(obj);
        return ApiResponse::status::SUCCESS;
      }
      response["rfstatus"] = "source not found";
      return ApiResponse::status::FAIL;
    }
    else
    {
      JsonObject obj = response["rfstatus"].to<JsonObject>();
      getRFStatusJSON(obj, -1, true);
      response.add(obj);
      return ApiResponse::status::SUCCESS;
    }
  }
  else if (strcmp(value, "lastcmd") == 0)
  {
    JsonObject obj = response["lastcmd"].to<JsonObject>();

    getLastCMDinfoJSON(obj);

    response.add(obj);

    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "remotesinfo") == 0)
  {
    JsonObject obj = response["remotesinfo"].to<JsonObject>();

    getRemotesInfoJSON(obj);

    response.add(obj);

    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "vremotesinfo") == 0)
  {
    JsonObject obj = response.as<JsonObject>();
    virtualRemotes.get(obj, value);
    response.add(obj);

    return ApiResponse::status::SUCCESS;
  }

  response["failreason"] = "invalid get value, options: currentspeed, deviceinfo, queue, ithostatus, rfstatus, lastcmd, remotesinfo, vremotesinfo";
  return ApiResponse::status::FAIL;
}

ApiResponse::api_response_status_t processGetsettingCommands(JsonObject params, JsonDocument &response)
{
  const char *value = params["getsetting"];

  if (value == nullptr)
    return ApiResponse::status::CONTINUE;

  response["cmdkey"] = "getsetting";
  response["cmdval"] = value;

  const std::string str = value;

  unsigned long idx;
  try
  {
    size_t pos;
    idx = std::stoul(str.c_str(), &pos);

    if (pos != str.size())
    {
      throw std::invalid_argument("extra characters after index number");
    }
  }
  catch (const std::invalid_argument &ia)
  {
    response["code"] = 400;
    std::string err = "Invalid index argument: ";
    err += ia.what();
    response["failreason"] = err;
    return ApiResponse::status::FAIL;
  }
  catch (const std::out_of_range &oor)
  {
    response["code"] = 400;
    response["failreason"] = "Index out of range";
    return ApiResponse::status::FAIL;
  }

  if (ithoSettingsArray == nullptr)
  {
    response["code"] = 400;
    response["failreason"] = "The Itho settings array is NULL";
    return ApiResponse::status::FAIL;
  }

  if (idx >= currentIthoSettingsLength())
  {
    response["code"] = 400;
    response["failreason"] = "The setting index is invalid";
    return ApiResponse::status::FAIL;
  }

  resultPtr2410 = nullptr;
  // Get the settings directly instead of scheduling them, that way we can
  // present the up-to-date settings in the response.
  resultPtr2410 = sendQuery2410(idx, false);

  ithoSettings *setting = &ithoSettingsArray[idx];
  double cur = 0.0;
  double min = 0.0;
  double max = 0.0;

  if (resultPtr2410 == nullptr)
  {
    response["message"] = "The I2C command failed";
    return ApiResponse::status::ERROR;
  }

  if (!decodeQuery2410(resultPtr2410, setting, &cur, &min, &max))
  {
    response["message"] = "Failed to decode the setting's value";
    return ApiResponse::status::ERROR;
  }
  else
  {
    response["label"] = getSettingLabel(idx);
    response["current"] = cur;
    response["minimum"] = min;
    response["maximum"] = max;

    return ApiResponse::status::SUCCESS;
  }

  response["code"] = 400;
  response["failreason"] = "invalid getsetting value, must be a valid setting index number";
  return ApiResponse::status::FAIL;
}

ApiResponse::api_response_status_t processSetsettingCommands(JsonObject params, JsonDocument &response)
{
  const char *value = params["setsetting"];

  if (value == nullptr)
    return ApiResponse::status::CONTINUE;

  response["cmdkey"] = "setsetting";

  if (systemConfig.api_settings == 0)
  {
    response["code"] = 403;
    response["failreason"] = "The settings API is disabled";
    return ApiResponse::status::FAIL;
  }

  const char *val_param = params["value"];

  if (val_param == nullptr)
  {
    response["code"] = 400;
    response["failreason"] = "The 'value' parameter is required";
    return ApiResponse::status::FAIL;
  }

  response["newvalue"] = val_param;

  if (ithoSettingsArray == nullptr)
  {
    response["code"] = 400;
    response["failreason"] = "The Itho settings array is NULL";
    return ApiResponse::status::FAIL;
  }

  response["cmdval"] = value;

  const std::string str = value;

  unsigned long idx;
  try
  {
    size_t pos;
    idx = std::stoul(str, &pos);

    if (pos != str.size())
    {
      throw std::invalid_argument("extra characters after index number");
    }
  }
  catch (const std::invalid_argument &ia)
  {
    response["code"] = 400;
    std::string err = "Invalid index argument: ";
    err += ia.what();
    response["failreason"] = err;
    return ApiResponse::status::FAIL;
  }
  catch (const std::out_of_range &oor)
  {
    response["code"] = 400;
    response["failreason"] = "Index out of range";
    return ApiResponse::status::FAIL;
  }

  response["idx"] = idx;

  if (idx >= currentIthoSettingsLength())
  {
    response["code"] = 400;
    response["failreason"] = "The setting index is invalid";
    return ApiResponse::status::FAIL;
  }

  JsonArray arr = systemConfig.api_settings_activated.as<JsonArray>();
  bool allowed = false;
  if (arr.size() > 0)
  {
    for (JsonVariant el : arr)
    {
      if (el.as<unsigned long>() == idx)
        allowed = true;
    }
  }

  if (!allowed)
  {
    response["code"] = 400;
    response["failreason"] = "The setting index is not in the allowed list";
    return ApiResponse::status::FAIL;
  }

  ithoSettings *setting = &ithoSettingsArray[idx];

  double cur = 0.0;
  double min = 0.0;
  double max = 0.0;

  resultPtr2410 = nullptr;
  // Get the settings directly instead of scheduling them, that way we can
  // present the up-to-date settings in the response.
  resultPtr2410 = sendQuery2410(idx, false);

  if (resultPtr2410 == nullptr)
  {
    response["message"] = "The I2C command failed";
    response["code"] = 503; // temporary, the client can retry (#390)
    return ApiResponse::status::ERROR;
  }

  if (!decodeQuery2410(resultPtr2410, setting, &cur, &min, &max))
  {
    response["message"] = "Failed to decode the setting's value";
    return ApiResponse::status::ERROR;
  }

  response["minimum"] = min;
  response["maximum"] = max;

  const std::string new_val_str = val_param;

  int32_t new_val = 0;
  int32_t new_ival = 0;
  float new_dval = 0.0;

  if (setting->type == ithoSettings::is_int)
  {
    response["type"] = "int";
    try
    {
      size_t pos;
      new_ival = std::stoul(new_val_str, &pos);

      if (pos != new_val_str.size())
      {
        throw std::invalid_argument("extra characters after new setting value");
      }
    }
    catch (const std::invalid_argument &ia)
    {
      response["code"] = 400;
      std::string err = "Invalid setting value argument: ";
      err += ia.what();
      response["failreason"] = err;
      return ApiResponse::status::FAIL;
    }
    catch (const std::out_of_range &oor)
    {
      response["code"] = 400;
      response["failreason"] = "Setting value out of range";
      return ApiResponse::status::FAIL;
    }
    if (new_ival < min || new_ival > max)
    {
      response["code"] = 400;
      response["failreason"] = "The specified setting value falls outside of the allowed range";
      return ApiResponse::status::FAIL;
    }
    new_val = new_ival;
  }
  else if (setting->type == ithoSettings::is_float)
  {
    response["type"] = "float";
    try
    {
      new_dval = std::stod(new_val_str);
    }
    catch (const std::invalid_argument &ia)
    {
      response["code"] = 400;
      std::string err = "Invalid setting value argument: ";
      err += ia.what();
      response["failreason"] = err;
      return ApiResponse::status::FAIL;
    }
    catch (const std::out_of_range &oor)
    {
      response["code"] = 400;
      response["failreason"] = "Setting value out of range";
      return ApiResponse::status::FAIL;
    }

    if (new_dval < min || new_dval > max)
    {
      response["code"] = 400;
      response["failreason"] = "The specified value falls outside of the allowed range";
      return ApiResponse::status::FAIL;
    }
    float dval = new_dval * setting->divider;

    switch (ithoSettingsArray[idx].length)
    {
    case 1:
      new_val = static_cast<int32_t>(static_cast<int8_t>(dval));
      break;
    case 2:
      new_val = static_cast<int32_t>(static_cast<int16_t>(dval));
      break;
    default:
      new_val = static_cast<int32_t>(dval);
      break;
    }
  }
  else
  {
    response["failreason"] = "Setting type unknown";
    return ApiResponse::status::FAIL;
  }

  // response to not return until the settings are up to date (this is also
  // easier to work with).
  if (setSetting2410(idx, new_val, true))
  {
    response["previous"] = cur;
    return ApiResponse::status::SUCCESS;
  }
  else
  {
    response["message"] = "The I2C command failed";
    return ApiResponse::status::ERROR;
  }

  response["code"] = 400;
  response["failreason"] = "invalid setsetting value, must be a valid setting index with a value parameter";
  return ApiResponse::status::FAIL;
}

ApiResponse::api_response_status_t processCommand(JsonObject params, JsonDocument &response)
{
  const char *value = params["command"];

  if (value == nullptr)
    return ApiResponse::status::CONTINUE;

  response["cmdkey"] = "command";
  response["cmdvalue"] = value;
  uint16_t duration = params["duration"].is<const char *>() ? strtoul(params["duration"], NULL, 10) : params["duration"] | 0;
  if (duration > 0)
    response["duration"] = duration;
  if (systemConfig.itho_pwm2i2c != 1)
  {
    response["code"] = 400;
    response["failreason"] = "pwm2i2c protocol not enabled";
    return ApiResponse::status::FAIL;
  }
  else if (currentIthoDeviceID() != 0x4 && currentIthoDeviceID() != 0x14 && currentIthoDeviceID() != 0x1B && currentIthoDeviceID() != 0x1C && currentIthoDeviceID() != 0x1D) // CVE, HRU150 or HRU200 are the only devices that support the pwm2i2c command
  {
    response["code"] = 400;
    char failReason[100]{};
    snprintf(failReason, sizeof(failReason), "device (type: %02X) does not support pwm2i2c commands, use virtual remote instead", currentIthoDeviceID());
    response["failreason"] = failReason;
    return ApiResponse::status::FAIL;
  }
  if (systemConfig.itho_vremoteapi)
  {
    response["cmdtype"] = "i2c_cmd, idx defaulted to 0";
    const char *failreason = "command failed";
    if (!ithoI2CCommand(0, value, HTMLAPI, duration, &failreason))
    {
      response["failreason"] = failreason;
      return ApiResponse::status::FAIL;
    }
    response["result"] = "cmd added to i2c queue";
    return ApiResponse::status::SUCCESS;
  }
  else
  {
    response["cmdtype"] = "pwm2i2c_cmd";
    if (ithoExecCommand(value, HTMLAPI, duration))
    {
      response["result"] = "pwm2i2c command executed";
      return ApiResponse::status::SUCCESS;
    }
    else
    {
      response["code"] = 400;
      response["failreason"] = "pwm2i2c command failed to execute";
      return ApiResponse::status::FAIL;
    }
  }

  response["code"] = 400;
  response["failreason"] = "invalid setsetting value, must be a valid setting index number with a value parameter";
  return ApiResponse::status::FAIL;
}

/*
api.html?setrfremote=1&setting=setrfdevicedestid&settingvalue=96,C8,B6
*/
ApiResponse::api_response_status_t processSetRFremote(JsonObject params, JsonDocument &response)
{
  const char *setrfremote = params["setrfremote"];
  const char *setting = params["setting"];
  const char *settingvalue = params["settingvalue"];

  if (setrfremote == nullptr)
    return ApiResponse::status::CONTINUE;

  response["cmdkey"] = "setrfremote";
  response["settingvalue"] = settingvalue;

  uint8_t idx = 0;
  if (setrfremote != nullptr)
    idx = strtoul(setrfremote, NULL, 10);

  response["idx"] = idx;

  if (idx >= remotes.getMaxRemotes())
  {
    response["failreason"] = "remote index number higher than configured number of remotes";
    return ApiResponse::status::FAIL;
  }

  if (settingvalue == nullptr)
  {
    response["code"] = 400;
    response["failreason"] = "param settingvalue not present";
    return ApiResponse::status::FAIL;
  }
  if (setting == nullptr)
  {
    response["code"] = 400;
    response["failreason"] = "param setting not present";
    return ApiResponse::status::FAIL;
  }

  if (strcmp("setrfdevicebidirectional", setting) == 0)
  {
    if (strcmp(settingvalue, "true") == 0)
    {
      rfManager.radio.setRFDeviceBidirectional(idx, true);
      response["result"] = "setRFDeviceBidirectional to true";
      response["check"] = rfManager.radio.getRFDeviceBidirectional(idx);
    }
    else
    {
      rfManager.radio.setRFDeviceBidirectional(idx, false);
      response["result"] = "setRFDeviceBidirectional to false";
      response["check"] = rfManager.radio.getRFDeviceBidirectional(idx);
    }
    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp("setrfdevicesourceid", setting) == 0 || strcmp("setrfdevicedestid", setting) == 0)
  {
    std::vector<int> id = parseHexString(settingvalue);

    if (id.size() != 3)
    {
      response["code"] = 400;
      response["failreason"] = "ID string should be 3 HEX decimals long formatted like: 3A,D1,FD";
      return ApiResponse::status::FAIL;
    }
    if (strcmp("setrfdevicesourceid", setting) == 0)
    {
      rfManager.radio.updateSourceID(static_cast<uint8_t>(id[0]), static_cast<uint8_t>(id[1]), static_cast<uint8_t>(id[2]), idx);
      response["result"] = "source ID updated";
      response["check"] = rfManager.radio.getSourceID(idx);
    }
    else
    {
      rfManager.radio.updateDestinationID(static_cast<uint8_t>(id[0]), static_cast<uint8_t>(id[1]), static_cast<uint8_t>(id[2]), idx);
      // Also persist so the value survives a reboot and the Update
      // path on the RF Devices page (which calls updateRFDevice and
      // would otherwise wipe the runtime destinationID back to the
      // slot's own source).
      remotes.updateRemoteDestID(idx, static_cast<uint8_t>(id[0]), static_cast<uint8_t>(id[1]), static_cast<uint8_t>(id[2]));
      saveRemotesflag = true;
      response["result"] = "destination ID updated";
      response["check"] = rfManager.radio.getDestinationID(idx);
    }

    return ApiResponse::status::SUCCESS;
  }

  response["code"] = 400;
  response["failreason"] = "invalid setting, options: setrfdevicebidirectional, setrfdevicesourceid, setrfdevicedestid";
  return ApiResponse::status::FAIL;
}

ApiResponse::api_response_status_t processRFremoteCommands(JsonObject params, JsonDocument &response)
{
  const char *rfremotecmd = params["rfremotecmd"];
  const char *rfremoteindex = params["rfremoteindex"];

  if (rfremotecmd == nullptr)
    return ApiResponse::status::CONTINUE;

  response["cmdkey"] = "rfremotecmd";
  response["cmdvalue"] = rfremotecmd;
  response["rfremoteindex"] = rfremoteindex;

  uint8_t idx = 0;
  if (rfremoteindex != nullptr)
    idx = strtoul(rfremoteindex, NULL, 10);

  response["idx"] = idx;

  if (idx >= remotes.getMaxRemotes())
  {
    response["failreason"] = "remote index number higher than configured number of remotes";
    return ApiResponse::status::FAIL;
  }

  const char *failreason = "rf command failed";
  uint16_t duration = params["duration"].is<const char *>() ? strtoul(params["duration"], NULL, 10) : params["duration"] | 0;
  if (duration > 0)
    response["duration"] = duration;
  if (ithoExecRFCommand(idx, rfremotecmd, HTMLAPI, &failreason, duration))
  {
    response["result"] = "rf command executed";
    return ApiResponse::status::SUCCESS;
  }

  response["code"] = 400;
  response["failreason"] = failreason;
  return ApiResponse::status::FAIL;
}

ApiResponse::api_response_status_t processRFCO2Command(JsonObject params, JsonDocument &response)
{
  const char *rfco2 = params["rfco2"];
  const char *rfremoteindex = params["rfremoteindex"];

  if (rfco2 == nullptr)
    return ApiResponse::status::CONTINUE;

  response["cmdkey"] = "rfco2";
  response["cmdvalue"] = rfco2;

  uint8_t idx = 0;
  if (rfremoteindex != nullptr)
    idx = strtoul(rfremoteindex, NULL, 10);

  response["idx"] = idx;

  uint16_t co2level = strtoul(rfco2, NULL, 10);

  if (ithoSendRFCO2(idx, co2level, HTMLAPI))
  {
    response["result"] = "rf co2 value sent";
    return ApiResponse::status::SUCCESS;
  }
  else
  {
    response["failreason"] = "rf co2 send failed - remote must be RFT CO2 type";
    return ApiResponse::status::FAIL;
  }
}

ApiResponse::api_response_status_t processRFDemandCommand(JsonObject params, JsonDocument &response)
{
  const char *rfdemand = params["rfdemand"];
  const char *rfremoteindex = params["rfremoteindex"];
  const char *rfzone = params["rfzone"];

  if (rfdemand == nullptr)
    return ApiResponse::status::CONTINUE;

  response["cmdkey"] = "rfdemand";
  response["cmdvalue"] = rfdemand;

  uint8_t idx = 0;
  if (rfremoteindex != nullptr)
    idx = strtoul(rfremoteindex, NULL, 10);

  uint8_t zone = 0;
  if (rfzone != nullptr)
    zone = strtoul(rfzone, NULL, 10);

  response["idx"] = idx;
  response["zone"] = zone;

  uint8_t demand = strtoul(rfdemand, NULL, 10);

  if (ithoSendRFDemand(idx, demand, zone, HTMLAPI))
  {
    response["result"] = "rf demand sent";
    return ApiResponse::status::SUCCESS;
  }
  else
  {
    response["failreason"] = "rf demand send failed - remote must be RFT CO2 or RFT RV type";
    return ApiResponse::status::FAIL;
  }
}

ApiResponse::api_response_status_t processVremoteCommands(JsonObject params, JsonDocument &response)
{
  const char *vremotecmd = params["vremote"];

  if (vremotecmd == nullptr)
  {
    vremotecmd = params["vremotecmd"];
  }
  else
  {
    response["cmdkey"] = "vremote";
  }

  if (vremotecmd == nullptr)
    return ApiResponse::status::CONTINUE;
  else
    response["cmdkey"] = "vremotecmd";

  response["cmdvalue"] = vremotecmd;

  const char *vremoteindex = params["vremoteindex"];
  const char *vremotename = params["vremotename"];
  uint16_t duration = params["duration"].is<const char *>() ? strtoul(params["duration"], NULL, 10) : params["duration"] | 0;
  if (duration > 0)
    response["duration"] = duration;
  const char *failreason = "vremote command failed";
  if (vremoteindex == nullptr && vremotename == nullptr)
  {
    // no index or name, valback to index 0
    response["cmdtype"] = "i2c_cmd, idx defaulted to 0";
    if (!ithoI2CCommand(0, vremotecmd, HTMLAPI, duration, &failreason))
    {
      response["failreason"] = failreason;
      return ApiResponse::status::FAIL;
    }
    response["result"] = "cmd added to i2c queue";
    return ApiResponse::status::SUCCESS;
  }
  else
  {
    // exec command for specific vremote
    int index = -1;
    if (vremoteindex != nullptr)
    {
      if (strcmp(vremoteindex, "0") == 0)
      {
        index = 0;
      }
      else
      {
        index = atoi(vremoteindex);
        if (index == 0)
          index = -1;
      }
    }
    if (vremotename != nullptr)
    {
      response["vremotename"] = vremotename;
      index = virtualRemotes.getRemoteIndexbyName(vremotename);
      if (index == -1)
      {
        response["failreason"] = "vremotename empty or unknown";
        return ApiResponse::status::FAIL;
      }
    }
    if (index >= virtualRemotes.getMaxRemotes())
    {
      response["failreason"] = "remote index number higher than configured number of remotes";
      return ApiResponse::status::FAIL;
    }
    if (index == -1)
    {
      response["failreason"] = "index could not parsed";
      return ApiResponse::status::FAIL;
    }
    else
    {
      response["cmdtype"] = "i2c_cmd vremote";
      response["index"] = index;

      if (!ithoI2CCommand(index, vremotecmd, HTMLAPI, duration, &failreason))
      {
        response["failreason"] = failreason;
        return ApiResponse::status::FAIL;
      }
      response["result"] = "cmd added to i2c queue";
      return ApiResponse::status::SUCCESS;
    }
  }

  response["code"] = 400;
  response["failreason"] = "invalid vremotecmd value, options: away, low, medium, high, timer1, timer2, timer3, join, leave, auto, autonight, cook30, cook60";
  return ApiResponse::status::FAIL;
}
ApiResponse::api_response_status_t processPWMSpeedTimerCommands(JsonObject params, JsonDocument &response)
{
  const char *speed = params["speed"];
  const char *timer = params["timer"];

  if (speed == nullptr && timer == nullptr)
    return ApiResponse::status::CONTINUE;

  bool cmd_result = false;
  if (speed != nullptr && timer != nullptr)
  {
    response["cmdkey"] = "speed&timer";
    response["valspeed"] = speed;
    response["valtimer"] = timer;
    response["cmdtype"] = "pwm2i2c_cmd";
    cmd_result = ithoSetSpeedTimer(speed, timer, HTMLAPI);
  }
  else if (speed != nullptr && timer == nullptr)
  {
    response["cmdkey"] = "speed";
    response["valspeed"] = speed;
    cmd_result = ithoSetSpeed(speed, HTMLAPI);
  }
  else if (timer != nullptr && speed == nullptr)
  {
    response["cmdkey"] = "timer";
    response["valtimer"] = timer;
    cmd_result = ithoSetTimer(timer, HTMLAPI);
  }
  if (cmd_result)
  {
    response["result"] = "pwm2i2c command executed";
    return ApiResponse::status::SUCCESS;
  }
  else
  {
    response["code"] = 400;
    response["failreason"] = "pwm2i2c command out of range";
    return ApiResponse::status::FAIL;
  }

  response["code"] = 400;
  response["failreason"] = "invalid speed/timer value, speed must be 0-255 and timer 0-65535";
  return ApiResponse::status::FAIL;
}
ApiResponse::api_response_status_t processi2csnifferCommands(JsonObject params, JsonDocument &response)
{
  const char *value = params["i2csniffer"];

  if (value == nullptr)
    return ApiResponse::status::CONTINUE;

  response["cmdkey"] = "i2csniffer";
  response["cmdvalue"] = value;

  auto *sg = static_cast<i2c_safe_guard_t *>(i2cManager.safe_guard);
  if (strcmp(value, "on") == 0)
  {
    i2cSnifferEnable();
    sg->sniffer_enabled = true;
    sg->sniffer_web_enabled = true;
    response["result"] = "i2csniffer enabled";
    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "off") == 0)
  {
    i2cSnifferDisable();
    sg->sniffer_enabled = false;
    sg->sniffer_web_enabled = false;
    response["result"] = "i2csniffer disabled";
    return ApiResponse::status::SUCCESS;
  }

  response["code"] = 400;
  response["failreason"] = "invalid i2csniffer value, options: on, off";
  return ApiResponse::status::FAIL;
}

ApiResponse::api_response_status_t processDebugCommands(JsonObject params, JsonDocument &response)
{
  const char *value = params["debug"];

  if (value == nullptr)
    return ApiResponse::status::CONTINUE;

  response["cmdkey"] = "debug";
  response["cmdvalue"] = value;

  if (strcmp(value, "level0") == 0)
  {
    setRFdebugLevel(0);
    response["result"] = "rf debug level0 set";
    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "level1") == 0)
  {
    setRFdebugLevel(1);
    response["result"] = "rf debug level1 set";
    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "level2") == 0)
  {
    setRFdebugLevel(2);
    response["result"] = "rf debug level2 set";
    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "level3") == 0)
  {
    setRFdebugLevel(3);
    response["result"] = "rf debug level3 set";
    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "legacyrx_on") == 0 || strcmp(value, "legacyrx_loose") == 0 || strcmp(value, "legacyrx_off") == 0)
  {
    const uint8_t cmd = strcmp(value, "legacyrx_on") == 0 ? 1 : (strcmp(value, "legacyrx_loose") == 0 ? 5 : 2);
    if (!legacyRFRequest(cmd, nullptr, 0, 0))
    {
      response["code"] = 409;
      response["failreason"] = "previous legacy RF request still pending";
      return ApiResponse::status::FAIL;
    }
    response["result"] = cmd == 2 ? "legacy RF receive off" : (cmd == 5 ? "legacy RF loose receive on" : "legacy RF receive on");
    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "rssiscan") == 0)
  {
    const int seconds = params["repeats"] | 20; // repeats carries the scan duration
    if (seconds < 1 || seconds > 60 || !legacyRFRequest(4, nullptr, 0, seconds))
    {
      response["code"] = 400;
      response["failreason"] = "repeats (seconds) 1-60, or a previous request is still pending";
      return ApiResponse::status::FAIL;
    }
    response["result"] = "rssi scan started";
    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "legacytx") == 0)
  {
    // data: hex bytes like AA,AA,AA,AD,... sent as-is at the legacy modem settings
    const char *data = params["data"] | "";
    std::vector<int> bytes = parseHexString(data);
    const int repeats = params["repeats"] | 1;
    if (bytes.empty() || bytes.size() > 64 || repeats < 1 || repeats > 10)
    {
      response["code"] = 400;
      response["failreason"] = "data: 1-64 hex bytes like AA,AA,AD; repeats: 1-10";
      return ApiResponse::status::FAIL;
    }
    uint8_t buf[64];
    for (size_t i = 0; i < bytes.size(); i++)
      buf[i] = static_cast<uint8_t>(bytes[i]);
    if (!legacyRFRequest(3, buf, bytes.size(), repeats))
    {
      response["code"] = 409;
      response["failreason"] = "previous legacy RF request still pending";
      return ApiResponse::status::FAIL;
    }
    response["result"] = "legacy RF frame queued";
    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "rfrq") == 0)
  {
    // dest: "A7,FC,4D"; opcode: "2401"; data: payload hex bytes (optional, default 00); repeats 1-5
    std::vector<int> dest = parseHexString(params["dest"] | "");
    std::vector<int> op = parseHexString(params["opcode"] | "");
    std::vector<int> payload = parseHexString(params["data"] | "00");
    std::vector<int> src = parseHexString(params["src"] | "21,42,63"); // default: the add-on's own id
    const int repeats = params["repeats"] | 1;
    if (src.size() != 3 || dest.size() != 3 || op.size() != 2 || payload.empty() || payload.size() > 48 || repeats < 1 || repeats > 5)
    {
      response["code"] = 400;
      response["failreason"] = "src, dest: 3 hex bytes; opcode: 2 hex bytes; data: 1-48 hex bytes; repeats: 1-5";
      return ApiResponse::status::FAIL;
    }
    uint8_t buf[64];
    uint8_t n = 0;
    for (int b : src)
      buf[n++] = static_cast<uint8_t>(b);
    for (int b : dest)
      buf[n++] = static_cast<uint8_t>(b);
    for (int b : op)
      buf[n++] = static_cast<uint8_t>(b);
    buf[n++] = static_cast<uint8_t>(payload.size());
    for (int b : payload)
      buf[n++] = static_cast<uint8_t>(b);
    if (!legacyRFRequest(6, buf, n, repeats))
    {
      response["code"] = 409;
      response["failreason"] = "previous RF request still pending";
      return ApiResponse::status::FAIL;
    }
    response["result"] = "RQ queued";
    return ApiResponse::status::SUCCESS;
  }
  else if (strcmp(value, "reboot") == 0)
  {
    if (systemConfig.api_reboot == 0)
    {
      response["code"] = 403;
      response["failreason"] = "reboot via API is disabled, enable it in system settings";
      return ApiResponse::status::FAIL;
    }
    logMessagejson("Reboot requested", WEBINTERFACE);
    response["result"] = "reboot requested";
    shouldReboot = true;
    return ApiResponse::status::SUCCESS;
  }

  response["code"] = 400;
  response["failreason"] = "invalid debug value, options: level0, level1, level2, level3, legacyrx_on, legacyrx_loose, legacyrx_off, legacytx, rssiscan, reboot";
  return ApiResponse::status::FAIL;
}

// Parses a temperature given as number or string, in degrees C with decimals.
// Values outside -100..100 are rejected: they are more likely a mistake than weather.
static bool parseOutsideTemp(JsonVariant v, const char *name, float &out, JsonDocument &response)
{
  bool ok = false;
  if (v.is<const char *>())
  {
    const char *str = v.as<const char *>();
    char *end = nullptr;
    out = strtof(str, &end);
    ok = str != nullptr && end != str && *end == '\0';
  }
  else if (v.is<float>())
  {
    out = v.as<float>();
    ok = true;
  }
  if (!ok)
  {
    response["code"] = 400;
    response["failreason"] = std::string("invalid ") + name + ", give a temperature in degrees C";
    return false;
  }
  if (out <= -100.0f || out >= 100.0f)
  {
    response["code"] = 400;
    response["failreason"] = std::string(name) + " must be between -100 and 100 C";
    return false;
  }
  return true;
}

// Sends the outside temperature to a heat pump (CE30). "outside_temp" is the value the unit
// keeps; "temporary_outside_temp" with "valid_until" (unix time) overrides it until that time.
// Without a temporary value the message says "not set" for it. Shared by REST and MQTT.
ApiResponse::api_response_status_t processSetOutsideTemperature(JsonObject params, JsonDocument &response, bool updateweb)
{
  if (params["outside_temp"].isNull())
    return ApiResponse::status::CONTINUE;

  response["cmdkey"] = "outside_temp";

  float temp = 0;
  if (!parseOutsideTemp(params["outside_temp"], "outside_temp", temp, response))
    return ApiResponse::status::FAIL;
  response["cmdvalue"] = temp;

  uint16_t temporary = 0x7FFF; // not set
  uint32_t valid_until = 0;
  if (!params["temporary_outside_temp"].isNull())
  {
    float temporary_temp = 0;
    if (!parseOutsideTemp(params["temporary_outside_temp"], "temporary_outside_temp", temporary_temp, response))
      return ApiResponse::status::FAIL;
    valid_until = params["valid_until"].as<uint32_t>();
    if (valid_until == 0)
    {
      response["code"] = 400;
      response["failreason"] = "valid_until (unix time) is required with temporary_outside_temp";
      return ApiResponse::status::FAIL;
    }
    temporary = static_cast<uint16_t>(static_cast<int16_t>(lroundf(temporary_temp * 100)));
    response["temporary_outside_temp"] = temporary_temp;
    response["valid_until"] = valid_until;
  }

  setSettingCE30(temporary, static_cast<uint16_t>(static_cast<int16_t>(lroundf(temp * 100))), valid_until, updateweb);
  return ApiResponse::status::SUCCESS;
}

// Records a cleaned or replaced filter on an HRU 300 ECO ("filter_reset").
// Success means the reset is started, the result is on MQTT <base>/filterreset.
ApiResponse::api_response_status_t processFilterReset(JsonObject params, JsonDocument &response)
{
  if (params["filter_reset"].isNull())
    return ApiResponse::status::CONTINUE;

  const char *name = params["filter_reset"] | "";
  response["cmdkey"] = "filter_reset";
  response["cmdvalue"] = name;
  response["code"] = 400;

  i2csvc::FilterAction action;
  if (systemConfig.itho_4f33 != 1)
    response["failreason"] = "filter reset is off in the system settings";
  else if (currentIthoDeviceGroup() != 0x07 || currentIthoDeviceID() != 0x01)
    response["failreason"] = "only for HRU 300 ECO";
  else if (!i2csvc::parseFilterAction(name, action))
    response["failreason"] = "unknown filter_reset, options: cleaned, replaced";
  else if (!filterResetStart(action))
    response["failreason"] = "a filter reset is running or ended less than a minute ago";
  else
  {
    response.remove("code");
    return ApiResponse::status::SUCCESS;
  }
  return ApiResponse::status::FAIL;
}
