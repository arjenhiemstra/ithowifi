#pragma once
// Humidity control: detection of a fast humidity rise (a shower), no hardware.
// Native tests in test/test_native_hum_control.

#include <cstdint>

namespace humctl
{

  // All humidity values in 0.1 %RH, rates in 0.1 %RH per minute
  struct Rule
  {
    uint16_t riseRate; // a sample rising faster than this counts
    uint8_t samples;   // rising samples in a row
    uint16_t minRise;  // and this much rise since the streak started
    uint16_t dropRate; // falling faster than this ends the boost, 0 = off
  };

  struct Detector
  {
    bool has{false};
    int16_t prev{0};
    uint32_t prevMs{0};
    uint8_t streak{0};
    int16_t start{0};
    int16_t rate{0}; // of the last sample, for the page
  };

  enum class Event : uint8_t
  {
    NONE,
    RISE,
    DROP
  };

  constexpr uint32_t MIN_GAP_MS = 5000UL;    // samples closer together say nothing about the rate
  constexpr uint32_t MAX_GAP_MS = 900000UL;  // after this long the previous sample is history

  inline bool validHum(int32_t v10)
  {
    return v10 >= 10 && v10 <= 1000;
  }

  inline Event feed(Detector &d, int16_t hum, uint32_t nowMs, const Rule &r)
  {
    if (!d.has || nowMs - d.prevMs > MAX_GAP_MS)
    {
      d.has = true;
      d.prev = hum;
      d.prevMs = nowMs;
      d.streak = 0;
      d.rate = 0;
      return Event::NONE;
    }
    const uint32_t dt = nowMs - d.prevMs;
    if (dt < MIN_GAP_MS)
      return Event::NONE;

    int32_t rate = (static_cast<int32_t>(hum - d.prev) * 60000) / static_cast<int32_t>(dt);
    if (rate > 30000)
      rate = 30000;
    if (rate < -30000)
      rate = -30000;
    d.rate = static_cast<int16_t>(rate);

    Event ev = Event::NONE;
    if (rate > r.riseRate)
    {
      if (d.streak == 0)
        d.start = d.prev; // humidity just before the first rising sample
      if (d.streak < 255)
        d.streak++;
      if (d.streak >= r.samples && hum - d.start >= r.minRise)
      {
        d.streak = 0; // so it can fire again on the next streak
        ev = Event::RISE;
      }
    }
    else
    {
      d.streak = 0;
      if (r.dropRate > 0 && rate < -static_cast<int32_t>(r.dropRate))
        ev = Event::DROP;
    }
    d.prev = hum;
    d.prevMs = nowMs;
    return ev;
  }

} // namespace humctl
