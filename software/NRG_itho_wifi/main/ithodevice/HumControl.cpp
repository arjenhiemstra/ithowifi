#include "ithodevice/HumControl.h"

#include <Arduino.h>
#include <cstring>

#include "config/Co2ControlConfig.h"
#include "config/HumControlConfig.h"
#include "config/IthoRemote.h"
#include "config/SystemConfig.h"
#include "generic_functions.h"
#include "ithodevice/Co2Control.h"
#include "ithodevice/IthoDevice.h"
#include "ithodevice/VentOutput.h"
#include "ithodevice/hum_control_logic.h"
#include "managers/RFManager.h"
#include "managers/SensorManager.h"
#include "sys_log.h"
#include "tasks/task_syscontrol.h"

namespace
{
  constexpr uint32_t SAMPLE_MS = 10000UL;  // built in sensor
  constexpr uint32_t REPEAT_MS = 60000UL;  // RF demand is repeated during a boost
  constexpr int MAX_POSTED = 4;
  constexpr int MAX_SLOTS = 16;
  constexpr size_t NAME_LEN = 20;

  enum class State : uint8_t
  {
    OFF,
    NO_OUTPUT, // nothing to steer the fan with
    WATCHING,
    BOOST,
    MANUAL // a manual command blocks a new boost
  };

  struct Posted
  {
    char name[NAME_LEN]{};
    int16_t hum{0};
    uint32_t ms{0};
    bool used{false};
    bool fresh{false};
    humctl::Detector det;
  };

  Posted posted[MAX_POSTED];
  portMUX_TYPE postedMux = portMUX_INITIALIZER_UNLOCKED;

  humctl::Detector builtinDet;
  uint32_t builtinMs = 0;
  humctl::Detector slotDet[MAX_SLOTS];
  time_t slotTs[MAX_SLOTS]{};

  State state = State::OFF;
  bool boost = false;
  uint32_t boostStartMs = 0;
  uint32_t boostMs = 0;
  char boostSource[NAME_LEN]{};
  uint32_t holdStartMs = 0;
  uint32_t holdMs = 0;
  volatile bool startRequest = false;
  volatile bool stopRequest = false;

  // own output, only while the CO2 control is off
  uint8_t outputInUse = ventout::OUT_AUTO;
  int outputIdx = -1;
  int savedSpeed = -1; // PWM2I2C value before the boost
  uint32_t lastSendMs = 0;

  const char *stateName(State s)
  {
    switch (s)
    {
    case State::NO_OUTPUT:
      return "no output";
    case State::WATCHING:
      return "watching";
    case State::BOOST:
      return "boost";
    case State::MANUAL:
      return "manual";
    default:
      return "off";
    }
  }

  bool viaCo2() { return co2ControlConfig.enabled == 1; }

  bool builtinPresent() { return SHT3x_original || SHT3x_alternative || itho_internal_hum_temp; }

  bool holdActive() { return holdMs > 0 && millis() - holdStartMs < holdMs; }

  humctl::Rule rule()
  {
    return humctl::Rule{humControlConfig.rise_rate, humControlConfig.samples, humControlConfig.rise, humControlConfig.drop_rate};
  }

  bool usableSlot(int i)
  {
    if (i < 0 || i >= remotes.getMaxRemotes() || i >= MAX_SLOTS || remotes.isEmptySlot(i))
      return false;
    const RemoteFunctions f = remotes.getRemoteFunction(i);
    return f == RemoteFunctions::RECEIVE || f == RemoteFunctions::MONITOR;
  }

  // Humidity of an RF sensor slot in 0.1 %; ts = time of its last frame
  bool slotReading(int slot, int16_t &hum, time_t &ts)
  {
    if (!usableSlot(slot))
      return false;
    uint8_t id[3];
    remotes.getRemoteIDbyIndex(slot, id);
    for (const auto &item : rfManager.radio.getRFdevices().device)
    {
      if (memcmp(item.destinationID, id, 3) != 0)
        continue;
      if (item.hum < 1 || item.hum > 100 || item.timestamp == 0)
        return false;
      hum = static_cast<int16_t>(item.hum * 10);
      ts = item.timestamp;
      return true;
    }
    return false;
  }

  void sendOwn(bool on)
  {
    const uint8_t level = humControlConfig.level;
    switch (outputInUse)
    {
    case ventout::OUT_PWM2I2C:
      if (on)
        ithoSetSpeed(static_cast<uint16_t>((level * 255) / 100), cmdOrigin::HUMCONTROL);
      else if (savedSpeed >= 0)
        ithoSetSpeed(static_cast<uint16_t>(savedSpeed), cmdOrigin::HUMCONTROL);
      break;
    case ventout::OUT_RFCO2:
      // the unit takes a demand only in auto
      if (on && !fanIsInAuto())
      {
        ithoExecRFCommand(static_cast<uint8_t>(outputIdx), "auto", cmdOrigin::HUMCONTROL);
        delay(200);
      }
      ithoSendRFDemand(static_cast<uint8_t>(outputIdx), on ? static_cast<uint8_t>(level * 2) : 0, 0, cmdOrigin::HUMCONTROL);
      break;
    case ventout::OUT_VREMOTE:
    case ventout::OUT_RFREMOTE:
    {
      const char *cmd = on ? "high" : "low";
      if (outputInUse == ventout::OUT_VREMOTE)
        ithoI2CCommand(static_cast<uint8_t>(outputIdx), cmd, cmdOrigin::HUMCONTROL);
      else
        ithoExecRFCommand(static_cast<uint8_t>(outputIdx), cmd, cmdOrigin::HUMCONTROL);
      break;
    }
    default:
      break;
    }
    lastSendMs = millis();
  }

  void startBoost(const char *source)
  {
    const bool running = boost;
    boostStartMs = millis();
    boostMs = humControlConfig.run_time * 60000UL;
    strlcpy(boostSource, source, sizeof(boostSource));
    if (running)
      return; // a new rise during a boost only restarts the run time
    boost = true;
    I_LOG("HUM: rise on %s, fan to %d%% for %d min", source, humControlConfig.level, humControlConfig.run_time);
    if (viaCo2())
    {
      co2ControlSettingsChanged();
      return;
    }
    if (outputInUse == ventout::OUT_PWM2I2C)
      savedSpeed = ithoCurrentVal;
    sendOwn(true);
  }

  // restore: put the fan back; false after a manual command, which already set the fan
  void endBoost(bool restore)
  {
    if (!boost)
      return;
    boost = false;
    if (viaCo2())
      co2ControlSettingsChanged();
    else if (restore)
      sendOwn(false);
    savedSpeed = -1;
  }

  void handle(humctl::Event ev, const char *source)
  {
    if (ev == humctl::Event::RISE && !holdActive() && state != State::NO_OUTPUT)
      startBoost(source);
    else if (ev == humctl::Event::DROP && boost)
    {
      I_LOG("HUM: fast drop on %s, boost ended", source);
      endBoost(true);
    }
  }

  void sample()
  {
    const humctl::Rule r = rule();
    const uint32_t now = millis();

    if (humControlConfig.builtin && builtinPresent() && now - builtinMs >= SAMPLE_MS)
    {
      builtinMs = now;
      const int32_t h = static_cast<int32_t>(ithoHum * 10.0f + 0.5f);
      if (humctl::validHum(h))
        handle(humctl::feed(builtinDet, static_cast<int16_t>(h), now, r), "built in sensor");
    }

    for (int i = 0; i < MAX_SLOTS; i++)
    {
      if (!(humControlConfig.sources & (1U << i)))
        continue;
      int16_t h;
      time_t ts;
      if (!slotReading(i, h, ts) || ts == slotTs[i])
        continue;
      slotTs[i] = ts;
      handle(humctl::feed(slotDet[i], h, now, r), remotes.getRemoteNamebyIndex(i));
    }

    if (humControlConfig.api)
    {
      for (Posted &p : posted)
      {
        portENTER_CRITICAL(&postedMux);
        const bool fresh = p.used && p.fresh;
        const int16_t h = p.hum;
        const uint32_t ms = p.ms;
        p.fresh = false;
        portEXIT_CRITICAL(&postedMux);
        if (fresh)
          handle(humctl::feed(p.det, h, ms, r), p.name);
      }
    }
  }
} // namespace

void humControlLoop()
{
  if (humControlConfig.enabled != 1)
  {
    if (state != State::OFF)
    {
      endBoost(true);
      state = State::OFF;
      holdMs = 0;
    }
    startRequest = stopRequest = false;
    return;
  }

  if (!viaCo2())
  {
    int idx;
    const uint8_t out = ventout::resolve(humControlConfig.output, humControlConfig.remote_idx, idx);
    if (out != outputInUse || idx != outputIdx)
    {
      if (boost)
        endBoost(false); // the output it was sent to is gone
      outputInUse = out;
      outputIdx = idx;
    }
  }
  const bool noOutput = !viaCo2() && outputInUse == ventout::OUT_AUTO;

  if (stopRequest)
  {
    stopRequest = false;
    holdMs = 0;
    endBoost(true);
  }
  if (startRequest)
  {
    startRequest = false;
    holdMs = 0;
    if (!noOutput)
      startBoost("test");
  }

  state = noOutput ? State::NO_OUTPUT : State::WATCHING; // for handle(); refined below
  sample();

  if (boost && millis() - boostStartMs >= boostMs)
    endBoost(true);
  if (boost && !viaCo2() && outputInUse == ventout::OUT_RFCO2 && millis() - lastSendMs >= REPEAT_MS)
    sendOwn(true);

  if (noOutput)
    state = State::NO_OUTPUT;
  else if (boost)
    state = State::BOOST;
  else if (holdActive())
    state = State::MANUAL;
  else
    state = State::WATCHING;
}

bool humControlPost(const char *source, float hum)
{
  const int32_t h = static_cast<int32_t>(hum * 10.0f + 0.5f);
  if (!humctl::validHum(h))
    return false;
  char name[NAME_LEN];
  strlcpy(name, (source && source[0]) ? source : "api", sizeof(name));

  portENTER_CRITICAL(&postedMux);
  int slot = -1;
  for (int i = 0; i < MAX_POSTED; i++)
    if (posted[i].used && strcmp(posted[i].name, name) == 0)
      slot = i;
  for (int i = 0; i < MAX_POSTED && slot < 0; i++)
    if (!posted[i].used)
      slot = i;
  if (slot < 0)
  {
    // full: the one that has been silent longest makes room
    slot = 0;
    for (int i = 1; i < MAX_POSTED; i++)
      if (millis() - posted[i].ms > millis() - posted[slot].ms)
        slot = i;
  }
  if (strcmp(posted[slot].name, name) != 0)
  {
    strlcpy(posted[slot].name, name, sizeof(posted[slot].name));
    posted[slot].det = humctl::Detector{};
  }
  posted[slot].hum = static_cast<int16_t>(h);
  posted[slot].ms = millis();
  posted[slot].used = true;
  posted[slot].fresh = true;
  portEXIT_CRITICAL(&postedMux);
  return true;
}

void humControlManualCommand(cmdOrigin origin, uint16_t minutes)
{
  if (humControlConfig.enabled != 1)
    return;
  if (origin != cmdOrigin::HTMLAPI && origin != cmdOrigin::MQTTAPI && origin != cmdOrigin::REMOTE && origin != cmdOrigin::WEB)
    return;
  const uint32_t mins = minutes > 0 ? minutes : humControlConfig.hold;
  if (boost)
  {
    boost = false; // the command has set the fan: nothing to put back
    savedSpeed = -1;
  }
  if (mins == 0)
    return;
  // a timer followed by its own log call: the longer of the two stays
  const uint32_t now = millis();
  const uint32_t remaining = (holdMs > 0 && now - holdStartMs < holdMs) ? holdMs - (now - holdStartMs) : 0;
  const uint32_t wanted = mins * 60000UL;
  holdStartMs = now;
  holdMs = wanted > remaining ? wanted : remaining;
}

void humControlStart() { startRequest = true; }

void humControlStop() { stopRequest = true; }

int humControlBoostLevel()
{
  return (humControlConfig.enabled == 1 && boost) ? humControlConfig.level : -1;
}

bool humControlMenuVisible()
{
  if (humControlConfig.enabled == 1 || builtinPresent())
    return true;
  for (int i = 0; i < MAX_SLOTS; i++)
  {
    int16_t h;
    time_t ts;
    if (slotReading(i, h, ts))
      return true;
  }
  for (const Posted &p : posted)
    if (p.used)
      return true;
  return false;
}

void getHumControlJSON(JsonObject root)
{
  humControlConfig.get(root);

  root["state"] = humControlConfig.enabled == 1 ? stateName(state) : "off";
  root["via_co2"] = viaCo2();
  if (!viaCo2())
  {
    int idx;
    const uint8_t out = ventout::resolve(humControlConfig.output, humControlConfig.remote_idx, idx);
    root["output_used"] = ventout::name(out);
    if (idx >= 0)
      root["output_idx"] = idx;
  }
  if (boost)
  {
    const uint32_t gone = millis() - boostStartMs;
    root["boost_remaining"] = gone < boostMs ? (boostMs - gone) / 1000UL : 0;
    root["boost_source"] = boostSource;
  }
  if (holdActive())
    root["hold_remaining"] = (holdMs - (millis() - holdStartMs)) / 1000UL;
  ventout::availabilityJSON(root["outputs"].to<JsonObject>(), humControlConfig.remote_idx);

  JsonObject b = root["builtin_sensor"].to<JsonObject>();
  b["present"] = builtinPresent();
  if (builtinPresent())
  {
    b["hum"] = static_cast<int>(ithoHum * 10.0f + 0.5f) / 10.0f;
    b["rate"] = builtinDet.rate / 10.0f;
  }

  time_t nowT;
  time(&nowT);
  JsonArray sensors = root["sensors"].to<JsonArray>();
  for (int i = 0; i < MAX_SLOTS; i++)
  {
    int16_t h;
    time_t ts;
    if (!slotReading(i, h, ts))
      continue;
    JsonObject s = sensors.add<JsonObject>();
    s["index"] = i;
    s["name"] = remotes.getRemoteNamebyIndex(i);
    s["selected"] = (humControlConfig.sources & (1U << i)) != 0;
    s["hum"] = h / 10.0f;
    s["rate"] = slotDet[i].rate / 10.0f;
    s["age"] = nowT >= ts ? static_cast<uint32_t>(nowT - ts) : 0;
  }
  JsonArray api = root["posted"].to<JsonArray>();
  for (const Posted &p : posted)
  {
    if (!p.used)
      continue;
    JsonObject s = api.add<JsonObject>();
    s["source"] = p.name;
    s["hum"] = p.hum / 10.0f;
    s["rate"] = p.det.rate / 10.0f;
    s["age"] = (millis() - p.ms) / 1000UL;
  }
}
