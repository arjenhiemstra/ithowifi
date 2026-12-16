#pragma once

#include <cstdint>

// Why the last wifi connection attempt failed, as a key for the web interface.
// The numbers are the WIFI_REASON_* codes of the disconnect event.
inline const char *wifiFailReasonKey(uint8_t reason)
{
  switch (reason)
  {
  case 0:
    return "";
  case 14:  // MIC_FAILURE
  case 15:  // 4WAY_HANDSHAKE_TIMEOUT
  case 202: // AUTH_FAIL
  case 204: // HANDSHAKE_TIMEOUT
    return "wrong_password";
  case 201: // NO_AP_FOUND
    return "not_found";
  default:
    return "other";
  }
}
