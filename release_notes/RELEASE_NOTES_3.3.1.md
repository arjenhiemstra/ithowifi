## Version 3.3.1

Bugfix release on top of 3.3.0. No new device support, no new settings.

### Bug fixes

**Home Assistant**

- **Fan presets Timer 10/20/30min on HRU and other units without PWM2I2C** sent "timer 10min" instead of timer1, so nothing happened. The discovered fan now sends timer1, timer2 and timer3 (#433).
- **Fan entity on a CVE with PWM2I2C shows off at speed 0 and turn_on works.** The fan state follows the `<base>/state` topic, with payload on/off set (#427).
- **Firmware update entity** no longer breaks when the automatic firmware update check is off (#427).
- **RF sensors without a reading yet** (temperature, humidity, dew point, CO2, battery, motion of a joined RF sensor) no longer make Home Assistant log an error on every remotesinfo publish. The discovery templates fall back to None instead of the text 'unknown'. Thanks to polroskam (#434).

**RF**

- **Away for the emulated RFT AUTO remote.** The RFT AUTO remote type had no away command. It now sends the away frame of that remote family, and incoming away frames of that form are logged as away instead of unknown. Some units, among them the HRU ECO-fan 3, only accept this form (#436).
- **A command the remote type cannot send now returns an error** on the REST API, the old api.html and MQTT, instead of a success message with nothing on air (#436).

**Wired**

- **Changing an Itho setting no longer hangs the web server** when the unit does not answer, and a failed settings query no longer waits 3 seconds for nothing.
- **A wifi reconnect no longer stops fan control.** The reconnect runs without blocking the tasks that talk to the unit.

**Web interface**

- **Username and password fields take 32 characters**, as much as the firmware stores (#427).
- **Landing page** shows the active mode and the remaining timer, and warns when the slider and buttons have no effect: PWM2I2C on, "Force medium/auto mode" off and the fan not in medium or auto.
- **Memory box hidden on small screens.**

**Logging**

- **Fewer flash writes:** recurring RF watchdog, MQTT publish failure and low memory lines are logged once per boot or at most once per 10 minutes.

### Notes

- The websocket of the web interface is still served on port 8000 in this release.
- Firmware 3.4.0 (in development) adds timers with a free duration and more; this release only carries fixes.
