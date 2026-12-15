#pragma once
// RF filter status (10D0). The request 10D0 001 00 is answered with
// 10D0 006 00 <days remaining> <lifetime days> <remaining % x2> 0000, FE/FF = not reported.
// Verified 2026-12-12 on an Orcon unit.
// Dependency-free so the native unit tests can include it directly.

#include <cstddef>
#include <cstdint>

namespace rffilter
{

constexpr size_t MIN_STATUS_LEN = 4; // shorter: the request or the 00FF reset
constexpr int FIELDS = 3;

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

} // namespace rffilter
