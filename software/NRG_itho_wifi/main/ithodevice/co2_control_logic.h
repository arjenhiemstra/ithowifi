#pragma once
// CO2 control: the calculation only, no hardware. Native tests in test/test_native_co2_control.

#include <cstdint>

namespace co2ctl
{

  struct Curve
  {
    uint16_t ppmMin;  // up to here: ventMin
    uint16_t ppmMax;  // from here: ventMax
    uint8_t ventMin;  // %
    uint8_t ventMax;  // %
  };

  // 0xEFFF (never received) and 0x7FFF (sensor starting) are not readings
  inline bool validPpm(int32_t v)
  {
    return v >= 1 && v <= 10000;
  }

  // Ventilation in % for a reading: ventMin up to ppmMin, linear to ventMax at ppmMax
  inline uint8_t targetPercent(uint16_t ppm, const Curve &c)
  {
    if (c.ventMax <= c.ventMin || ppm >= c.ppmMax)
      return c.ventMax < c.ventMin ? c.ventMin : c.ventMax;
    if (ppm <= c.ppmMin || c.ppmMax <= c.ppmMin)
      return c.ventMin;
    const uint32_t span = c.ppmMax - c.ppmMin;
    const uint32_t rise = static_cast<uint32_t>(ppm - c.ppmMin) * (c.ventMax - c.ventMin);
    return static_cast<uint8_t>(c.ventMin + (rise + span / 2) / span);
  }

  // One step per minute from cur to target, at most maxStep % (0 = no limit)
  inline uint8_t rampToward(uint8_t cur, uint8_t target, uint8_t maxStep)
  {
    if (maxStep == 0 || cur == target)
      return target;
    if (target > cur)
      return (target - cur > maxStep) ? static_cast<uint8_t>(cur + maxStep) : target;
    return (cur - target > maxStep) ? static_cast<uint8_t>(cur - maxStep) : target;
  }

  // Position of pct on the curve, 0..100
  inline uint8_t curvePosition(uint8_t pct, const Curve &c)
  {
    if (c.ventMax <= c.ventMin || pct <= c.ventMin)
      return 0;
    if (pct >= c.ventMax)
      return 100;
    return static_cast<uint8_t>((static_cast<uint16_t>(pct - c.ventMin) * 100) / (c.ventMax - c.ventMin));
  }

  // Outputs that only know low/medium/high: 0, 1 or 2 for a curve position. Up at 34 and 67,
  // down again 6 lower, so a reading near a limit does not toggle the fan.
  inline uint8_t stepFor(uint8_t pos, uint8_t prev)
  {
    const uint8_t hyst = 6;
    if (prev >= 2)
      return pos >= 67 - hyst ? 2 : (pos >= 34 - hyst ? 1 : 0);
    if (prev == 1)
      return pos >= 67 ? 2 : (pos >= 34 - hyst ? 1 : 0);
    return pos >= 67 ? 2 : (pos >= 34 ? 1 : 0);
  }

} // namespace co2ctl
