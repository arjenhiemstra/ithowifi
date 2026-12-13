// Autotemp room overview: read-only. See AutotempRooms.h for what and when.
//
// A read is two jobs on the I2C queue: the room configuration (bank 0), then the fitted valves
// (bank 1). Each job is tried once more without a usable reply. Without an answer to bank 0 the
// Autotemp does not support it ("unsupported"); without bank 1 the rooms are still shown, with
// every valve that is in a room counted as fitted ("partial").

#include "AutotempRooms.h"
#include "config/AutotempConfig.h"

#include "IthoDevice.h"
#include "autotemp_rooms.h"
#include "i2c_service.h"
#include "notifyClients.h"
#include "sys_log.h"

#include <vector>

namespace
{
  constexpr uint32_t STALL_TIMEOUT_MS = 10000; // no progress for this long while reading = failed

  enum class State : uint8_t
  {
    none,
    reading,
    ok,
    partial,
    unsupported,
    error
  };

  struct Cache
  {
    State state = State::none;
    uint8_t productVersion = 0; // device identification at the time of the read
    uint8_t listVersion = 0;
    std::vector<atrooms::RoomConfig> rooms;
    uint16_t fitted[atrooms::DISTRIBUTORS]{};
    bool fittedKnown = false;
    uint8_t retries = 0;
    uint32_t lastProgress = 0;
    uint32_t readAt = 0;
    bool hasData = false;
  };

  Cache cache;
  SemaphoreHandle_t cacheMutex = xSemaphoreCreateMutex();

  bool lock() { return xSemaphoreTake(cacheMutex, pdMS_TO_TICKS(200)) == pdTRUE; }
  void unlock() { xSemaphoreGive(cacheMutex); }

  const char *stateName(State s)
  {
    switch (s)
    {
    case State::reading:
      return "reading";
    case State::ok:
      return "ok";
    case State::partial:
      return "partial";
    case State::unsupported:
      return "unsupported";
    case State::error:
      return "error";
    default:
      return "none";
    }
  }

  void checkStall()
  {
    if (cache.state == State::reading && millis() - cache.lastProgress > STALL_TIMEOUT_MS)
      cache.state = State::error;
  }

  void pushToWeb()
  {
    JsonDocument doc;
    if (getAutotempRoomsJSON(doc["autotemprooms"].to<JsonObject>()))
      notifyClients(doc.as<JsonObject>());
  }

  void readRooms();
  void readFitted();

  void finish(State st)
  {
    if (!lock())
      return;
    cache.state = st;
    cache.hasData = st == State::ok || st == State::partial;
    cache.readAt = millis();
    const size_t n = cache.rooms.size();
    unlock();
    I_LOG("I2C: Autotemp room configuration read: %s, %u room records", stateName(st), (unsigned)n);
    pushToWeb();
  }

  // Sends one bank query; true with a decoded payload in r
  bool query(uint8_t bank, uint8_t count, uint8_t *rx, i2csvc::Reply &r)
  {
    const size_t len = queryBank4030(0x82, bank, 0, count, rx);
    r = i2csvc::parseReply(rx, len);
    return len && r.payload && r.ok;
  }

  // Common retry handling; false when the caller should give up on this bank
  bool retry(void (*job)())
  {
    if (!lock())
      return false;
    const bool again = cache.retries < 1;
    if (again)
    {
      cache.retries++;
      cache.lastProgress = millis();
    }
    else
      cache.retries = 0;
    unlock();
    if (again)
      i2cQueueAddCmd(job);
    return again;
  }

  void readRooms()
  {
    if (!isAutotempDevice())
    {
      finish(State::error);
      return;
    }
    uint8_t rx[I2C_SLAVE_RX_BUF_LEN]{};
    i2csvc::Reply r;
    uint16_t start = 0;
    std::vector<atrooms::RoomConfig> rooms;
    const bool good = query(atrooms::ROOM_BANK, atrooms::MAX_ROOMS, rx, r) &&
                      atrooms::decodeRoomConfig(r.payload, r.len, start, rooms) && start == 0;
    if (!good)
    {
      if (!retry(readRooms))
      {
        W_LOG("I2C: Autotemp room configuration (4030 bank 0) not answered");
        finish(State::unsupported);
      }
      return;
    }
    if (!lock())
      return; // the stall check turns this into "error"
    cache.rooms = rooms;
    cache.retries = 0;
    cache.lastProgress = millis();
    unlock();
    i2cQueueAddCmd(readFitted);
  }

  void readFitted()
  {
    if (!isAutotempDevice())
    {
      finish(State::error);
      return;
    }
    uint8_t rx[I2C_SLAVE_RX_BUF_LEN]{};
    i2csvc::Reply r;
    uint16_t fitted[atrooms::DISTRIBUTORS]{};
    const bool good = query(atrooms::FITTED_BANK, atrooms::DISTRIBUTORS, rx, r) &&
                      atrooms::decodeValvesFitted(r.payload, r.len, fitted);
    if (!good)
    {
      if (!retry(readFitted))
      {
        W_LOG("I2C: Autotemp fitted valves (4030 bank 1) not answered");
        finish(State::partial);
      }
      return;
    }
    if (lock())
    {
      for (uint8_t d = 0; d < atrooms::DISTRIBUTORS; d++)
        cache.fitted[d] = fitted[d];
      cache.fittedKnown = true;
      unlock();
    }
    finish(State::ok);
  }

  void addOverview(JsonObject root)
  {
    const atrooms::Overview o = atrooms::analyse(cache.rooms, cache.fittedKnown ? cache.fitted : nullptr);

    JsonArray rooms = root["rooms"].to<JsonArray>();
    for (uint8_t r : o.rooms)
    {
      JsonObject jr = rooms.add<JsonObject>();
      // std::string: ArduinoJson keeps a char array by pointer, this makes it copy the text
      jr["letter"] = std::string(1, atrooms::roomLetter(r));
      jr["n"] = r + 1;
      jr["name"] = autotempConfig.nameOf(r); // "" without a user given name
      JsonArray valves = jr["valves"].to<JsonArray>();
      for (uint8_t d = 0; d < atrooms::DISTRIBUTORS; d++)
        for (uint8_t v = 0; v < atrooms::VALVES; v++)
          if ((o.valve[d][v].rooms >> r) & 1)
          {
            JsonObject jv = valves.add<JsonObject>();
            jv["distributor"] = d + 1;
            jv["valve"] = v + 1;
          }
    }

    JsonArray dists = root["distributors"].to<JsonArray>();
    for (uint8_t d = 0; d < atrooms::DISTRIBUTORS; d++)
    {
      if (!o.distributorUsed[d])
        continue;
      JsonObject jd = dists.add<JsonObject>();
      jd["n"] = d + 1;
      jd["name"] = atrooms::distributorName(d);
      JsonArray valves = jd["valves"].to<JsonArray>();
      for (uint8_t v = 0; v < atrooms::VALVES; v++)
      {
        JsonObject jv = valves.add<JsonObject>();
        jv["valve"] = v + 1;
        jv["fitted"] = o.valve[d][v].fitted;
        JsonArray vr = jv["rooms"].to<JsonArray>();
        for (uint8_t r = 0; r < atrooms::MAX_ROOMS; r++)
          if ((o.valve[d][v].rooms >> r) & 1)
            vr.add(std::string(1, atrooms::roomLetter(r)));
      }
    }

    JsonArray warnings = root["warnings"].to<JsonArray>();
    for (const std::string &w : o.warnings)
      warnings.add(w);
  }
} // namespace

AutotempRoomsStart autotempRoomsRefresh()
{
  if (!isAutotempDevice())
    return AutotempRoomsStart::not_autotemp;
  if (!lock())
    return AutotempRoomsStart::busy;
  checkStall();
  if (cache.state == State::reading)
  {
    unlock();
    return AutotempRoomsStart::busy;
  }
  cache.productVersion = itho_hwversion;
  cache.listVersion = itho_fwversion;
  cache.rooms.clear();
  for (uint16_t &f : cache.fitted)
    f = 0;
  cache.fittedKnown = false;
  cache.retries = 0;
  cache.hasData = false;
  cache.readAt = 0;
  cache.state = State::reading;
  cache.lastProgress = millis();
  unlock();

  D_LOG("I2C: reading Autotemp room configuration");
  i2cQueueAddCmd(readRooms);
  return AutotempRoomsStart::started;
}

bool autotempRoomsNeedRead()
{
  if (!isAutotempDevice() || !lock())
    return false;
  checkStall();
  const bool need = cache.state != State::reading &&
                    (!cache.hasData || cache.productVersion != itho_hwversion || cache.listVersion != itho_fwversion);
  unlock();
  return need;
}

bool getAutotempRoomsJSON(JsonObject root)
{
  if (!isAutotempDevice())
  {
    root["state"] = "not_autotemp";
    root["device"] = getIthoType();
    return true;
  }
  if (!lock())
    return false;
  checkStall();
  root["state"] = stateName(cache.state);
  root["device"] = getIthoType();
  root["product_version"] = cache.productVersion;
  root["list_version"] = cache.listVersion;
  if (cache.readAt)
    root["age"] = (millis() - cache.readAt) / 1000UL;
  root["stale"] = cache.hasData && (cache.productVersion != itho_hwversion || cache.listVersion != itho_fwversion);
  root["fitted_known"] = cache.fittedKnown;
  if (cache.hasData)
    addOverview(root);
  unlock();
  return true;
}
