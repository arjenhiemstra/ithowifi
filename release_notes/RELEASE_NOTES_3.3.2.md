## Version 3.3.2

Bugfix release on top of 3.3.1. No new device support, no new settings.

### Bug fixes

- **Outdoor humidity of the 31DA message was shown at half its value**, both over RF and over I2C. Thanks to Joolee (#437).
- **Away button for the emulated RFT AUTO remote.** 3.3.1 added the away command for that remote type, but the RF devices page and the Home Assistant preset lists did not get it, so there was no button. The command over the API already worked (#436).
- **MQTT: no stray "unknown command" response.** After every command the add-on clears the retained `cmd` topic; that empty payload came back as a command and produced a failed response with an empty command. It is ignored now.

### Firmware binary

https://github.com/arjenhiemstra/ithowifi/releases/download/Version-3.3.2/nrgitho-v3.3.2.bin
