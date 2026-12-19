#include "ithodevice/VentOutput.h"

#include "config/IthoRemote.h"
#include "config/SystemConfig.h"
#include "generic_functions.h"
#include "ithodevice/IthoDevice.h"

namespace ventout
{
  static bool isCveGroup()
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

  static int firstRfSendRemote()
  {
    for (int i = 0; i < remotes.getMaxRemotes(); i++)
      if (rfremoteUsable(i))
        return i;
    return -1;
  }

  uint8_t resolve(uint8_t wanted, int wantedIdx, int &idx)
  {
    idx = -1;
    switch (wanted)
    {
    case OUT_PWM2I2C:
      return pwmUsable() ? OUT_PWM2I2C : OUT_AUTO;
    case OUT_RFCO2:
      idx = systemConfig.itho_rf_co2_remote_idx;
      return rfco2Usable() ? OUT_RFCO2 : OUT_AUTO;
    case OUT_VREMOTE:
      idx = wantedIdx;
      return vremoteUsable(idx) ? OUT_VREMOTE : OUT_AUTO;
    case OUT_RFREMOTE:
      idx = wantedIdx;
      return rfremoteUsable(idx) ? OUT_RFREMOTE : OUT_AUTO;
    default:
      break;
    }
    // automatic: PWM2I2C on a CVE / HRU 150 / HRU 200, else the emulated CO2 remote, else a remote
    if (isCveGroup() && pwmUsable())
      return OUT_PWM2I2C;
    if (rfco2Usable())
    {
      idx = systemConfig.itho_rf_co2_remote_idx;
      return OUT_RFCO2;
    }
    if (vremoteUsable(0))
    {
      idx = 0;
      return OUT_VREMOTE;
    }
    idx = firstRfSendRemote();
    return idx >= 0 ? OUT_RFREMOTE : OUT_AUTO;
  }

  const char *name(uint8_t output)
  {
    switch (output)
    {
    case OUT_PWM2I2C:
      return "pwm2i2c";
    case OUT_RFCO2:
      return "rfco2";
    case OUT_VREMOTE:
      return "vremote";
    case OUT_RFREMOTE:
      return "rfremote";
    default:
      return "none";
    }
  }

  void availabilityJSON(JsonObject obj, int remoteIdx)
  {
    obj["pwm2i2c"] = pwmUsable();
    obj["rfco2"] = rfco2Usable();
    obj["vremote"] = vremoteUsable(remoteIdx);
    obj["rfremote"] = rfremoteUsable(remoteIdx);
  }
} // namespace ventout
