#pragma once
// RAMSES 10D0 filter status. RQ 10D0 001 00 is answered with
// RP 10D0 006 00 <days remaining> <lifetime days> <remaining % x2> 0000, FE/FF = not reported
// (same layout as ramses_rf). Verified 2026-12-12 on an Orcon/Itho unit.
// Dependency-free so the native unit tests can include it directly.

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace rffilter
{

constexpr size_t MIN_STATUS_LEN = 4; // shorter: RQ or the W 00FF reset
constexpr int FIELDS = 3;

constexpr uint32_t FIRST_ROUND_MS = 120000U;
constexpr uint8_t RETRIES = 2;
constexpr uint32_t RETRY_MS = 30000U;

struct Field
{
  bool valid{false};
  float value{0};
};

struct Status
{
  Field field[FIELDS];
};

inline bool rawValid(uint8_t raw) { return raw != 0xFE && raw != 0xFF; }

inline bool decode10D0(const uint8_t *payload, size_t len, Status &out)
{
  if (payload == nullptr || len < MIN_STATUS_LEN)
    return false;
  for (int i = 0; i < FIELDS; i++)
  {
    const uint8_t raw = payload[1 + i];
    out.field[i].valid = rawValid(raw);
    out.field[i].value = !out.field[i].valid ? 0.0f : (i == 2 ? raw / 2.0f : static_cast<float>(raw));
  }
  return true;
}

struct HaSensor
{
  const char *idSuffix;
  const char *nameSuffix;
  const char *unit;
  const char *devClass;
};
constexpr HaSensor HA_SENSORS[FIELDS] = {
    {"filter_remaining_days", "Filter remaining", "d", "duration"},
    {"filter_lifetime_days", "Filter lifetime", "d", "duration"},
    {"filter_remaining_perc", "Filter remaining %", "%", nullptr}};

// A field that is not reported is published as "not available"; 'None' makes HA show unknown
inline int valueTemplate(const char *key, char *out, size_t outLen)
{
  return snprintf(out, outLen, "{{ value_json['%s'] if value_json['%s'] is number else 'None' }}", key, key);
}

// 32 bit like millis() on the ESP32, so the wrap is handled the same in the host tests
inline bool repliedSince(uint32_t lastReplyMs, uint32_t sinceMs)
{
  return lastReplyMs != 0 && static_cast<int32_t>(lastReplyMs - sinceMs) >= 0;
}

enum class Action
{
  None,
  Round,
  Retry
};

struct Schedule
{
  bool started{false};
  bool noTargets{false}; // e.g. right after boot, before the fan sent its status
  uint32_t roundStart{0};
  uint32_t lastAttempt{0};
  uint8_t retriesLeft{0};

  Action next(uint32_t now, uint8_t intervalHours) const
  {
    if (intervalHours == 0)
      return Action::None;
    if (noTargets)
      return now - lastAttempt >= RETRY_MS ? Action::Round : Action::None;
    const uint32_t interval = intervalHours * 3600000U;
    if (started ? (now - roundStart >= interval) : (now >= FIRST_ROUND_MS))
      return Action::Round;
    if (retriesLeft > 0 && now - lastAttempt >= RETRY_MS)
      return Action::Retry;
    return Action::None;
  }

  void done(Action a, uint32_t now, int requestsSent)
  {
    if (a == Action::Round)
    {
      lastAttempt = now;
      noTargets = requestsSent <= 0;
      if (noTargets)
        return;
      started = true;
      roundStart = now;
      retriesLeft = RETRIES;
    }
    else if (a == Action::Retry)
    {
      lastAttempt = now;
      retriesLeft = requestsSent > 0 ? retriesLeft - 1 : 0;
    }
  }
};

} // namespace rffilter
