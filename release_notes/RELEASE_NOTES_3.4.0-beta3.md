## Version 3.4.0-beta3

Third beta of the 3.4 line.

### Changes

- **Home Assistant MQTT discovery deprecated.** The MQTT settings page marks the discovery switch and topic prefix as deprecated: bug fixes only from now on, removal in firmware 4.x. The Home Assistant integration (REST API) and the haithowifi MQTT integration are the alternatives; the MQTT API itself is not affected.
- **Domoticz MQTT deprecated.** The Domoticz MQTT setting (in/out topics, device and sensor IDX) is marked deprecated the same way, removal in firmware 4.x; the Domoticz plugin (REST API) replaces it.
- **Home Assistant MQTT discovery: kWh meter and heat pump fault entities removed.** The energy sensors per RF kWh meter and the heat pump "Fault" and "Current fault" entities that beta1 added to the MQTT discovery are no longer announced. Building the discovery set for a heat pump already pushes the add-on's memory to its limit, so MQTT discovery gets fixes only from now on and no new entities. The data itself stays on MQTT (`<base>/kwhmeter/<id>`, `<base>/wpufaults`) and REST; the Home Assistant integration (REST API) offers both as entities. Entities that Home Assistant created from the earlier discovery stay as orphans and can be removed from the device page.

### Development builds

- DemandFlow / QualityFlow landing page, zones endpoint `GET/PUT /api/v2/demandflow/zones`, zone names, the remote in use shown above the fan buttons.
- Heat recovery units (HRU 350, HRU ECO, HRU 250/300, HRU 200) get a system overview above the fan controls on the landing page: heat exchanger, the four air flows with their temperatures, fans, bypass, frost valve and a calculated heat recovery percentage.
- Autotemp landing page: the master distributor is drawn at the bottom, valve positions after the last valve in use are left out, and the valve failure badge now shows on every Autotemp version.
