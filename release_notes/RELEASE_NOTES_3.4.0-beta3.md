## Version 3.4.0-beta3

Third beta of the 3.4 line. System overviews on the landing page for DemandFlow / QualityFlow units and heat recovery units, a tidier Autotemp overview, the fixes of 3.3.2, and Home Assistant MQTT discovery and Domoticz MQTT marked as deprecated. The Home Assistant integration 0.17.0 uses the new zones endpoint.

### New

- **DemandFlow / QualityFlow overview.** The landing page of a DemandFlow or QualityFlow shows the system as a drawing: the fan unit on top, the plenum with its CO2 and the twelve valves with their rooms on both sides, with CO2, airflow, humidity and valve position per zone. Every zone can be given a name. The frame around the fan buttons shows which remote they use.
- **DemandFlow zones over REST.** `GET /api/v2/demandflow/zones` returns the zones with their values and names, `PUT /api/v2/demandflow/zones` sets the names.
- **Heat recovery unit overview.** The HRU 350, HRU ECO, HRU 250/300 and HRU 200 get a system overview above the fan controls on the landing page: the heat exchanger, the four air flows with their temperatures, both fans, bypass, frost valve and a calculated heat recovery percentage, with CO2, humidity, balance and the filter counter where the unit reports them.

### Changes

- **Autotemp overview.** The master distributor is drawn at the bottom and the sub distributors above it. Valve positions after the last valve in use are left out, so the drawing is no wider than needed.
- **Home Assistant MQTT discovery deprecated.** The MQTT settings page marks the discovery switch and topic prefix as deprecated: bug fixes only from now on, removal in firmware 4.x. The Home Assistant integration (REST API) and the haithowifi MQTT integration are the alternatives; the MQTT API itself is not affected.
- **Domoticz MQTT deprecated.** The Domoticz MQTT setting (in/out topics, device and sensor IDX) is marked deprecated the same way, removal in firmware 4.x; the Domoticz plugin (REST API) replaces it.
- **Home Assistant MQTT discovery: kWh meter and heat pump fault entities removed.** The energy sensors per RF kWh meter and the heat pump "Fault" and "Current fault" entities that beta1 added to the MQTT discovery are no longer announced. Building the discovery set for a heat pump already pushes the add-on's memory to its limit, so MQTT discovery gets fixes only from now on and no new entities. The data itself stays on MQTT (`<base>/kwhmeter/<id>`, `<base>/wpufaults`) and REST; the Home Assistant integration (REST API) offers both as entities. Entities that Home Assistant created from the earlier discovery stay as orphans and can be removed from the device page.

### Fixes

- **Autotemp valve failure badge.** The badge on the Autotemp overview only showed on some Autotemp versions, because the status item has a different name per version. It shows on all of them now.
- **Outdoor humidity of the 31DA message was shown at half its value**, both over RF and over I2C. Thanks to Joolee (#437). Also in 3.3.2.
- **Away button for the emulated RFT AUTO remote.** The RF devices page and the Home Assistant preset lists did not offer the away command for that remote type (#436). Also in 3.3.2.

### Firmware binary

https://github.com/arjenhiemstra/ithowifi/releases/download/Version-3.4.0-beta3/nrgitho-v3.4.0-beta3.bin
