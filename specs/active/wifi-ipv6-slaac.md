# Bugfix Spec: WiFi STA gets no IPv6 address

Status: Active
Related issue: none

## Symptom

On a network with IPv6 router advertisements the add-on has no IPv6 address, not even link-local.

## Root Cause

arduino-esp32 2.x does not create the STA link-local address on connect (commented out in `WiFiGeneric.cpp`);
the app must call `WiFi.enableIpV6()`. Without link-local, lwIP never runs SLAAC, although
`CONFIG_LWIP_IPV6` and `CONFIG_LWIP_IPV6_AUTOCONFIG` are on.
The call fails silently on `STA_CONNECTED` (netif not up yet), so it is made on `STA_GOT_IP`.

## Acceptance Criteria

- [x] After connecting, the log shows "NET: got IPv6 <addr>" for link-local and the SLAAC addresses (GUA and ULA)
- [ ] Web UI and REST API answer on the IPv6 address
- [ ] IPv4-only networks and static IPv4 config behave as before

## Architecture Impact

- Touches: none (`WiFiEvent()` in `main/managers/WiFiConnectionManager.cpp`)

## Risks

- A few extra lwIP IPv6 addresses/neighbor entries in RAM (already compiled in)
- MQTT, syslog and update checks stay IPv4: 2.x `hostByName` resolves A records only
- `STA_GOT_IP` also fires after a WiFi reconnect, so link-local is recreated and logged again (harmless)

## Test Requirements

- [x] Live hardware on a dual-stack network (WPU add-on, non-CVE, 3.3.2 + this change)
- [ ] Live hardware on an IPv4-only network
- No native unit test: the change only runs inside the WiFi/lwIP stack

## Rollback Strategy

Revert the commit.

## Related Components

`main/managers/WiFiConnectionManager.cpp`
