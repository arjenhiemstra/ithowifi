# Feature Spec: 4210 counters with HRU 250/300 names

Status: Active
Owner:
Related ADR(s): [ADR-0005](../../docs/adr/ADR-0005-mqtt-integration-design.md) (additive keys in an existing topic, decision unchanged)

## Summary

The HRU 250/300 answers the 4210 counter query with five values, but the add-on publishes them under heat pump names, for example the filter timer as `DHW pump on (h)`. The on/off setting for the counters becomes a choice between off, wpu and hru. In hru mode the values get their own names.

| Value | Name | Normalized name |
|---|---|---|
| 0 | `Operating days` | `operating-days` |
| 1 | `Operating hours` (0-23, the hours of the current operating day) | `operating-hours` |
| 2 | `Filter timer (days)`, since the last filter reset | `filter-timer_days` |
| 3 | `Filter cleaned (count)`, since the last filter replacement | `filter-cleaned_count` |
| 4 | `Lifespan counter (h)`, stops at 65535 | `lifespan-counter_h` |

The order comes from the `Counters_V10` table of the Itho service tool and the firmware of an HRU 300 ECO, and matches the values read from that unit.

## Acceptance Criteria

- [x] System settings and the wizard offer wpu, hru and off for the counters
- [x] `itho_4210` keeps 0 = off and 1 = wpu, 2 = hru is new. A saved config keeps its behaviour
- [x] In wpu mode the names, the values and the limit of 26 counters are unchanged
- [x] In hru mode `<base>/ithostatus` and `GET /api/v2/ithostatus` have the five names above, normalized with `api_normalize`
- [x] In hru mode a reply with more than five values is logged as an error and not published
- [x] The wizard still selects wpu for a heat pump and off for all other devices

## Architecture Impact

- MQTT and REST: new keys in the existing status object, only in hru mode. Nothing is renamed or removed in wpu mode
- Config: `itho_4210` gets a third value. The config format does not change

## Risks

- A user who reads the counters of an HRU under the heat pump names has to update the integration after choosing hru. Until then nothing changes
- Mode changes show after the next successful counter query, 1 hour by default, or after a restart. Until then the old names stay. A failed query keeps the previous names and values, as before
- Whether other HRU types use the same five counters is not verified
- Flash: five label pairs, no extra RAM

## Test Requirements

- [x] Native unit test `test_native_counter_labels`: both label tables, no HRU counter name equal to a status name
- [x] Native unit test `test_native_config`: default and round trip of the three modes
- [x] Live, manual: 2026-12-22 on an HRU 300 ECO (hw 11, fw 10), dev build on 3.4.0-beta5, `api_normalize` off
  - REST: hru mode shows the five new names and none of the old ones, wpu mode the reverse. The values are the same in both modes: 1984, 8, 2, 2, 47624
  - MQTT: Home Assistant received the same names and values on `<base>/ithostatus` in both modes
  - The add-on's own poll applied both mode changes without a restart, with the counter interval set to 30 s
- [ ] Live, automated: `tests/mqtt/test_mqtt_state.py` checks the five names on an HRU 250/300 in hru mode. Written, not run yet
- [ ] Not tested live: the normalized names, a heat pump in wpu mode, and the counters choice in the wizard

## Rollback Strategy

Safe to `git revert`. A config with `itho_4210` = 2 then behaves as off, because the old code only acts on 1.

## Related Components

`main/ithodevice/devices/hru250_300.h`, `main/ithodevice/IthoStatus.cpp` (`sendQueryCounters`), `main/generic_functions.cpp`, `main/handlers/I2CQueryHandlers.cpp`, `main/tasks/task_syscontrol.cpp`, `main/config/SystemConfig.h`, `main/webroot_source/controls_js_sources/{html_systemsettings_start.html,html_wizard.html,javascript.js}`, `test/test_native_counter_labels/`, `test/test_native_config/`
