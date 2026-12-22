# Feature Spec: filter reset over MQTT for the HRU 300 ECO

Status: Active
Owner:
Related ADR(s): [ADR-0005](../../docs/adr/ADR-0005-mqtt-integration-design.md) (new command and topic, decision unchanged)

## Summary

The HRU 300 ECO warns when the filter has to be cleaned (W01) or replaced (W02). Until now you could only reset this on the display. The add-on sends the same message as the filter menu of the display (4F33, menu 4) over I2C. Requested in #362.

- `{"filter_reset":"cleaned"}` on `<base>/cmd`: filter timer 0, cleanings + 1, clears W01
- `{"filter_reset":"replaced"}`: filter timer and cleanings 0, clears W01 and W02
- Result on `<base>/filterreset` (retained): `{"action":"cleaned","result":"done","before":{"filter_days":139,"cleanings":1},"after":{"filter_days":0,"cleanings":2},"timestamp":1797971282}`

The unit accepts the message with or without a warning. Every message counts and nothing can undo it. The reply does not show whether the reset ran, and it can get lost. So the add-on reads the 4210 counters before and after:

| Result | Meaning |
|---|---|
| `done` | the counters show the reset |
| `not_done` | sent twice, the counters did not change |
| `unknown` | the counters could not be read afterwards, or do not show what happened |
| `not_sent` | the counters could not be read before, nothing was sent |

The result is about the counters, not about the warning. `cleaned` while W02 is up gives `done`, and W02 stays until `replaced`.

This does not need a joined remote. The RF command `filterreset` for joined send remotes, also from #362, is a separate feature.

## Acceptance Criteria

- [x] `itho_4f33` is in the system settings and is off by default
- [x] With the setting off, on another device or with an unknown action, the command gets a fail response with the reason and nothing goes to the unit
- [x] The two messages are fixed bytes. Menu 3 of the same message is the zone set-up, which the unit only leaves with a power cycle
- [x] The add-on sends the message a second time only when the counters show that nothing changed, and never a third time
- [x] A second command within a minute after the result is refused, so a double press does not count twice
- [x] Other I2C jobs run during the 5 seconds between the message and the check
- [x] The counters in the status are read again after a reset when `itho_4210` is on

## Architecture Impact

- MQTT: new command key on `<base>/cmd` and a new topic `<base>/filterreset`. Existing topics do not change. No REST endpoint
- Config: one new key in the system config

## Risks

- The menu number depends on the model. It is checked on an HRU 300 ECO Duo Zone (hw 11, fw 10). The HRU 250 has the same device type and is accepted too. According to the unit's firmware, other models refuse the message
- An automation can send the command without a filter being cleaned. The settings, the API page and the manual say that every command counts
- `replaced` with both counters already 0 leaves no trace, so the result is `unknown`

## Test Requirements

- [x] Native unit test `test_native_i2c_service`: both messages, the counters, the action names and the result
- [x] Simulated unit, not in the repo: lost reply, lost message, no counters before or after, double command
- [x] Live on an HRU 300 ECO Duo Zone (hw 11, fw 10): `cleaned`, `replaced`, `cleaned`, `cleaned`. The cleanings went 2, 3, 0, 1, 2 and the filter timer from 2 days to 0. Each reset took one message
- [x] Live: a refused command with the setting off, and with an unknown action
- [x] Emulated, not in the repo: the firmware of the unit with W01 and W02 up. `cleaned` clears W01 and leaves W02 up, `replaced` clears both
- [ ] Live: clearing W01 and W02. The unit showed no warning during the test, and no command can bring one up
- [ ] Live, automated: `tests/mqtt/test_mqtt_responses.py`, a refused command only. Written, not run yet

## Rollback Strategy

Safe to `git revert`. Older firmware ignores the config key.

## Related Components

`main/ithodevice/FilterReset.{h,cpp}`, `main/ithodevice/i2c_service.h`, `main/api/WebAPIv2.cpp` (`processFilterReset`), `main/api/MqttAPI.cpp`, `main/tasks/task_mqtt.cpp`, `main/tasks/task_syscontrol.cpp`, `main/config/SystemConfig.{h,cpp}`, `main/webroot_source/controls_js_sources/{html_systemsettings_start.html,html_api.html,javascript.js}`
