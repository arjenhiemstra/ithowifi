#include "ithodevice/Co2Control.h"

#include <Arduino.h>
#include <cstring>

#include "config/Co2ControlConfig.h"
#include "config/IthoRemote.h"
#include "config/SystemConfig.h"
#include "generic_functions.h"
#include "ithodevice/IthoDevice.h"
#include "ithodevice/co2_control_logic.h"
#include "managers/RFManager.h"
#include "sys_log.h"
#include "tasks/task_syscontrol.h"

namespace
{
  constexpr uint32_t CYCLE_MS = 60000UL;
  constexpr uint32_t FRESH_S = 900; // a reading older than this (or than the lost time) is no longer used
  constexpr int MAX_POSTED = 4;
  constexpr size_t NAME_LEN = 20;

  enum class State : uint8_t
  {
    OFF,
    NO_OUTPUT, // nothing to steer the fan with
    WAITING,   // no reading, output left as it is
    ACTIVE,
    LOST,      // no reading for the lost time: minimum ventilation
    MANUAL     // a manual command holds
  };

  struct Posted
  {
    char name[NAME_LEN]{};
    uint16_t ppm{0};
    uint32_t ms{0};
    bool used{false};
  };

  Posted posted[MAX_POSTED];
  portMUX_TYPE postedMux = portMUX_INITIALIZER_UNLOCKED;

  State state = State::OFF;
  uint8_t outputInUse = Co2ControlConfig::OUT_AUTO; // resolved output, OUT_AUTO = none
  int outputIdx = -1;
  int curPct = -1;       // ramped level, -1 = not started
  int sentPct = -1;      // last level sent
  int sentStep = -1;     // last low/medium/high sent
  bool autoSent = false; // RF CO2 remote: "auto" sent for this run
  uint16_t usedPpm = 0;  // last reading used
  bool haveReading = false;
  char usedSource[NAME_LEN]{};
  uint8_t targetPct = 0;
  uint32_t lastValidMs = 0;
  uint32_t lastCycleMs = 0;
  bool evalNow = false;
  uint32_t holdStartMs = 0;
  uint32_t holdMs = 0;

  const char *stateName(State s)
  {
    switch (s)
    {
    case State::NO_OUTPUT:
      return "no output";
    case State::WAITING:
      return "waiting";
    case State::ACTIVE:
      return "active";
    case State::LOST:
      return "sensor lost";
    case State::MANUAL:
      return "manual";
    default:
      return "off";
    }
  }

  const char *outputName(uint8_t o)
  {
    switch (o)
    {
    case Co2ControlConfig::OUT_PWM2I2C:
      return "pwm2i2c";
    case Co2ControlConfig::OUT_RFCO2:
      return "rfco2";
    case Co2ControlConfig::OUT_VREMOTE:
      return "vremote";
    case Co2ControlConfig::OUT_RFREMOTE:
      return "rfremote";
    default:
      return "none";
    }
  }

  bool isCveGroup()
  {
    const int id = currentIthoDeviceID();
    return currentIthoDeviceGroup() == 0x00 && (id == 0x04 || id == 0x14 || id == 0x1B || id == 0x1C || id == 0x1D);
  }

  bool pwmUsable() { return systemConfig.itho_rf_standalone != 1 && systemConfig.itho_pwm2i2c == 1; }

  bool rfco2Usable() { return systemConfig.rfInitOK && rfco2RemoteValid(systemConfig.itho_rf_co2_remote_idx); }

  bool vremoteUsable(int idx)
  {
    return systemConfig.itho_rf_standalone != 1 && idx >= 0 && idx < virtualRemotes.getMaxRemotes() && !virtualRemotes.isEmptySlot(idx);
  }

  bool rfremoteUsable(int idx)
  {
    return systemConfig.rfInitOK && idx >= 0 && idx < remotes.getMaxRemotes() && !remotes.isEmptySlot(idx) &&
           remotes.getRemoteFunction(idx) == RemoteFunctions::SEND;
  }

  int firstRfSendRemote()
  {
    for (int i = 0; i < remotes.getMaxRemotes(); i++)
      if (rfremoteUsable(i))
        return i;
    return -1;
  }

  // The output to use and its remote index; OUT_AUTO = nothing usable
  uint8_t resolveOutput(int &idx)
  {
    const Co2ControlConfig &c = co2ControlConfig;
    idx = -1;
    switch (c.output)
    {
    case Co2ControlConfig::OUT_PWM2I2C:
      return pwmUsable() ? Co2ControlConfig::OUT_PWM2I2C : Co2ControlConfig::OUT_AUTO;
    case Co2ControlConfig::OUT_RFCO2:
      idx = systemConfig.itho_rf_co2_remote_idx;
      return rfco2Usable() ? Co2ControlConfig::OUT_RFCO2 : Co2ControlConfig::OUT_AUTO;
    case Co2ControlConfig::OUT_VREMOTE:
      idx = c.remote_idx;
      return vremoteUsable(idx) ? Co2ControlConfig::OUT_VREMOTE : Co2ControlConfig::OUT_AUTO;
    case Co2ControlConfig::OUT_RFREMOTE:
      idx = c.remote_idx;
      return rfremoteUsable(idx) ? Co2ControlConfig::OUT_RFREMOTE : Co2ControlConfig::OUT_AUTO;
    default:
      break;
    }
    // automatic: PWM2I2C on a CVE / HRU 200, else the emulated CO2 remote, else a remote
    if (isCveGroup() && pwmUsable())
      return Co2ControlConfig::OUT_PWM2I2C;
    if (rfco2Usable())
    {
      idx = systemConfig.itho_rf_co2_remote_idx;
      return Co2ControlConfig::OUT_RFCO2;
    }
    if (systemConfig.itho_rf_standalone != 1 && vremoteUsable(0))
    {
      idx = 0;
      return Co2ControlConfig::OUT_VREMOTE;
    }
    idx = firstRfSendRemote();
    return idx >= 0 ? Co2ControlConfig::OUT_RFREMOTE : Co2ControlConfig::OUT_AUTO;
  }

  bool isCo2SensorSlot(int i)
  {
    if (i < 0 || i >= remotes.getMaxRemotes() || remotes.isEmptySlot(i))
      return false;
    const RemoteFunctions f = remotes.getRemoteFunction(i);
    if (f != RemoteFunctions::RECEIVE && f != RemoteFunctions::MONITOR)
      return false;
    const RemoteTypes t = remotes.getRemoteType(i);
    return t == RemoteTypes::RFTCO2 || t == RemoteTypes::ORCONCO2;
  }

  // Reading of an RF sensor slot; age in seconds, false when none
  bool slotReading(int slot, uint16_t &ppm, uint32_t &age)
  {
    uint8_t id[3];
    remotes.getRemoteIDbyIndex(slot, id);
    time_t now;
    time(&now);
    for (const auto &item : rfManager.radio.getRFdevices().device)
    {
      if (memcmp(item.destinationID, id, 3) != 0)
        continue;
      if (!co2ctl::validPpm(item.co2) || item.timestamp == 0)
        return false;
      ppm = static_cast<uint16_t>(item.co2);
      age = now >= item.timestamp ? static_cast<uint32_t>(now - item.timestamp) : 0;
      return true;
    }
    return false;
  }

  uint32_t freshSeconds()
  {
    const uint32_t lost = co2ControlConfig.lost_wait * 60UL;
    return lost < FRESH_S ? lost : FRESH_S;
  }

  // Highest fresh reading of the chosen sources, with its age in seconds
  bool highestReading(uint16_t &ppm, uint32_t &ageOut, char *source, size_t len)
  {
    bool found = false;
    const uint32_t fresh = freshSeconds();
    for (int i = 0; i < remotes.getMaxRemotes() && i < 16; i++)
    {
      if (!(co2ControlConfig.sources & (1U << i)) || !isCo2SensorSlot(i))
        continue;
      uint16_t p;
      uint32_t age;
      if (!slotReading(i, p, age) || age > fresh)
        continue;
      if (!found || p > ppm)
      {
        ppm = p;
        ageOut = age;
        strlcpy(source, remotes.getRemoteNamebyIndex(i), len);
      }
      found = true;
    }
    if (co2ControlConfig.api)
    {
      Posted copy[MAX_POSTED];
      portENTER_CRITICAL(&postedMux);
      memcpy(copy, posted, sizeof(copy));
      portEXIT_CRITICAL(&postedMux);
      for (const Posted &p : copy)
      {
        const uint32_t age = (millis() - p.ms) / 1000UL;
        if (!p.used || age > fresh)
          continue;
        if (!found || p.ppm > ppm)
        {
          ppm = p.ppm;
          ageOut = age;
          strlcpy(source, p.name, len);
        }
        found = true;
      }
    }
    return found;
  }

  bool holdActive()
  {
    return holdMs > 0 && millis() - holdStartMs < holdMs;
  }

  void setState(State s)
  {
    if (s == state)
      return;
    // a hold starts and ends with every manual command: not worth a log line
    if (s != State::MANUAL && state != State::MANUAL)
      I_LOG("CO2: control %s", stateName(s));
    state = s;
  }

  void resetRun()
  {
    curPct = -1;
    sentPct = -1;
    sentStep = -1;
    autoSent = false;
  }

  void sendLevel(uint8_t pct, bool lost)
  {
    static const char *const stepCmd[] = {"low", "medium", "high"};
    const co2ctl::Curve curve{co2ControlConfig.ppm_min, co2ControlConfig.ppm_max, co2ControlConfig.vent_min, co2ControlConfig.vent_max};

    switch (outputInUse)
    {
    case Co2ControlConfig::OUT_PWM2I2C:
      if (pct != sentPct)
        ithoSetSpeed(static_cast<uint16_t>((pct * 255) / 100), cmdOrigin::CO2CONTROL);
      break;
    case Co2ControlConfig::OUT_RFCO2:
    {
      // The unit takes a demand only in auto. Ask for auto once per run: after that a remote
      // on the unit itself wins until the unit is back in auto.
      if (!autoSent)
      {
        autoSent = true;
        if (!fanIsInAuto())
        {
          ithoExecRFCommand(static_cast<uint8_t>(outputIdx), "auto", cmdOrigin::CO2CONTROL);
          delay(200);
        }
      }
      // every minute: some units report a sensor fault when demand and CO2 stop coming
      ithoSendRFDemand(static_cast<uint8_t>(outputIdx), static_cast<uint8_t>(pct * 2), 0,
                       pct != sentPct ? cmdOrigin::CO2CONTROL : cmdOrigin::KEEPALIVE);
      if (usedPpm > 0 && remotes.getRemoteType(outputIdx) == RemoteTypes::RFTCO2)
      {
        delay(200);
        ithoSendRFCO2(static_cast<uint8_t>(outputIdx), usedPpm, cmdOrigin::KEEPALIVE);
      }
      break;
    }
    case Co2ControlConfig::OUT_VREMOTE:
    case Co2ControlConfig::OUT_RFREMOTE:
    {
      const uint8_t step = lost ? 0 : co2ctl::stepFor(co2ctl::curvePosition(pct, curve), sentStep < 0 ? 0 : static_cast<uint8_t>(sentStep));
      if (step != sentStep)
      {
        if (outputInUse == Co2ControlConfig::OUT_VREMOTE)
          ithoI2CCommand(static_cast<uint8_t>(outputIdx), stepCmd[step], cmdOrigin::CO2CONTROL);
        else
          ithoExecRFCommand(static_cast<uint8_t>(outputIdx), stepCmd[step], cmdOrigin::CO2CONTROL);
        sentStep = step;
      }
      break;
    }
    default:
      break;
    }
    sentPct = pct;
  }

  void evaluate()
  {
    const Co2ControlConfig &c = co2ControlConfig;

    int idx;
    const uint8_t out = resolveOutput(idx);
    if (out != outputInUse || idx != outputIdx)
    {
      outputInUse = out;
      outputIdx = idx;
      resetRun();
    }
    if (out == Co2ControlConfig::OUT_AUTO)
    {
      setState(State::NO_OUTPUT);
      return;
    }

    uint16_t ppm = 0;
    uint32_t age = 0;
    const bool found = highestReading(ppm, age, usedSource, sizeof(usedSource));
    haveReading = found;
    if (found)
    {
      usedPpm = ppm;
      lastValidMs = millis() - age * 1000UL;
    }

    if (holdActive())
    {
      setState(State::MANUAL);
      return;
    }
    if (state == State::MANUAL)
      resetRun(); // the fan is where the manual command left it

    bool lost = false;
    if (!found)
    {
      if (millis() - lastValidMs < c.lost_wait * 60000UL)
      {
        setState(State::WAITING);
        if (sentPct >= 0)
          sendLevel(static_cast<uint8_t>(sentPct), false); // output stays; repeats the RF frames
        return;
      }
      lost = true;
    }

    const co2ctl::Curve curve{c.ppm_min, c.ppm_max, c.vent_min, c.vent_max};
    targetPct = lost ? c.vent_min : co2ctl::targetPercent(usedPpm, curve);

    if (curPct < 0)
    {
      // start from where the fan is, so the first step obeys the ramp as well
      int start = c.vent_min;
      if (outputInUse == Co2ControlConfig::OUT_PWM2I2C)
        start = (static_cast<int>(ithoCurrentVal) * 100 + 127) / 255;
      curPct = start < c.vent_min ? c.vent_min : (start > c.vent_max ? c.vent_max : start);
    }
    curPct = co2ctl::rampToward(static_cast<uint8_t>(curPct), targetPct, c.max_step);

    setState(lost ? State::LOST : State::ACTIVE);
    sendLevel(static_cast<uint8_t>(curPct), lost);
  }
} // namespace

void co2ControlLoop()
{
  if (co2ControlConfig.enabled != 1)
  {
    if (state != State::OFF)
    {
      setState(State::OFF);
      resetRun();
      holdMs = 0;
    }
    return;
  }
  const uint32_t now = millis();
  if (state == State::OFF)
  {
    // switched on (or boot): give the sensors the lost time to report
    lastValidMs = now;
    lastCycleMs = now;
    evalNow = now > CYCLE_MS;
    state = State::WAITING;
  }
  if (state == State::MANUAL && !holdActive())
    evalNow = true; // hold over: take the fan back at once
  if (!evalNow && now - lastCycleMs < CYCLE_MS)
    return;
  evalNow = false;
  lastCycleMs = now;
  evaluate();
}

bool co2ControlPost(const char *source, int ppm)
{
  if (!co2ctl::validPpm(ppm))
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
  strlcpy(posted[slot].name, name, sizeof(posted[slot].name));
  posted[slot].ppm = static_cast<uint16_t>(ppm);
  posted[slot].ms = millis();
  posted[slot].used = true;
  portEXIT_CRITICAL(&postedMux);
  return true;
}

void co2ControlManualCommand(cmdOrigin origin, uint16_t minutes)
{
  if (co2ControlConfig.enabled != 1)
    return;
  if (origin != cmdOrigin::HTMLAPI && origin != cmdOrigin::MQTTAPI && origin != cmdOrigin::REMOTE && origin != cmdOrigin::WEB)
    return;
  const uint32_t mins = minutes > 0 ? minutes : co2ControlConfig.hold;
  if (mins == 0)
    return;
  // a timer followed by its own log call: the longer of the two stays
  const uint32_t now = millis();
  const uint32_t remaining = (holdMs > 0 && now - holdStartMs < holdMs) ? holdMs - (now - holdStartMs) : 0;
  const uint32_t wanted = mins * 60000UL;
  holdStartMs = now;
  holdMs = wanted > remaining ? wanted : remaining;
  if (state != State::OFF)
    state = State::MANUAL;
}

void co2ControlResume()
{
  holdMs = 0;
  evalNow = true;
}

void co2ControlSettingsChanged()
{
  evalNow = true;
}

bool co2ControlMenuVisible()
{
  if (co2ControlConfig.enabled == 1)
    return true;
  for (int i = 0; i < remotes.getMaxRemotes(); i++)
    if (isCo2SensorSlot(i))
      return true;
  for (const Posted &p : posted)
    if (p.used)
      return true;
  return false;
}

void getCo2ControlJSON(JsonObject root)
{
  co2ControlConfig.get(root);

  int idx;
  const uint8_t out = resolveOutput(idx);
  root["state"] = co2ControlConfig.enabled == 1 ? stateName(state) : "off";
  root["output_used"] = outputName(out);
  if (idx >= 0)
    root["output_idx"] = idx;
  if (haveReading)
  {
    root["co2"] = usedPpm;
    root["source"] = usedSource;
  }
  if (state == State::ACTIVE || state == State::LOST)
  {
    root["target"] = targetPct;
    root["level"] = curPct;
  }
  if (state == State::MANUAL && holdActive())
    root["hold_remaining"] = (holdMs - (millis() - holdStartMs)) / 1000UL;

  // what each output choice would use, for the page
  JsonObject avail = root["outputs"].to<JsonObject>();
  avail["pwm2i2c"] = pwmUsable();
  avail["rfco2"] = rfco2Usable();
  avail["vremote"] = vremoteUsable(co2ControlConfig.remote_idx);
  avail["rfremote"] = rfremoteUsable(co2ControlConfig.remote_idx);

  JsonArray sensors = root["sensors"].to<JsonArray>();
  for (int i = 0; i < remotes.getMaxRemotes() && i < 16; i++)
  {
    if (!isCo2SensorSlot(i))
      continue;
    JsonObject s = sensors.add<JsonObject>();
    s["index"] = i;
    s["name"] = remotes.getRemoteNamebyIndex(i);
    s["function"] = remotes.getRemoteFunction(i) == RemoteFunctions::MONITOR ? "monitor" : "receive";
    s["selected"] = (co2ControlConfig.sources & (1U << i)) != 0;
    uint16_t ppm;
    uint32_t age;
    if (slotReading(i, ppm, age))
    {
      s["co2"] = ppm;
      s["age"] = age;
    }
  }
  JsonArray api = root["posted"].to<JsonArray>();
  for (const Posted &p : posted)
  {
    if (!p.used)
      continue;
    JsonObject s = api.add<JsonObject>();
    s["source"] = p.name;
    s["co2"] = p.ppm;
    s["age"] = (millis() - p.ms) / 1000UL;
  }
}
