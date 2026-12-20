## Version 3.4.0-beta5

Fifth beta of the 3.4 line. The add-on can now control the fan itself on CO2 and on humidity, without home automation software. Plus the HRU ECO 150 as its own device and one fix on top of beta4.

### New

- **CO2 control (#446).** New menu item "CO2 control". The add-on sets the fan from CO2 readings, with the same kind of settings as a CO2 remote: a ventilation level at a low ppm value, a level at a high ppm value and a maximum change per minute. Readings come from RF CO2 sensors that are joined to the add-on (function receive or monitor only) or from any other sensor that posts its value to `POST /api/v2/co2control/measurement`. A sensor is joined to the unit or to the add-on for this, not to both. A manual command pauses the control for a set time; when the sensor is lost the fan stays where it is for a set time and then goes to the minimum level. Off by default.
- **Humidity control.** New menu item "Humidity control", shown when a humidity reading is available. A fast rise of the humidity, as in a shower, starts a fan boost for a set time; a fast drop ends it early. The rise rate, the number of rising readings in a row, the total rise, the boost level and the run time are settings. Readings come from the humidity sensor of the add-on or unit, from RF sensors joined to the add-on that report humidity, or from `POST /api/v2/humcontrol/measurement`. A boost can also be started and stopped by hand on the page. A manual command ends the boost and blocks a new one for a set time. With CO2 control on, the higher of the two levels is used. Off by default.
- **Fan output for both controls.** On a CVE and on the HRU ECO 150 and 200 the controls set the speed directly (PWM2I2C). On other units they use an RF CO2 remote of the add-on, and if there is none a virtual remote or RF remote. The choice is made automatically and can be changed on the page.
- **HRU ECO 150.** This unit is now recognised as its own device, with its own settings and status labels, and uses the direct speed control like the CVE and the HRU ECO 200. It gets the heat recovery overview on the landing page like the HRU ECO 200. Not yet confirmed on a real HRU ECO 150: feedback is welcome.

### Changes

- **Remotes: warning when the type changes and the id stays the same (#444).** A unit keeps the pairing it has for an id, so a remote that was joined as another type can be ignored after a type change. The remotes pages now ask for confirmation and advise to give the remote a new id and join it again.

### Fixes

- **RF status: monitored sources were forgotten after a restart.** Since beta4 a device that was set to "Monitor" on the RF status page came back unmonitored and without its name after every restart of the add-on, so its values were no longer published on MQTT and the Web API and the heat recovery overview over RF stayed empty. The stored list itself was not lost: after the update to beta5 the monitored devices and their names are back without setting them again.

### API

- `GET` and `PUT /api/v2/co2control`, `POST /api/v2/co2control/measurement`
- `GET` and `PUT /api/v2/humcontrol`, `POST /api/v2/humcontrol/measurement`

### Firmware binary

https://github.com/arjenhiemstra/ithowifi/releases/download/Version-3.4.0-beta5/nrgitho-v3.4.0-beta5.bin
