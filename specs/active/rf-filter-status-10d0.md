# Feature Spec: RF filter status (10D0) requested from monitored units

Status: Active
Owner:
Related ADR(s): [ADR-0005](../../docs/adr/ADR-0005-mqtt-integration-design.md) (additive topic and command, decision unchanged)

## Summary

Orcon ventilation units report their filter status only when asked: the request `10D0 001 00` is answered with `10D0 006 00 <days remaining> <lifetime days> <remaining % x2> 0000` (FE/FF in a field means not reported). The add-on sends the request through one of its own **send** remotes to every unit that is monitored on the RF status page, on a configurable interval and on demand, and publishes the reply next to the existing RF status.

This is an Orcon only request as far as known; Itho units do not answer it. Tested with a send slot that has the copied id of a joined Orcon 15RF remote; whether a unit answers an id it does not know is not verified.

Verified on an Orcon unit on 2026-12-12 (PR #440 by Joolee): reply `0000B4000000` = 0 of 180 days left, 0 %.

## Acceptance Criteria

- [x] RF settings page: "Filter request send remote" (any send remote) and "Filter request interval (hours)", 0 = off (default)
- [x] With an interval set, the first request goes out 2 minutes after boot, then every interval; as long as no monitored unit has been heard the first request is tried again every 2 minutes. No retry rounds: a missed reply waits for the next interval
- [x] Only units that are monitored (tracked) and have shown status data are asked; one request per unit, 50 ms apart, addressed to the unit's id
- [x] A reply of at least 4 bytes from a monitored unit is decoded: days remaining (int), lifetime days (int), remaining % (float, 0.5 steps); FE/FF fields become "not available"; the request itself and the 00FF reset are ignored
- [x] MQTT: `<base>/rfstatus/<name>/10D0` with the three fields, same naming rules as the other RF status topics (`api_normalize`)
- [x] MQTT command `{"rfstatusreq":"10D0"}` (optional `rfremoteindex`, default the configured filter remote) sends a request now
- [x] Web API RF status (`GET /api/v2/rfstatus` and the v1 equivalent) lists the filter fields with the other fields of the source
- [x] Debug page button "Request 10D0 filter status"
- [x] Landing page: the heat recovery overview of an RF unit shows a "Filter remaining" tile
- [ ] Home Assistant MQTT discovery: not included, discovery gets bug fixes only. The values are available over REST
- [ ] REST command endpoint for an on-demand request (not included; MQTT and the debug page cover it)

## Architecture Impact

- MQTT: one new topic below the existing `rfstatus/<name>/` and one new command key; nothing renamed or removed
- Config: two new system settings `itho_rf_filter_poll`, `itho_rf_filter_poll_idx` (defaults keep the feature off)
- RF: packet type `FILTER10D0`, `IthoCC1101::sendRQ10D0`, `handle10D0` and a callback like the other status messages; `rfStatusSource` gains `measurements10D0`
- Timer in the system control loop next to the RF status poll; no new task, queue or manager
- Decode lives in the dependency-free `main/cc1101/rf_filter_status.h`

## Risks

- A unit that does not support the request never answers: one request per unit per interval (low airtime, interval in hours)
- The request uses the id of a send remote; when that id is copied from a real remote the unit answers that remote's id, which is harmless (a reply is not a command)

## Test Requirements

- [x] Native unit test `test_native_rf_filter`: decode (real reply, half percent steps, not available, short payloads)
- [x] Live (PR author): 2026-12-12 on an Orcon unit with a copied Orcon 15RF remote as send remote

## Rollback Strategy

Safe to `git revert`. The two settings stay in the system config file and are ignored; a retained `rfstatus/<name>/10D0` topic is left behind and harmless.

## Related Components

`main/cc1101/rf_filter_status.h`, `main/cc1101/IthoPacket.h`, `main/cc1101/IthoCC1101.{h,cpp}`, `main/ithodevice/IthoDevice.h`, `main/ithodevice/IthoStatus.cpp` (`parseRF10D0`), `main/generic_functions.{h,cpp}` (`requestRFFilterStatus`), `main/tasks/task_syscontrol.cpp`, `main/tasks/task_mqtt.cpp`, `main/api/MqttAPI.cpp`, `main/api/WebAPIv2.cpp`, `main/api/WebAPIv2Rest.cpp`, `main/websocket.cpp`, `main/config/SystemConfig.{h,cpp}`, `main/webroot_source/controls_js_sources/{html_systemsettings_cc1101.html,html_debug.html,javascript.js}`, `test/test_native_rf_filter/`
