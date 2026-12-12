## Version 3.4.0-beta1

First beta of the 3.4 line, on top of 3.3.1. New landing pages for heat pumps and Autotemp, timers with a free duration, Itho settings backup and restore, RF kWh meters and the Orcon CO2 sensor. The fixes of 3.3.1 are included.

### Highlights

- **Heat pump landing page.** On a WPU or air to water heat pump the web interface opens with a system overview: source, heat pump, house and hot water tank with the live temperatures, flows and the refrigerant circuit values, a badge with the current mode and a red badge with the active fault text.
- **Autotemp landing page.** An Autotemp opens with a system overview: distributors with the valves per room, heat source, and a card per room with temperature, setpoint, heating power and the valves. Odd valve assignments are listed as warnings. The data can be reread from the Autotemp and downloaded as JSON. The separate Rooms page is gone.
- **Timer with a free duration.** Timer commands take a `duration` of 1 to 255 minutes on the REST API, api.html, MQTT and the websocket, for RF remotes, virtual remotes and PWM2I2C. The new command `timer` needs a duration; `timer1`, `timer2` and `timer3` without a duration use the timer values of the Itho settings. The Home Assistant integration gets a matching timer action, duration number and start button in its next release.
- **Itho settings backup and restore.** The Itho settings page downloads a backup file, only after a complete fresh read of all settings, and restores all or selected settings with a read back of every written value. Failed reads and writes are retried and reported per setting. The single setting Update button verifies its write the same way.

### Features

**Heat pump (WPU)**

- **Fault texts.** Active and reported faults of the heat pump are decoded to text and shown on the Heat pump page and the landing page, published on `<base>/wpufaults` and discovered in Home Assistant as a fault binary sensor and a fault text sensor. Thanks to WouterJN.
- **Fault settings.** The Heat pump page lists the fault related settings of the unit, read only. Thanks to WouterJN.
- REST: `GET /api/v2/wpu/faults`, `GET /api/v2/wpu/fault_settings`, `POST /api/v2/wpu/fault_settings/refresh`.

**Autotemp**

- **Room data.** The valve assignment and the room values are read from the Autotemp. REST: `GET /api/v2/autotemp/rooms`, `POST /api/v2/autotemp/rooms/refresh`. Thanks to WouterJN.

**RF**

- **RF kWh meters.** The add-on polls RF energy meters, for example the meters of a Klimaatgarant installation, and publishes their counters. Switch it on under RF settings, add up to 8 meters by id with a name and a poll interval on the new kWh meters page; meters heard on air but not configured are listed with an Add button. REST `GET /api/v2/kwhmeters`, MQTT `<base>/kwhmeter/<id>`, Home Assistant energy sensors per meter.
- **Orcon CO2 sensor.** The Orcon CO2 sensor remote type now joins, sends and receives like the real sensor: timed commands for the speed buttons, away, auto, and the 8 byte demand message. Both Orcon remote types are bidirectional. Verified on a test unit for join and the speed commands; feedback on the demand message of a real sensor is welcome.
- **Away for the emulated RFT AUTO remote** and an error instead of a false success for commands a remote type cannot send (from 3.3.1).

**Web interface**

- **Landing page follows the device type.** When the device type changes after a boot the page switches between the fan controls, the heat pump overview and the Autotemp overview without a reload.
- **Update page** lists the firmware versions from the GitHub releases, stable and beta, with the release notes link.
- **Websocket on the HTTP port.** The web interface no longer needs port 8000; the websocket is served on the same port as the pages, port 8000 stays available (#425).
- **Faster page loads.** The browser keeps the web assets and the add-on answers 304 when they are unchanged.
- **Itho status table** fits a phone screen.

### Bug fixes

- **Outdoor humidity was shown at half its value** in the 31DA status, over RF and over I2C. The byte is a whole percent, like the indoor humidity. Thanks to Joolee (#437).

All fixes of 3.3.1 are included: Home Assistant fan presets, fan state and turn_on, update entity, RF sensor templates (#427, #433, #434), away for the RFT AUTO remote (#436), the settings write hang, the wifi reconnect and the 32 character credential fields.

### API

- `duration` on `POST /api/v2/command`, `POST /api/v2/vremote` and `POST /api/v2/rfremote/command`, on api.html as `duration=`, on MQTT and the websocket as a JSON field; new command `timer`.
- New endpoints: `/api/v2/wpu/faults`, `/api/v2/wpu/fault_settings`, `/api/v2/autotemp/rooms`, `/api/v2/kwhmeters`. The OpenAPI description in `docs/openapi.json` and the Swagger page are updated.
- Unknown or unsupported commands return `failreason` with the list of valid commands.

### Notes

- The simulated device of PR #379 and #381 is part of the code base but only compiled into the dev and debug builds, not into this beta.
- Manual: new sections for the heat pump and Autotemp landing pages, the settings backup, the kWh meters and the timer duration.

### Firmware binary

https://github.com/arjenhiemstra/ithowifi/releases/download/Version-3.4.0-beta1/nrgitho-v3.4.0-beta1.bin
