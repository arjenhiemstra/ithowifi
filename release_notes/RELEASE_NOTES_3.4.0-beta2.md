## Version 3.4.0-beta2

### Fixes

- **Heat pump energy counters were 10x and 100x off (#438, #439 by WouterJN).** The energy counters of the counters query (`itho_4210`) were published raw: the four E-consumption counters are in units of 10 kWh and the two source energy counters in units of 0.01 MWh. They are scaled to kWh and MWh now, so the heat pump landing page shows 410 kWh and 2.56 MWh instead of 41 kWh and 256 MWh. The page prefers the exact E-consumption values from the status message and falls back to the counters. The published values of these six counters change on REST, MQTT and websocket; Home Assistant long term statistics on them will show a jump.

### Changes

- **Outside temperature for heat pumps, REST and MQTT aligned.** `POST /api/v2/wpu/outside_temp` takes decimals (`"temp": 12.5`) and the optional temporary value with an expiry (`"temporary_temp"`, `"valid_until"`) that MQTT already had. Without a temporary value the message now says "not set" for it instead of 0.0 C with an expired time. MQTT `outside_temp` gets the same checks as REST: temperatures outside -100 to 100 C and a temporary value without `valid_until` are refused with a fail response instead of being sent.
- **MQTT: no stray "unknown command" reply.** After every command the add-on clears the retained `cmd` topic; that empty payload came back as a command and produced a failed response with an empty command. It is ignored now.
- **Activated settings over REST.** `GET /api/v2/settings` without an index returns whether the settings API is on and the indexes activated for writing, with the labels of the connected unit. The Home Assistant integration uses it to offer those settings as number entities.
- **Autotemp room names.** On the Autotemp landing page you can give every room (thermostat A to L) a name under "Room names". The names are stored on the add-on, shown on the room cards, returned per room in `GET /api/v2/autotemp/rooms` and set with `PUT /api/v2/autotemp/rooms`; the Home Assistant integration names the room devices after them.
