## Version 3.4.0-beta4

Fourth beta of the 3.4 line. A wifi setup that works on a phone, the heat recovery overview for units on RF, filter status over RF, a search field on the Itho settings page and a firmware that is about 130 KB smaller.

### New

- **Heat recovery overview over RF.** A heat recovery unit that is only reachable over RF (HRU 400, Orcon heat recovery units) gets the same system overview on the landing page as the I2C units: heat exchanger, the air flows with their temperatures, both fans with airflow or speed, bypass and a calculated heat recovery percentage, plus humidity, CO2, pre and post heater where the unit sends them. The unit has to be tracked on the RF status page; values it does not send are left out.
- **Filter status over RF (#440 by Joolee).** Orcon units report their filter status on request; the add-on can ask for it on an interval: RF settings, "Filter request send remote" and "Filter request interval (hours)", off by default. The unit has to be monitored on the RF status page; use a send remote that is joined to it or has the copied id of a joined remote. Itho units do not answer this request. Days remaining, filter lifetime and remaining percentage are published on MQTT `rfstatus/<name>/10D0`, in the RF status of the Web API and as a "Filter remaining" tile on the heat recovery overview. On demand over MQTT with `{"rfstatusreq":"10D0"}`.
- **Search field on the Itho settings page.** Once the settings are loaded, a search field above the table filters them by text or by index number. Thanks to WouterJN (#443).

### Changes

- **Wifi setup redone, also for phones.** The wifi page and the first step of the setup wizard share one form. It scans when it opens and lists every network name once, strongest first; a tap fills in the name. After saving, the page tells whether the add-on connected and with which IP address, or why not (wrong password, network not found). The other network settings sit under "Advanced network settings". Fields are full width on a phone and the step bar of the wizard fits on a small screen.
- **Smaller firmware.** About 130 KB less flash use: the TLS code is built as client only, error names and assert texts are left out, text formatting uses the routines in the ESP32 ROM, and the settings tables are stored more compactly. A failed assert still restarts the add-on and writes a coredump, without the file and line text.

### Fixes

- **Heat recovery overview: HRU 350 and HRU ECO.** These units measure in two places, both behind the heat exchanger. The overview now shows those as "supply to house" and "exhaust air out" and leaves out the room and outdoor temperatures the unit only repeats. The frost protection pill follows the unit status instead of a start-up counter, and a negative speed or a humidity above 100 % is not shown.
- **Heat recovery overview: HRU 250-300 (#411).** The bypass was drawn the wrong way round: this unit reports 100 during heat recovery and 0 during summer bypass. Temperatures that a unit without those sensors reports as fixed values (22, 10 and 10 °C) are left out. The outdoor air temperature then comes from the sensor behind the frost valve ("mixed outside air").

- **RF (old protocol): frames cut short.** The radio could be switched off in the middle of a short frame, so an old CVE missed commands now and then. The add-on now waits until the frame is really sent.

### Firmware binary

https://github.com/arjenhiemstra/ithowifi/releases/download/Version-3.4.0-beta4/nrgitho-v3.4.0-beta4.bin
