// HRU 300 ECO filter reset. See FilterReset.h for what and when.

#include "FilterReset.h"

#include "IthoDevice.h"
#include "globals.h"
#include "managers/I2CManager.h"
#include "sys_log.h"
#include "tasks/task_mqtt.h"

bool updateMQTTfilterReset = false;

namespace
{
  // While the unit handles its own messages it does not reply for up to 1.5 s. Together these are about 4 s.
  constexpr int READ_ATTEMPTS = 10;
  constexpr uint32_t RETRY_DELAY_MS = 300;

  constexpr uint8_t MAX_WRITES = 2;
  constexpr uint32_t CHECK_DELAY_MS = 5000;
  constexpr uint32_t LOCK_MS = 60000; // a double press must not count twice

  enum class Stage : uint8_t
  {
    idle,
    queued,
    waiting // for the check of the counters
  };
  volatile Stage stage = Stage::idle;
  uint32_t lastWrite = 0;
  uint32_t lastEnd = 0;
  bool ended = false;

  i2csvc::FilterAction action = i2csvc::FilterAction::cleaned;
  uint8_t writes = 0;
  i2csvc::FilterCounters before;
  i2csvc::FilterCounters after;
  const char *result = nullptr;
  time_t resultTime = 0;

  bool readCounters(i2csvc::FilterCounters &out)
  {
    uint8_t frame[7];
    const size_t n = i2csvc::buildFrame(frame, sizeof(frame), 0x82, i2csvc::CLASS_COUNTERS, i2csvc::TYPE_QUERY, nullptr, 0);
    for (int i = 0; n && i < READ_ATTEMPTS; i++)
    {
      if (i > 0)
        vTaskDelay(pdMS_TO_TICKS(RETRY_DELAY_MS));
      uint8_t rx[I2C_SLAVE_RX_BUF_LEN]{};
      const i2csvc::Reply r = i2csvc::parseReply(rx, sendI2cQuery(frame, n, rx, I2C_CMD_OTHER));
      if (r.ok && r.msgClass == (i2csvc::CLASS_COUNTERS | 0x8000) && i2csvc::decodeFilterCounters(r.payload, r.len, out))
        return true;
    }
    return false;
  }

  // Sent once, whatever the reply is: the reset may have run without one
  void writeReset()
  {
    uint8_t frame[i2csvc::FILTER_RESET_LEN + 7];
    const size_t n = i2csvc::buildFrame(frame, sizeof(frame), 0x82, i2csvc::CLASS_MENU_ITEM, i2csvc::TYPE_WRITE,
                                        i2csvc::filterResetData(action), i2csvc::FILTER_RESET_LEN);
    uint8_t rx[I2C_SLAVE_RX_BUF_LEN]{};
    writes++;
    sendI2cQuery(frame, n, rx, I2C_CMD_FILTER_RESET);
    lastWrite = millis();
    stage = Stage::waiting;
  }

  void finish(const char *res)
  {
    result = res;
    time(&resultTime);
    N_LOG("I2C: filter %s: %s, sent %u times", i2csvc::filterActionName(action), res, writes);
    lastEnd = millis();
    ended = true;
    stage = Stage::idle;
    updateMQTTfilterReset = true; // last, there is no result to publish before idle
  }

  void start()
  {
    writes = 0;
    after = {};
    before = {};
    if (readCounters(before))
      writeReset();
    else
      finish("not_sent");
  }

  void check()
  {
    if (!readCounters(after))
    {
      finish("unknown");
      return;
    }
    const i2csvc::FilterOutcome outcome = i2csvc::filterResetOutcome(action, before, after);
    if (outcome == i2csvc::FilterOutcome::notDone && writes < MAX_WRITES)
    {
      writeReset();
      return;
    }
    // Otherwise the status shows the old counters until their next poll
    if (systemConfig.itho_4210 > 0)
    {
      sendQueryCounters(false);
      updateMQTTihtoStatus = true;
    }
    finish(outcome == i2csvc::FilterOutcome::done ? "done" : outcome == i2csvc::FilterOutcome::notDone ? "not_done" : "unknown");
  }

  void countersToJson(JsonObject root, const char *key, const i2csvc::FilterCounters &c)
  {
    if (!c.valid)
    {
      root[key] = nullptr;
      return;
    }
    JsonObject o = root[key].to<JsonObject>();
    o["filter_days"] = c.filterDays;
    o["cleanings"] = c.cleanings;
  }
} // namespace

bool filterResetStart(i2csvc::FilterAction newAction)
{
  if (stage != Stage::idle || (ended && millis() - lastEnd < LOCK_MS))
    return false;
  stage = Stage::queued;
  action = newAction;
  // Not i2cQueueAddCmd: that drops the job when the queue is full. There is one job at most.
  i2cManager.queueAdd(start);
  return true;
}

void filterResetLoop()
{
  if (stage != Stage::waiting || millis() - lastWrite < CHECK_DELAY_MS)
    return;
  stage = Stage::queued;
  i2cManager.queueAdd(check);
}

bool getFilterResetJSON(JsonObject root)
{
  if (result == nullptr || stage != Stage::idle)
    return false;
  root["action"] = i2csvc::filterActionName(action);
  root["result"] = result;
  countersToJson(root, "before", before);
  countersToJson(root, "after", after);
  root["timestamp"] = resultTime;
  return true;
}
