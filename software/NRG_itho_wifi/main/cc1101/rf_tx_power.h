#pragma once

#include <cstdint>

// TX power of a send remote as a CC1101 PA table value.
// A stored value of 0 means "auto": the default for the connected Itho device.
namespace rftxpower
{
  constexpr uint8_t AUTO = 0x00;
  constexpr uint8_t MIN = 0x03;  // -30 dBm
  constexpr uint8_t MID = 0x84;  // +5 dBm
  constexpr uint8_t MAX = 0xC0;  // +10 dBm

  // devId: I2C device id of the Itho unit, 0 = none (RF standalone)
  inline uint8_t defaultFor(uint8_t devId)
  {
    // add-on sits inside the unit (CVE, HRU 150/200): lowest power
    if (devId == 0x1B || devId == 0x1C || devId == 0x1D || devId == 0x14 || devId == 0x04)
      return MIN;
    if (devId != 0)
      return MID;
    return MAX;
  }

  // Value read from the remotes file. Only a send remote has a chosen power:
  // in any other slot 0xC0 is the old "never set" value.
  inline uint8_t fromStored(uint8_t stored, bool isSendRemote)
  {
    return (!isSendRemote && stored == MAX) ? AUTO : stored;
  }

  inline uint8_t effective(uint8_t stored, uint8_t devId)
  {
    return stored == AUTO ? defaultFor(devId) : stored;
  }
}
