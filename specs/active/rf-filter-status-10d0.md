# Feature Spec: RF filter status (10D0) requested from monitored fans

Status: Active
Owner:
Related ADR(s): [ADR-0005](../../docs/adr/ADR-0005-mqtt-integration-design.md) (additive topic and command, decision unchanged)

## Summary

Ventilation units report their filter status only when asked: `RQ 10D0 001 00` is answered with `RP 10D0 006 00 <days remaining> <lifetime days> <remaining % x2> 0000` (same layout as ramses_rf `HvacFilterChangePayload`; FE/FF in a field means not reported). Until now the add-on only decoded what the unit broadcasts (31DA, 31D9), so filter status needed a second RF gateway. The add-on now sends the request through one of its own **send** remotes to every fan that is monitored on the RF status page, on a configurable interval and on demand, and publishes the reply next to the existing RF status.

Verified on an Orcon/Itho unit on 2026-12-12: `RP 10D0 006 0000B4000000` = 0 of 180 days left, 0 %, published within 20 ms of the request.

## Acceptance Criteria

- [x] RF settings page: "Filter request send remote" (any send remote, also non-bidirectional ones) and "Filter request interval (hours)", 0 = off (default)
- [x] With an interval set, the first round goes out 2 minutes after boot, then every interval; fans that did not answer are asked again up to 2 times, 30 s apart; a round that finds no monitored fan with status data yet (the fan has not broadcast since boot) is tried again every 30 s, without sending anything
- [x] Only fans that are monitored (tracked) and have shown 31DA/31D9 data are asked; one request per fan, 50 ms apart, addressed to the fan's id
- [x] RP (or I) 10D0 of at least 4 bytes from a monitored fan is decoded: days remaining (int), lifetime days (int), remaining % (float, 0.5 steps); FE/FF fields become "not available"; RQ and the W 00FF reset are ignored
- [x] MQTT: retained `<base>/rfstatus/<name>/10D0` with the three fields after every reply, same naming rules as `31DA`/`31D9` (`api_normalize`)
- [x] MQTT command `{"rfstatusreq":"10D0"}` (optional `rfremoteindex`, default the configured filter remote) sends a round now; response "10D0 request sent", or fail with "unsupported request, options: 10D0", "remote must be a send remote", "no tracked fan with RF status data"
- [x] Web API RF status (`GET /api/v2/rfstatus` and the v1 equivalent) lists the 10D0 fields with the 31DA/31D9 fields of the source
- [x] Debug page button "Request 10D0 filter status" (websocket `rfstatusreq` with opcode `10D0`)
- [x] HA discovery: three sensors per monitored fan that answered (`<name> Filter remaining`, `Filter lifetime` in days, `Filter remaining %`) on `rfstatus/<name>/10D0`; a field the unit does not report shows as unknown; discovery is republished on the first reply after boot
- [ ] REST command endpoint for an on-demand request (not included; MQTT and the debug page cover it)

## Architecture Impact

- MQTT: one new topic below the existing `rfstatus/<name>/` and one new command key; nothing renamed or removed. [ADR-0005](../../docs/adr/ADR-0005-mqtt-integration-design.md) checked: the decision is unchanged, so no ADR update
- Config: two new system settings `itho_rf_filter_poll`, `itho_rf_filter_poll_idx` in the existing format (defaults keep the feature off)
- RF: packet type `FILTER10D0`, `IthoCC1101::sendRQ10D0`, `handle10D0` and a callback like 31DA/31D9; `rfStatusSource` gains `measurements10D0` and `last10D0Ms`
- Poll from the system control loop next to the RF status poll; no new task, queue or manager
- HA discovery components (`addHADiscoveryRFFilter`), like the kWh meter sensors
- Decode, reply check, schedule and the HA sensor table live in the dependency-free `main/cc1101/rf_filter_status.h`

## Risks

- A fan that does not support 10D0 never answers: each round then costs 3 requests per fan per interval (low airtime, interval in hours)
- The request uses the id of a send remote; when that id is copied from a real remote the fan answers that remote's id, which is harmless (an RP is not a command)
- Flash/RAM: about 1 KB code, a vector of 3 measurements per monitored fan

## Test Requirements

- [x] Native unit test `test_native_rf_filter`: decode (real reply, half percent steps, not available, short payloads), wrap-safe reply check, poll schedule (off, first round, retries, early stop, interval, no fan known yet after boot), HA value template and sensor table
- [x] Live: 2026-12-12 on an Orcon/Itho unit with a copied Orcon 15RF remote as send remote: scheduled round and MQTT command both answered, MQTT payload and ramses_rf log compared
- [ ] Live-hardware pytest (`tests/mqtt/`): manual verification only so far

## Rollback Strategy

Safe to `git revert`. The two settings stay in the system config file and are ignored; the retained `rfstatus/<name>/10D0` topic is left behind and harmless.

## Related Components

`main/cc1101/rf_filter_status.h`, `main/cc1101/IthoPacket.h`, `main/cc1101/IthoCC1101.{h,cpp}`, `main/ithodevice/IthoDevice.h`, `main/ithodevice/IthoStatus.cpp` (`parseRF10D0`), `main/ithodevice/devices/error_info_labels.h`, `main/generic_functions.{h,cpp}` (`requestRFFilterStatus`), `main/HADiscovery.cpp`, `main/tasks/task_syscontrol.cpp`, `main/tasks/task_cc1101.cpp`, `main/tasks/task_mqtt.cpp`, `main/api/MqttAPI.cpp`, `main/api/WebAPIv2.cpp`, `main/api/WebAPIv2Rest.cpp`, `main/websocket.cpp`, `main/config/SystemConfig.{h,cpp}`, `main/webroot_source/controls_js_sources/{html_systemsettings_cc1101.html,html_debug.html,javascript.js}`, `build_script.py` (OpenAPI MQTT command), `test/test_native_rf_filter/`
