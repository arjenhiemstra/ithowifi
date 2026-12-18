## Version 3.4.0-beta5

Fifth beta of the 3.4 line. One fix on top of beta4.

### Fixes

- **RF status: monitored sources were forgotten after a restart.** Since beta4 a device that was set to "Monitor" on the RF status page came back unmonitored and without its name after every restart of the add-on, so its values were no longer published on MQTT and the Web API and the heat recovery overview over RF stayed empty. The stored list itself was not lost: after the update to beta5 the monitored devices and their names are back without setting them again.

### Firmware binary

https://github.com/arjenhiemstra/ithowifi/releases/download/Version-3.4.0-beta5/nrgitho-v3.4.0-beta5.bin
