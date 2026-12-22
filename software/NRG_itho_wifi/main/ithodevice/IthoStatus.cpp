#include "IthoDevice.h"
#include "devices/error_info_labels.h"
#include "cc1101/rf_filter_status.h"
#include "devices/hru250_300.h"
#include "devices/wpu.h"
#include "i2c_service.h"

#include "globals.h"
#include "sys_log.h"
#include <ArduinoJson.h>

extern bool updateMQTTRFStatus;

std::vector<ithoDeviceStatus> ithoStatus;
std::vector<ithoDeviceMeasurements> ithoMeasurements;
std::vector<ithoDeviceMeasurements> ithoInternalMeasurements;
std::vector<ithoDeviceMeasurements> ithoCounters;
SemaphoreHandle_t ithoStatusMutex = xSemaphoreCreateMutex();
SemaphoreHandle_t rfStatusMutex = xSemaphoreCreateMutex();

rfStatusSource rfStatusSources[MAX_RF_STATUS_SOURCES];
volatile int rfSelectedSourceForParsing = -1;

bool i2c_31d9_done = false;

bool itho_internal_hum_temp = false;
float ithoHum = 0;
float ithoTemp = 0;

void sendQueryDevicetype(bool updateweb)
{
  uint8_t command[] = {0x82, 0x80, 0x90, 0xE0, 0x04, 0x00, 0x8A};
  uint8_t i2cbuf[512]{};

  size_t result = sendI2cQuery(command, sizeof(command), i2cbuf, I2C_CMD_QUERY_DEVICE_TYPE);
  // example sendI2cQuery reply: 80 82 90 E0 01 25 00 01 00 1B 39 1B 01 FE FF FF FF FF FF 04 0B 07 E5 43 56 45 2D 52 46 00 00 00 00 00 00 00 00 00 00 00 00 00 00 60

  if (!result)
  {
    if (updateweb)
    {
      updateweb = false;
      i2cDebugResult("Devicetype", "failed");
    }

    return;
  }
  else
  {
    if (updateweb)
    {
      updateweb = false;
      i2cDebugResult("Devicetype", i2csvc::deviceType(&i2cbuf[6], i2cbuf[5]) + " | " + i2cBufToString(i2cbuf, result));
    }
  }

  ithoDeviceGroup = i2cbuf[8];
  ithoDeviceID = i2cbuf[9];
  itho_hwversion = i2cbuf[10];
  itho_fwversion = i2cbuf[11];
  ithoDeviceptr = getDevicePtr(currentIthoDeviceGroup(), currentIthoDeviceID());
  ithoSettingsLength = getSettingsLength(currentIthoDeviceGroup(), currentIthoDeviceID(), currentItho_fwversion());
  restest = true;
}

void sendQueryStatusFormat(bool updateweb)
{

  uint8_t command[] = {0x82, 0x80, 0x24, 0x00, 0x04, 0x00, 0xD6};
  uint8_t i2cbuf[512]{};

  size_t result = sendI2cQuery(&command[0], sizeof(command), &i2cbuf[0], I2C_CMD_QUERY_STATUS_FORMAT);
  // example sendI2cQuery reply: 80 82 A4 00 01 0C 80 10 10 10 00 10 20 10 10 00 92 92 29
  if (!result)
  {
    if (updateweb)
    {
      updateweb = false;
      i2cDebugResult("Status format", "failed");
    }
    return;
  }
  else
  {
    if (updateweb)
    {
      updateweb = false;
      i2cDebugResult("Status format", i2cBufToString(i2cbuf, result));
    }
  }

  if (!(currentItho_fwversion() > 0))
    return;

  // Parse into a local vector first; only swap into the live ithoStatus
  // if parsing actually produced entries. This way a transient empty/partial
  // I2C reply can't wipe a previously-good status format.
  const uint8_t endPos = i2cbuf[5];
  if (endPos == 0)
  {
    D_LOG("I2C: QueryStatusFormat reply has 0 entries, keeping previous status");
    return;
  }

  std::vector<ithoDeviceStatus> parsed;
  parsed.reserve(endPos);
  for (uint8_t i = 0; i < endPos; i++)
  {
    parsed.push_back(ithoDeviceStatus());

    // Assign the label immediately so the vector is never published with an
    // unset (indeterminate) name. sendQueryStatus refreshes these later, but
    // a reader (web/MQTT/HA-discovery) can hit ithoStatus in the window before
    // the first sendQueryStatus runs. labelPos there is 1:1 with this index.
    parsed.back().name = getStatusLabel(i, ithoDeviceptr);

    parsed.back().is_signed = getSignedFromDatatype(i2cbuf[6 + i]);
    parsed.back().length = getLengthFromDatatype(i2cbuf[6 + i]);
    parsed.back().divider = getDividerFromDatatype(i2cbuf[6 + i]);

    if (parsed.back().divider == 1)
    { // integer value
      parsed.back().type = ithoDeviceStatus::is_int;
    }
    else
    {
      parsed.back().type = ithoDeviceStatus::is_float;
    }
    // special cases
    if (i2cbuf[6 + i] == 0xF0)
    {
      // IEEE 754 float
      parsed.back().type = ithoDeviceStatus::is_float;
      parsed.back().length = 4;
      parsed.back().divider = 1;
      parsed.back().is_signed = false;
      parsed.back().ieee_float = true;
    }
    if (i2cbuf[6 + i] == 0x5B)
    {
      // legacy itho: 0x5B -> 0x10
      parsed.back().type = ithoDeviceStatus::is_int;
      parsed.back().length = 2;
      parsed.back().is_signed = false;
    }
  }

  if (xSemaphoreTake(ithoStatusMutex, pdMS_TO_TICKS(500)) == pdTRUE)
  {
    ithoStatusLabelLength = getStatusLabelLength(currentIthoDeviceGroup(), currentIthoDeviceID(), currentItho_fwversion());
    ithoStatus = std::move(parsed);
    xSemaphoreGive(ithoStatusMutex);
  }
  else
  {
    W_LOG("I2C: QueryStatusFormat could not acquire mutex, skipping update");
  }
}

void sendQueryStatus(bool updateweb)
{

  uint8_t command[] = {0x82, 0x80, 0x24, 0x01, 0x04, 0x00, 0xD5};
  uint8_t i2cbuf[512]{};

  size_t result = sendI2cQuery(&command[0], sizeof(command), &i2cbuf[0], I2C_CMD_QUERY_STATUS);
  // example sendI2cQuery reply: 80 82 A4 01 01 17 02 03 2C 03 2E 00 80 07 01 2A 00 00 13 2A 00 00 82 00 2C 11 6C 09 16 A6

  if (!result)
  {
    if (updateweb)
    {
      updateweb = false;
      i2cDebugResult("Status", "failed");
    }
    return;
  }
  else
  {
    if (updateweb)
    {
      updateweb = false;
      i2cDebugResult("Status", i2cBufToString(i2cbuf, result));
    }
  }

  int statusPos = 6; // first byte with status info
  int labelPos = 0;
  if (xSemaphoreTake(ithoStatusMutex, pdMS_TO_TICKS(500)) != pdTRUE)
  {
    W_LOG("I2C: QueryStatus could not acquire mutex, skipping update");
    return;
  }
  if (!ithoStatus.empty())
  {
    for (auto &ithoStat : ithoStatus)
    {
      ithoStat.name = getStatusLabel(labelPos, ithoDeviceptr);
      auto tempVal = 0;
      for (int i = ithoStat.length; i > 0; i--)
      {
        tempVal |= i2cbuf[statusPos + (ithoStat.length - i)] << ((i - 1) * 8);
      }

      ithoStatusUpdateField(ithoStat, tempVal, fanSensorErrors.begin()->second);
      statusPos += ithoStat.length;

      if (!ithoStat.error && systemConfig.syssht30 == 0)
      {
        if (ithoStatusIsHumidity(ithoStat.name))
        {
          ithoHum = ithoStat.value.floatval;
          itho_internal_hum_temp = true;
        }
        if (ithoStatusIsTemperature(ithoStat.name))
        {
          ithoTemp = ithoStat.value.floatval;
          itho_internal_hum_temp = true;
        }
      }

      labelPos++;
    }
  }
  xSemaphoreGive(ithoStatusMutex);
}

// Helper function to add single byte measurement
static void addSingleByteMeasurement(const char *label, const uint8_t *i2cbuf, int offset, uint8_t errorThreshold, const std::map<uint8_t, const char *> &errorMap, bool isFloat = false, float divider = 1.0f)
{
  ithoMeasurements.push_back(ithoDeviceMeasurements());
  ithoMeasurements.back().name = label;

  if (i2cbuf[offset] > errorThreshold)
  {
    ithoMeasurements.back().type = ithoDeviceMeasurements::is_string;
    auto it = errorMap.find(i2cbuf[offset]);
    if (it != errorMap.end())
      ithoMeasurements.back().value.stringval = it->second;
    else
      ithoMeasurements.back().value.stringval = errorMap.rbegin()->second;
  }
  else if (isFloat)
  {
    ithoMeasurements.back().type = ithoDeviceMeasurements::is_float;
    ithoMeasurements.back().value.floatval = i2cbuf[offset] / divider;
  }
  else
  {
    ithoMeasurements.back().type = ithoDeviceMeasurements::is_int;
    ithoMeasurements.back().value.intval = i2cbuf[offset];
  }
}

// Helper function to add two-byte measurement
static void addTwoByteMeasurement(const char *label, const uint8_t *i2cbuf, int offset, bool checkError = false, uint8_t errorThreshold = 0x7F, const std::map<uint8_t, const char *> *errorMap = nullptr, bool isFloat = false, float divider = 1.0f)
{
  ithoMeasurements.push_back(ithoDeviceMeasurements());
  ithoMeasurements.back().name = label;

  if (checkError && i2cbuf[offset] >= errorThreshold && errorMap != nullptr)
  {
    ithoMeasurements.back().type = ithoDeviceMeasurements::is_string;
    auto it = errorMap->find(i2cbuf[offset]);
    if (it != errorMap->end())
      ithoMeasurements.back().value.stringval = it->second;
    else
      ithoMeasurements.back().value.stringval = errorMap->rbegin()->second;
  }
  else
  {
    int32_t tempVal = (i2cbuf[offset] << 8) | i2cbuf[offset + 1];
    if (isFloat)
    {
      ithoMeasurements.back().type = ithoDeviceMeasurements::is_float;
      ithoMeasurements.back().value.floatval = tempVal / divider;
    }
    else
    {
      ithoMeasurements.back().type = ithoDeviceMeasurements::is_int;
      ithoMeasurements.back().value.intval = tempVal;
    }
  }
}

// Parameterized helper overloads for RF status parsing (push to target vector instead of global ithoMeasurements)
static void addSingleByteMeasurementTo(std::vector<ithoDeviceMeasurements> &target, const char *label, const uint8_t *buf, int offset, uint8_t errorThreshold, const std::map<uint8_t, const char *> &errorMap, bool isFloat = false, float divider = 1.0f)
{
  target.push_back(ithoDeviceMeasurements());
  target.back().name = label;
  if (buf[offset] > errorThreshold)
  {
    target.back().type = ithoDeviceMeasurements::is_string;
    auto it = errorMap.find(buf[offset]);
    if (it != errorMap.end())
      target.back().value.stringval = it->second;
    else
      target.back().value.stringval = errorMap.rbegin()->second;
  }
  else if (isFloat)
  {
    target.back().type = ithoDeviceMeasurements::is_float;
    target.back().value.floatval = buf[offset] / divider;
  }
  else
  {
    target.back().type = ithoDeviceMeasurements::is_int;
    target.back().value.intval = buf[offset];
  }
}

static void addTwoByteMeasurementTo(std::vector<ithoDeviceMeasurements> &target, const char *label, const uint8_t *buf, int offset, bool checkError = false, uint8_t errorThreshold = 0x7F, const std::map<uint8_t, const char *> *errorMap = nullptr, bool isFloat = false, float divider = 1.0f)
{
  target.push_back(ithoDeviceMeasurements());
  target.back().name = label;
  if (checkError && buf[offset] >= errorThreshold && errorMap != nullptr)
  {
    target.back().type = ithoDeviceMeasurements::is_string;
    auto it = errorMap->find(buf[offset]);
    if (it != errorMap->end())
      target.back().value.stringval = it->second;
    else
      target.back().value.stringval = errorMap->rbegin()->second;
  }
  else
  {
    int32_t tempVal = (buf[offset] << 8) | buf[offset + 1];
    if (isFloat)
    {
      target.back().type = ithoDeviceMeasurements::is_float;
      target.back().value.floatval = tempVal / divider;
    }
    else
    {
      target.back().type = ithoDeviceMeasurements::is_int;
      target.back().value.intval = tempVal;
    }
  }
}

rfStatusSource *findOrAllocRFStatusSource(uint8_t b0, uint8_t b1, uint8_t b2)
{
  for (auto &src : rfStatusSources)
    if (src.active && src.id[0] == b0 && src.id[1] == b1 && src.id[2] == b2)
      return &src;
  for (auto &src : rfStatusSources)
  {
    if (!src.active)
    {
      src.id[0] = b0;
      src.id[1] = b1;
      src.id[2] = b2;
      src.active = true;
      return &src;
    }
  }
  return nullptr;
}

void parseRF31DA(const uint8_t *payload, uint8_t len, uint8_t srcId0, uint8_t srcId1, uint8_t srcId2)
{
  if (len < 2)
    return;
  // payload[0] is the "domain" / zone byte. 0 on single-zone units;
  // non-zero on multi-zone HRUs (Itho DuoZone broadcasts one 31DA per
  // zone with the zone ID here). We used to drop everything non-zero,
  // which made multi-zone HRUs look offline (#366). Now we accept any
  // zone, record it on the source, and let the consumer disambiguate.
  const uint8_t zoneId = payload[0];

  rfStatusSource *src = findOrAllocRFStatusSource(srcId0, srcId1, srcId2);
  if (!src)
    return;
  src->lastZone31DA = zoneId;

  time_t now;
  time(&now);
  src->lastSeen = now;

  // Only parse measurements for tracked or currently-selected sources
  int srcIndex = static_cast<int>(src - &rfStatusSources[0]);
  if (!src->tracked && srcIndex != rfSelectedSourceForParsing)
    return;

  auto dataStart = 1; // skip domain byte
  auto dataLength = len - 1;

  // Skip this frame's update rather than block the RF task if a reader
  // (web/MQTT) is mid-serialization. clear()+push_back stays in place, so
  // no second buffer is allocated.
  if (xSemaphoreTake(rfStatusMutex, pdMS_TO_TICKS(100)) != pdTRUE)
    return;

  src->measurements31DA.clear();
  src->zoneMeasurements31DA = zoneId;

  const int labelLen = 19;
  const char *labels[labelLen];
  for (int i = 0; i < labelLen; i++)
    labels[i] = systemConfig.api_normalize == 0 ? itho31DALabels[i].labelFull : itho31DALabels[i].labelNormalized;

  auto &t = src->measurements31DA;

  if (dataLength > 0)
  {
    addSingleByteMeasurementTo(t, labels[0], payload, 0 + dataStart, 200, fanSensorErrors, false);
    t.push_back(ithoDeviceMeasurements());
    t.back().name = labels[1];
    t.back().type = ithoDeviceMeasurements::is_int;
    t.back().value.intval = payload[1 + dataStart];
  }
  if (dataLength > 1)
    addTwoByteMeasurementTo(t, labels[2], payload, 2 + dataStart, true, 0x7F, &fanSensorErrors2, false);
  if (dataLength > 3)
    addSingleByteMeasurementTo(t, labels[3], payload, 4 + dataStart, 200, fanSensorErrors, false);
  if (dataLength > 4)
    addSingleByteMeasurementTo(t, labels[4], payload, 5 + dataStart, 200, fanSensorErrors, false);
  if (dataLength > 5)
    addTwoByteMeasurementTo(t, labels[5], payload, 6 + dataStart, true, 0x7F, &fanSensorErrors2, true, 100.0f);
  if (dataLength > 7)
    addTwoByteMeasurementTo(t, labels[6], payload, 8 + dataStart, true, 0x7F, &fanSensorErrors2, true, 100.0f);
  if (dataLength > 9)
    addTwoByteMeasurementTo(t, labels[7], payload, 10 + dataStart, true, 0x7F, &fanSensorErrors2, true, 100.0f);
  if (dataLength > 11)
    addTwoByteMeasurementTo(t, labels[8], payload, 12 + dataStart, true, 0x7F, &fanSensorErrors2, true, 100.0f);
  if (dataLength > 13)
    addTwoByteMeasurementTo(t, labels[9], payload, 14 + dataStart, false);
  if (dataLength > 15)
    addSingleByteMeasurementTo(t, labels[10], payload, 16 + dataStart, 200, fanSensorErrors, true, 2.0f);
  if (dataLength > 16)
  {
    t.push_back(ithoDeviceMeasurements());
    t.back().name = labels[11];
    t.back().type = ithoDeviceMeasurements::is_string;
    auto it = fanInfo.find(payload[17 + dataStart] & 0x1F);
    t.back().value.stringval = (it != fanInfo.end()) ? it->second : fanInfo.rbegin()->second;
  }
  if (dataLength > 17)
    addSingleByteMeasurementTo(t, labels[12], payload, 18 + dataStart, 200, fanSensorErrors, true, 2.0f);
  if (dataLength > 18)
    addSingleByteMeasurementTo(t, labels[13], payload, 19 + dataStart, 200, fanSensorErrors, true, 2.0f);
  if (dataLength > 19)
    addTwoByteMeasurementTo(t, labels[14], payload, 20 + dataStart, false);
  if (dataLength > 21)
    addSingleByteMeasurementTo(t, labels[15], payload, 22 + dataStart, 200, fanHeatErrors, true, 2.0f);
  if (dataLength > 22)
    addSingleByteMeasurementTo(t, labels[16], payload, 23 + dataStart, 200, fanHeatErrors, true, 2.0f);
  if (dataLength > 23)
    addTwoByteMeasurementTo(t, labels[17], payload, 24 + dataStart, true, 0x7F, &fanSensorErrors2, true, 100.0f);
  if (dataLength > 25)
    addTwoByteMeasurementTo(t, labels[18], payload, 26 + dataStart, true, 0x7F, &fanSensorErrors2, true, 100.0f);

  xSemaphoreGive(rfStatusMutex);

  if (src->tracked)
    updateMQTTRFStatus = true;
}

void parseRF31D9(const uint8_t *payload, uint8_t len, uint8_t srcId0, uint8_t srcId1, uint8_t srcId2)
{
  if (len < 3)
    return;
  // Same multi-zone domain-byte handling as parseRF31DA. See #366.
  const uint8_t zoneId = payload[0];

  rfStatusSource *src = findOrAllocRFStatusSource(srcId0, srcId1, srcId2);
  if (!src)
    return;
  src->lastZone31D9 = zoneId;

  time_t now;
  time(&now);
  src->lastSeen = now;

  // Only parse measurements for tracked or currently-selected sources
  int srcIndex = static_cast<int>(src - &rfStatusSources[0]);
  if (!src->tracked && srcIndex != rfSelectedSourceForParsing)
    return;

  auto dataStart = 1; // skip domain byte

  if (xSemaphoreTake(rfStatusMutex, pdMS_TO_TICKS(100)) != pdTRUE)
    return;

  src->measurements31D9.clear();
  src->zoneMeasurements31D9 = zoneId;

  if (len == 3)
  { // Orcon short form: 00 00 <mode>, no speed or fault bits
    ithoDeviceMeasurements m{};
    m.name = systemConfig.api_normalize == 0 ? "Fan mode" : "fan-mode";
    m.type = ithoDeviceMeasurements::is_string;
    m.value.stringval = orconFanModeName(payload[2]);
    m.updated = 1;
    src->measurements31D9.push_back(m);
    xSemaphoreGive(rfStatusMutex);
    if (src->tracked)
      updateMQTTRFStatus = true;
    return;
  }

  const int labelLen = 4;
  const char *labels[labelLen];
  for (int i = 0; i < labelLen; i++)
    labels[i] = systemConfig.api_normalize == 0 ? itho31D9Labels[i].labelFull : itho31D9Labels[i].labelNormalized;

  float tempVal = payload[1 + dataStart] / 2.0f;
  src->measurements31D9.push_back({labels[0], ithoDeviceMeasurements::is_float, {.floatval = tempVal}, 1});

  int status = (payload[0 + dataStart] & 0x80) ? 1 : 0;
  src->measurements31D9.push_back({labels[1], ithoDeviceMeasurements::is_int, {.intval = status}, 1});
  status = (payload[0 + dataStart] & 0x40) ? 1 : 0;
  src->measurements31D9.push_back({labels[2], ithoDeviceMeasurements::is_int, {.intval = status}, 1});
  status = (payload[0 + dataStart] & 0x20) ? 1 : 0;
  src->measurements31D9.push_back({labels[3], ithoDeviceMeasurements::is_int, {.intval = status}, 1});

  xSemaphoreGive(rfStatusMutex);

  if (src->tracked)
    updateMQTTRFStatus = true;
}

void parseRF10D0(const uint8_t *payload, uint8_t len, uint8_t srcId0, uint8_t srcId1, uint8_t srcId2)
{
  if (len < rffilter::MIN_STATUS_LEN)
    return;

  rfStatusSource *src = findOrAllocRFStatusSource(srcId0, srcId1, srcId2);
  if (!src)
    return;

  time_t now;
  time(&now);
  src->lastSeen = now;

  // Only parse measurements for tracked or currently-selected sources
  int srcIndex = static_cast<int>(src - &rfStatusSources[0]);
  if (!src->tracked && srcIndex != rfSelectedSourceForParsing)
    return;

  if (xSemaphoreTake(rfStatusMutex, pdMS_TO_TICKS(100)) != pdTRUE)
    return;

  src->measurements10D0.clear();

  const int labelLen = 3;
  const char *labels[labelLen];
  for (int i = 0; i < labelLen; i++)
    labels[i] = systemConfig.api_normalize == 0 ? itho10D0Labels[i].labelFull : itho10D0Labels[i].labelNormalized;

  rffilter::Status st;
  rffilter::decode10D0(payload, len, st);
  for (int i = 0; i < labelLen; i++)
  {
    ithoDeviceMeasurements m{};
    m.name = labels[i];
    m.updated = 1;
    if (!st.field[i].valid)
    {
      m.type = ithoDeviceMeasurements::is_string;
      m.value.stringval = "not available";
    }
    else if (i == 2)
    {
      m.type = ithoDeviceMeasurements::is_float;
      m.value.floatval = st.field[i].value;
    }
    else
    {
      m.type = ithoDeviceMeasurements::is_int;
      m.value.intval = static_cast<int>(st.field[i].value);
    }
    src->measurements10D0.push_back(m);
  }

  xSemaphoreGive(rfStatusMutex);

  if (src->tracked)
    updateMQTTRFStatus = true;
}

void sendQuery31DA(bool updateweb)
{
  uint8_t i2cbuf[512]{};
  size_t result = sendQuery31DA(&i2cbuf[0]);
  // example sendI2cQuery reply: 80 82 B1 DA 01 1D EF 00 7F FF 2C EF 7F FF 7F FF 7F FF 7F FF F8 08 EF 98 05 00 00 00 EF EF 7F FF 7F FF 00 6F
  if (!result)
  {
    if (updateweb)
    {
      updateweb = false;
      i2cDebugResult("31DA", "failed");
    }
    return;
  }
  else
  {
    if (updateweb)
    {
      updateweb = false;
      i2cDebugResult("31DA", i2cBufToString(i2cbuf, result));
    }
  }

  auto dataLength = i2cbuf[5];
  auto dataStart = 6;

  // A 0-length 31DA reply means a partial / corrupt I2C read; preserve the
  // previous measurements rather than wiping them.
  if (dataLength == 0)
  {
    W_LOG("I2C: Query31DA reply has 0 entries, keeping previous measurements");
    return;
  }

  if (xSemaphoreTake(ithoStatusMutex, pdMS_TO_TICKS(500)) != pdTRUE)
  {
    W_LOG("I2C: Query31DA could not acquire mutex, skipping update");
    return;
  }

  if (!ithoMeasurements.empty())
  {
    ithoMeasurements.clear();
  }

  // Get labels based on API normalization setting
  const int labelLen = 19;
  static const char *labels31DA[labelLen] = {0};
  for (int i = 0; i < labelLen; i++)
  {
    labels31DA[i] = systemConfig.api_normalize == 0 ?
                    itho31DALabels[i].labelFull :
                    itho31DALabels[i].labelNormalized;
  }

  // Field 0: AirQuality (%) - single byte int with error check
  if (dataLength > 0)
  {
    addSingleByteMeasurement(labels31DA[0], i2cbuf, 0 + dataStart, 200, fanSensorErrors, false);
    // Field 1: AirQ based on - single byte int, no error check
    ithoMeasurements.push_back(ithoDeviceMeasurements());
    ithoMeasurements.back().name = labels31DA[1];
    ithoMeasurements.back().type = ithoDeviceMeasurements::is_int;
    ithoMeasurements.back().value.intval = i2cbuf[1 + dataStart];
  }

  // Field 2: CO2 level (ppm) - two byte int with error check
  if (dataLength > 1)
    addTwoByteMeasurement(labels31DA[2], i2cbuf, 2 + dataStart, true, 0x7F, &fanSensorErrors2, false);

  // Field 3: Indoor humidity (%) - single byte int with error check
  if (dataLength > 3)
    addSingleByteMeasurement(labels31DA[3], i2cbuf, 4 + dataStart, 200, fanSensorErrors, false);

  // Field 4: Outdoor humidity (%) - single byte int with error check (whole percent, like indoor)
  if (dataLength > 4)
    addSingleByteMeasurement(labels31DA[4], i2cbuf, 5 + dataStart, 200, fanSensorErrors, false);

  // Field 5: Exhaust temp (°C) - two byte float with error check
  if (dataLength > 5)
    addTwoByteMeasurement(labels31DA[5], i2cbuf, 6 + dataStart, true, 0x7F, &fanSensorErrors2, true, 100.0f);

  // Field 6: Supply Temp (°C) - two byte float with error check
  if (dataLength > 7)
    addTwoByteMeasurement(labels31DA[6], i2cbuf, 8 + dataStart, true, 0x7F, &fanSensorErrors2, true, 100.0f);

  // Field 7: Indoor Temp (°C) - two byte float with error check
  if (dataLength > 9)
    addTwoByteMeasurement(labels31DA[7], i2cbuf, 10 + dataStart, true, 0x7F, &fanSensorErrors2, true, 100.0f);

  // Field 8: Outdoor Temp (°C) - two byte float with error check
  if (dataLength > 11)
    addTwoByteMeasurement(labels31DA[8], i2cbuf, 12 + dataStart, true, 0x7F, &fanSensorErrors2, true, 100.0f);

  // Field 9: Speed Cap - two byte int, no error check
  if (dataLength > 13)
    addTwoByteMeasurement(labels31DA[9], i2cbuf, 14 + dataStart, false);

  // Field 10: Bypass Pos (%) - single byte float with error check
  if (dataLength > 15)
    addSingleByteMeasurement(labels31DA[10], i2cbuf, 16 + dataStart, 200, fanSensorErrors, true, 2.0f);

  // Field 11: Fan info - special case with bit masking
  if (dataLength > 16)
  {
    ithoMeasurements.push_back(ithoDeviceMeasurements());
    ithoMeasurements.back().name = labels31DA[11];
    ithoMeasurements.back().type = ithoDeviceMeasurements::is_string;
    auto it = fanInfo.find(i2cbuf[17 + dataStart] & 0x1F);
    ithoMeasurements.back().value.stringval = (it != fanInfo.end()) ? it->second : fanInfo.rbegin()->second;
  }

  // Field 12: Boiler demand (°C) - single byte float with error check
  if (dataLength > 17)
    addSingleByteMeasurement(labels31DA[12], i2cbuf, 18 + dataStart, 200, fanSensorErrors, true, 2.0f);

  // Field 13: actual power (%) - single byte float with error check
  if (dataLength > 18)
    addSingleByteMeasurement(labels31DA[13], i2cbuf, 19 + dataStart, 200, fanSensorErrors, true, 2.0f);

  // Field 14: airfilter counter - two byte int, no error check
  if (dataLength > 19)
    addTwoByteMeasurement(labels31DA[14], i2cbuf, 20 + dataStart, false);

  // Field 15: frost protection (°C) - single byte float with error check, uses fanHeatErrors
  if (dataLength > 21)
    addSingleByteMeasurement(labels31DA[15], i2cbuf, 22 + dataStart, 200, fanHeatErrors, true, 2.0f);

  // Field 16: cooling demand (°C) - single byte float with error check, uses fanHeatErrors
  if (dataLength > 22)
    addSingleByteMeasurement(labels31DA[16], i2cbuf, 23 + dataStart, 200, fanHeatErrors, true, 2.0f);

  // Field 17: boiler temp (°C) - two byte float with error check
  if (dataLength > 23)
    addTwoByteMeasurement(labels31DA[17], i2cbuf, 24 + dataStart, true, 0x7F, &fanSensorErrors2, true, 100.0f);

  // Field 18: Preheater power actual (%) - two byte float with error check
  if (dataLength > 25)
    addTwoByteMeasurement(labels31DA[18], i2cbuf, 26 + dataStart, true, 0x7F, &fanSensorErrors2, true, 100.0f);

  xSemaphoreGive(ithoStatusMutex);
}
size_t sendQuery31DA(uint8_t *receive_buffer)
{
  uint8_t command[] = {0x82, 0x80, 0x31, 0xDA, 0x04, 0x00, 0xEF};

  return sendI2cQuery(&command[0], sizeof(command), &receive_buffer[0], I2C_CMD_QUERY_31DA);
}

void sendQuery31D9(bool updateweb)
{
  i2c_31d9_done = false;

  uint8_t i2cbuf[512]{};
  size_t result = sendQuery31D9(&i2cbuf[0]);
  // example sendI2cQuery reply: 80 82 B1 D9 01 10 86 04 0A 20 20 20 20 20 20 20 20 20 20 20 20 00 4F

  if (!result)
  {
    if (updateweb)
    {
      updateweb = false;
      i2cDebugResult("31D9", "failed");
    }
    return;
  }
  else
  {
    if (updateweb)
    {
      updateweb = false;
      i2cDebugResult("31D9", i2cBufToString(i2cbuf, result));
    }
  }

  auto dataStart = 6;

  if (xSemaphoreTake(ithoStatusMutex, pdMS_TO_TICKS(500)) != pdTRUE)
  {
    W_LOG("I2C: Query31D9 could not acquire mutex, skipping update");
    return;
  }

  if (!ithoInternalMeasurements.empty())
  {
    ithoInternalMeasurements.clear();
  }
  const int labelLen = 4;
  static const char *labels31D9[labelLen] = {0};
  for (int i = 0; i < labelLen; i++)
  {
    if (systemConfig.api_normalize == 0)
    {
      labels31D9[i] = itho31D9Labels[i].labelFull;
    }
    else
    {
      labels31D9[i] = itho31D9Labels[i].labelNormalized;
    }
  }

  float tempVal = i2cbuf[1 + dataStart] / 2.0;
  ithoDeviceMeasurements sTemp = {labels31D9[0], ithoDeviceMeasurements::is_float, {.floatval = tempVal}, 1};
  ithoInternalMeasurements.push_back(sTemp);

  int status = 0;
  if (i2cbuf[0 + dataStart] & 0x80)
  {
    status = 1; // fault
  }
  else
  {
    status = 0; // no fault
  }
  ithoInternalMeasurements.push_back({labels31D9[1], ithoDeviceMeasurements::is_int, {.intval = status}, 1});
  if (i2cbuf[0 + dataStart] & 0x40)
  {
    status = 1; // frost cycle active
  }
  else
  {
    status = 0; // frost cycle not active
  }
  ithoInternalMeasurements.push_back({labels31D9[2], ithoDeviceMeasurements::is_int, {.intval = status}, 1});
  if (i2cbuf[0 + dataStart] & 0x20)
  {
    status = 1; // filter dirty
  }
  else
  {
    status = 0; // filter clean
  }
  ithoInternalMeasurements.push_back({labels31D9[3], ithoDeviceMeasurements::is_int, {.intval = status}, 1});
  //    if (i2cbuf[0 + dataStart] == 0x10) {
  //      //unknown
  //    }
  //    if (i2cbuf[0 + dataStart] == 0x08) {
  //      //unknown
  //    }
  //    if (i2cbuf[0 + dataStart] == 0x04) {
  //      //unknown
  //    }
  //    if (i2cbuf[0 + dataStart] == 0x02) {
  //      //unknown
  //    }
  //    if (i2cbuf[0 + dataStart] == 0x01) {
  //      //unknown
  //    }

  xSemaphoreGive(ithoStatusMutex);

  i2c_31d9_done = true;
}
size_t sendQuery31D9(uint8_t *receive_buffer)
{
  uint8_t command[] = {0x82, 0x80, 0x31, 0xD9, 0x04, 0x00, 0xF0};

  return sendI2cQuery(&command[0], sizeof(command), &receive_buffer[0], I2C_CMD_QUERY_31D9);
}

void sendQueryCounters(bool updateweb)
{
  uint8_t command[] = {0x82, 0x80, 0x42, 0x10, 0x04, 0x00, 0xA8};
  uint8_t i2cbuf[512]{};

  size_t result = sendI2cQuery(&command[0], sizeof(command), &i2cbuf[0], I2C_CMD_QUERY_STATUS);

  if (!result)
  {
    if (updateweb)
    {
      updateweb = false;
      i2cDebugResult("Counters", "failed");
    }
    return;
  }
  else
  {
    if (updateweb)
    {
      updateweb = false;
      i2cDebugResult("Counters", i2cBufToString(i2cbuf, result));
    }
  }

  // i2c reply structure:
  //  [I2C addr ][I2C command   ][len payload ][N values][2byte value] ... [2byte value][chk ]
  //  0x80,0x82,  0xC2,0x10,0x01, 0x35,         0x1A,     0x0D,0x26,   ...  0x0A,0xF8,   0xFF

  int valPos = 7; // position of first 2byte value
  int Nvalues = i2cbuf[6];
  const bool hru = systemConfig.itho_4210 == 2;
  const struct ithoLabels *counterLabels = hru ? ithoHRU250_300CounterLabels : ithoWPUCounterLabels;
  if (Nvalues > (hru ? ithoHRU250_300CounterLabelLength : ithoWPUCounterLabelLength))
  {
    E_LOG("SYS: error - %s Counter array too long. Counters not read.", hru ? "HRU" : "WPU");
    return;
  }

  if (xSemaphoreTake(ithoStatusMutex, pdMS_TO_TICKS(100)) != pdTRUE)
    return;

  if (!ithoCounters.empty())
  {
    ithoCounters.clear();
  }

  uint16_t val;
  for (int i = 0; i < Nvalues; i++)
  {
    int idx = 2 * i + valPos; // idx: start of value in raw bytes
    // read 2 raw bytes: uint16_t.
    val = i2cbuf[idx + 1];
    val |= (i2cbuf[idx] << 8);

    ithoCounters.push_back(ithoDeviceMeasurements());

    // label
    if (systemConfig.api_normalize == 0)
    {
      ithoCounters.back().name = counterLabels[i].labelFull;
    }
    else
    {
      ithoCounters.back().name = counterLabels[i].labelNormalized;
    }

    // The energy counters are not stored in their label unit:
    //  20..23 E-consumption counters: units of 10 kWh
    //  24..25 energy out of / returned to source: units of 0.01 MWh
    if (i >= 20 && i <= 23)
    {
      ithoCounters.back().type = ithoDeviceMeasurements::is_int;
      ithoCounters.back().value.intval = static_cast<int32_t>(val) * 10;
    }
    else if (i >= 24 && i <= 25)
    {
      ithoCounters.back().type = ithoDeviceMeasurements::is_float;
      ithoCounters.back().value.floatval = val / 100.0f;
    }
    else
    {
      ithoCounters.back().type = ithoDeviceMeasurements::is_int;
      ithoCounters.back().value.intval = val;
    }
  }
  xSemaphoreGive(ithoStatusMutex);
}

bool saveRFTrackedSources()
{
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();

  for (int i = 0; i < MAX_RF_STATUS_SOURCES; i++)
  {
    if (rfStatusSources[i].active && rfStatusSources[i].tracked)
    {
      JsonObject entry = arr.add<JsonObject>();
      char idStr[10];
      snprintf(idStr, sizeof(idStr), "%02X:%02X:%02X",
               rfStatusSources[i].id[0], rfStatusSources[i].id[1], rfStatusSources[i].id[2]);
      entry["id"] = idStr;
      entry["name"] = rfStatusSources[i].name;
    }
  }

  File f = ACTIVE_FS.open("/rftrack.json", "w");
  if (!f)
  {
    E_LOG("SYS: error - failed to write /rftrack.json");
    return false;
  }
  serializeJson(doc, f);
  f.close();
  D_LOG("SYS: RF tracked sources saved");
  return true;
}

bool loadRFTrackedSources()
{
  if (!ACTIVE_FS.exists("/rftrack.json"))
    return true;

  File f = ACTIVE_FS.open("/rftrack.json", "r");
  if (!f)
    return false;

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err)
  {
    E_LOG("SYS: error - failed to parse /rftrack.json");
    return false;
  }

  JsonArray arr = doc.as<JsonArray>();
  for (JsonObject entry : arr)
  {
    const char *idStr = entry["id"] | "";
    if (strlen(idStr) < 8)
      continue;
    // "AA:BB:CC"; strtoul because the nano sscanf does not read this format
    uint8_t b[3];
    bool ok = strlen(idStr) == 8;
    for (int k = 0; ok && k < 3; k++)
    {
      char *end = nullptr;
      b[k] = static_cast<uint8_t>(strtoul(idStr + 3 * k, &end, 16));
      ok = end == idStr + 3 * k + 2 && *end == (k < 2 ? ':' : '\0');
    }
    if (ok)
    {
      rfStatusSource *src = findOrAllocRFStatusSource(b[0], b[1], b[2]);
      if (src)
      {
        src->tracked = true;
        strlcpy(src->name, entry["name"] | "", sizeof(src->name));
      }
    }
  }
  D_LOG("SYS: RF tracked sources loaded");
  return true;
}

// --- Heat pump (WPU) faults --------------------------------------------------------
//
// What it does:
//   The heat pump answers 0x4220 with two bit masks: faults that are active now, and
//   faults that were reported earlier but are no longer active. This block polls that
//   message together with the normal status, keeps the last result, and turns the fault
//   codes into readable texts (i2csvc::wpuFaultName, which also handles the different
//   numbering of older list versions).
//
// Where the result goes:
//   - MQTT <base>/wpufaults (retained, only sent when something changes) -> task_mqtt.cpp
//   - Home Assistant "Fault" and "Current fault" entities                -> HADiscovery.cpp
//   - REST GET /api/v2/wpu/faults                                        -> WebAPIv2Rest.cpp
//
// Other devices:
//   Everything here only runs when the connected device is a heat pump (device group
//   0x00, id 0x0D). HRU, Autotemp, CVE, DemandFlow etc. never send or receive 0x4220,
//   and the normal status JSON is unchanged (existing HA discovery configs keep working).

static std::vector<uint8_t> wpuFaultsActive;
static std::vector<uint8_t> wpuFaultsReported;
static bool wpuFaultsValid = false;
static uint32_t wpuFaultsUpdated = 0; // millis() of the last good reply
static uint8_t wpuFaultsMissed = 0;   // consecutive queries without a usable reply
static constexpr uint8_t WPU_FAULTS_MAX_MISSED = 3;
bool updateMQTTwpuFaults = false;

// True when the identified device is a heat pump. Before identification the device
// group and id are both 0, so this is false until the device type is known.
bool isWpuDevice()
{
  return currentIthoDeviceGroup() == 0x00 && currentIthoDeviceID() == 0x0D;
}

// True when the identified device is an Autotemp (0x0F) or Autotemp Basic (0x30)
bool isAutotempDevice()
{
  return currentIthoDeviceGroup() == 0x00 && (currentIthoDeviceID() == 0x0F || currentIthoDeviceID() == 0x30);
}

// Polling stops after a few queries without a usable reply (firmware without 0x4220),
// so a unit that does not support it does not get a useless query every status cycle.
bool wpuFaultsPollEnabled()
{
  return isWpuDevice() && wpuFaultsMissed < WPU_FAULTS_MAX_MISSED;
}

// Query 0x4220 (no data) and store the decoded fault lists. Runs from the I2C queue.
void sendQueryWpuFaults()
{
  uint8_t command[] = {0x82, 0x80, 0x42, 0x20, 0x04, 0x00, 0x00};
  command[sizeof(command) - 1] = checksum(command, sizeof(command) - 1);
  uint8_t i2cbuf[512]{};

  const size_t n = sendI2cQuery(&command[0], sizeof(command), &i2cbuf[0], I2C_CMD_QUERY_STATUS);
  const i2csvc::Reply r = i2csvc::parseReply(i2cbuf, n);
  std::vector<uint8_t> active, reported;
  if (!n || !r.payload || !r.ok || !i2csvc::faultFlags(r.payload, r.len, active, reported))
  {
    if (wpuFaultsMissed < WPU_FAULTS_MAX_MISSED && ++wpuFaultsMissed == WPU_FAULTS_MAX_MISSED)
      W_LOG("I2C: heat pump fault flags (4220) not answered, fault polling stopped");
    return;
  }
  wpuFaultsMissed = 0;

  if (xSemaphoreTake(ithoStatusMutex, pdMS_TO_TICKS(100)) != pdTRUE)
    return;
  const bool changed = !wpuFaultsValid || active != wpuFaultsActive || reported != wpuFaultsReported;
  wpuFaultsActive = std::move(active);
  wpuFaultsReported = std::move(reported);
  wpuFaultsValid = true;
  wpuFaultsUpdated = millis();
  xSemaphoreGive(ithoStatusMutex);

  // Only publish when the fault lists differ from the previous poll (and after the first
  // good reply), so a quiet heat pump does not produce an MQTT message every cycle.
  if (changed)
    updateMQTTwpuFaults = true;
}

// Adds [{"code":16,"text":"manual operation active"}, ...] for a list of fault codes
static void addWpuFaultArray(JsonArray arr, const std::vector<uint8_t> &codes)
{
  for (uint8_t c : codes)
  {
    JsonObject o = arr.add<JsonObject>();
    o["code"] = c;
    const char *text = i2csvc::wpuFaultName(c, itho_fwversion);
    o["text"] = text ? text : "unknown";
  }
}

// Fills root with the last known heat pump faults:
//   state        "fault" (at least one active), "ok" (none active) or "unknown" (no reply yet)
//   fault        texts of the active faults, e.g. "manual operation active", or "no fault"
//   active       [{"code":16,"text":"manual operation active"}, ...]
//   reported     same format: reported earlier, no longer active
//   list_version the device list version used to pick the texts
//   age          seconds since the last good reply (absent before the first reply)
// Returns false if the status mutex could not be taken (caller may retry).
bool getWpuFaultsJSON(JsonObject root)
{
  if (xSemaphoreTake(ithoStatusMutex, pdMS_TO_TICKS(100)) != pdTRUE)
    return false;
  root["state"] = !wpuFaultsValid ? "unknown" : (wpuFaultsActive.empty() ? "ok" : "fault");
  root["fault"] = wpuFaultsValid ? i2csvc::wpuFaultSummary(wpuFaultsActive, itho_fwversion) : "unknown";
  addWpuFaultArray(root["active"].to<JsonArray>(), wpuFaultsActive);
  addWpuFaultArray(root["reported"].to<JsonArray>(), wpuFaultsReported);
  root["list_version"] = itho_fwversion;
  if (wpuFaultsValid)
    root["age"] = (millis() - wpuFaultsUpdated) / 1000UL;
  xSemaphoreGive(ithoStatusMutex);
  return true;
}
