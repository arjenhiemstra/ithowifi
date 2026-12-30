![NRG.Watch logo](images/00-nrgwatch-logo.png)

# Itho WiFi add-on: User Manual

**Version:** V1.13

**Date:** 14-06-2026

| | |
|---|---|
| ![CVE add-on revision 1.x](images/01-addon-cve-rev1.jpg) | ![CVE add-on revision 2.x](images/02-addon-cve-rev2.jpg) |
| **CVE add-on revision 1.x** | **CVE add-on revision 2.x** |
| ![Non-CVE add-on revision 1.x](images/03-addon-noncve-rev1.jpg) | |
| **Non-CVE add-on revision 1.x** | |

---

## Table of Contents

- [Foreword](#foreword)
- [Physical Installation CVE Add-on](#physical-installation-cve-add-on)
- [Physical Installation non-CVE Add-on](#physical-installation-non-cve-add-on)
- [Additional information for the HRU ECO 250 and HRU ECO 300](#additional-information-for-the-hru-eco-250-and-hru-eco-300)
- [Connecting the add-on to wifi](#connecting-the-add-on-to-wifi)
- [Controlling the Itho](#controlling-the-itho)
- [Connecting to home automation](#connecting-to-home-automation)
- [Device-specific information](#device-specific-information)
- [Temperature/Humidity sensor](#temperaturehumidity-sensor)
- [Virtual Remote](#virtual-remote)
- [RF Module](#rf-module)
- [Updating firmware](#updating-firmware)
- [Resetting the module](#resetting-the-module)
- [Hmmm… where do I find more information?](#hmmm-where-do-i-find-more-information)
- [Hardware revisions](#hardware-revisions)
- [Installation example](#installation-example)
- [Node-red automation example](#node-red-automation-example)
- [Supported remotes](#supported-remotes)

---

## Foreword

Thank you for purchasing one (or more) add-on modules; enjoy using it!

An important warning first! Several Itho devices (at least the CVE's and the HRU ECO 200) are not touch-safe when powered, including the low-voltage parts. Therefore, always disconnect power from the device when installing an add-on on the circuit board. This prevents harm to yourself and to your Itho! If needed, operate the buttons on the CVE add-on circuit board only with a non-conductive material.

This is a concise manual to help you physically install the add-on and connect it to your own WiFi network. Information about further specific installations can be found online.

**Firmware versions.** Some functions are only available from a certain firmware version. Those functions have a label, for example <span class="fw-label">From firmware 3.4.0</span>. You then need that version or a newer one. Is that version not a stable version yet? Then you find it with the beta versions, see [Updating firmware](#updating-firmware).

This manual, the plug-ins for e.g. Home Assistant and Homey, the wiki and further information online are a community effort: a collection of contributions from users for users. Without these contributions this document, among other things, would not exist. Additions, changes and/or suggestions are highly appreciated!

**Sources where further information can be found:**

- Wiki page: <https://github.com/arjenhiemstra/ithowifi/wiki>
- Tweakers.net forum: <https://gathering.tweakers.net/forum/list_message/82125986>
- Tweakers.net forum (WPU specific): <https://gathering.tweakers.net/forum/list_messages/2154474>
- Frequently asked questions: <https://gathering.tweakers.net/forum/list_messages/1976492/0#label-faq>

---

## Physical Installation CVE Add-on

The add-on is a circuit board (PCB). It comes in an antistatic bag for protection.

**In the bag:**

- The add-on.
- A PCB spacer.

**Tools:** a flat screwdriver, to open the cover of the unit. You do not need tools to place the add-on.

> **Warning:** pull the plug of the ventilation unit from the wall socket before you open the unit.

### Open the unit

1. Take the add-on and the PCB spacer out of the bag.
2. Pull the plug of the ventilation unit from the wall socket.
3. Find the protruding notches at the top and the bottom of the unit. They hold the cover.
4. Push the flat screwdriver between the cover and a notch. Pry the cover loose from the notch.
5. Do this for each notch.
6. Remove the cover. You now see the housing of the main board.
7. Open the housing:
   - Housing with a small door: put the flat screwdriver in the middle of the door and open the door.
   - Housing with a black cap: hold the cap at both ends. Push the ends sideways and pull the cap up at the same time.

If your unit is different, read the installation manual of the manufacturer.

### Place the add-on

> **Note:** do you have a CVE-S Optima Inside (with built-in CO2 sensor)? Then the steps are different. See [Place the add-on in a CVE-S Optima Inside](#place-the-add-on-in-a-cve-s-optima-inside).

1. Find the 2×4 pin interface on the main board. The red circle in the picture shows the location. The main board of your unit can look a little different.
   ![Itho main board with installation header circled in red](images/13-itho-basisprint-install-header.jpg)
2. Find the hole in the main board that aligns with the hole in the add-on.
3. Push the short, curved end of the PCB spacer into this hole.
4. Push the add-on onto the 2×4 pin interface. The spacer goes into the hole of the add-on. The picture shows the add-on in the correct position.
   ![Add-on correctly installed on the main board](images/14-addon-installed-on-basisprint.jpg)

The spacer holds the add-on in position. Without the spacer, vibration can break the solder joints after some time. If you want to test the add-on first, you can place the spacer after the test.

> ### Place the add-on in a CVE-S Optima Inside
>
> On a CVE-S Optima Inside (with built-in CO2 sensor), a small CO2 sensor board is on the 2×4 pin interface. Do these steps:
>
> 1. Remove the CO2 sensor board from the main board. Keep the small spacers that come free.
> 2. Put the supplied PCB spacer in the main board.
> 3. Push the add-on onto the 2×4 pin interface.
> 4. Put one of the small spacers between the add-on and the CO2 sensor board.
> 5. Push the CO2 sensor board onto the add-on. The add-on has extra long pins for this. The CO2 sensor continues to operate.
>
> After the installation, set the add-on to virtual remote control. PWM2I2C does not work on these models. See [CVE family](#cve-family-cve-cve-silent-hru-eco-200).

### Connect the power and check the LEDs

1. Put the plug of the ventilation unit into the wall socket.
2. Look at the LEDs on the add-on. The text on the add-on shows which LED is the *WIFI status* LED and which LED is the *itho status* LED.
   ![Add-on with the WIFI status LED and the itho status LED](images/11-hwrev2-new-failsafe-button.jpg)

Your add-on can look different. See [Hardware revisions](#hardware-revisions) for the other revisions.

| LED | What you see | Meaning |
|---|---|---|
| Itho status LED | On for a short time, then off | The add-on communicates with the main board |
| Wifi status LED | Blinks | The add-on started an access point |

### Close the unit

1. Close the housing of the main board.
2. Put the cover back on the unit.

The add-on is now installed. Continue with [Connecting the add-on to wifi](#connecting-the-add-on-to-wifi).

---

## Physical Installation non-CVE Add-on

The add-on is a circuit board (PCB). It comes in an antistatic bag for protection.

If you ordered an enclosure, the add-on is already in the enclosure.

> **Caution:** do not remove the add-on from the enclosure. This can damage the enclosure.

**You need:** a short network cable of good quality (CAT6a, STP, 25 cm).

1. If the add-on is in an antistatic bag, take it out of the bag.
2. Find the COM/Service port on your Itho unit. This port looks like a network port (RJ45 connector).
3. Connect the network cable to the add-on.
4. Connect the other end of the cable to the COM/Service port.

The add-on is now installed. It starts an access point. Continue with [Connecting the add-on to wifi](#connecting-the-add-on-to-wifi).

### Power supply

The add-on gets its power from the Itho unit through the network cable. In almost all cases this is sufficient.

Some revisions of the HRU ECO 300 do not supply sufficient power. The communication with the HRU is then not stable. If this occurs, connect a USB power supply to the add-on.

---

## Additional information for the HRU ECO 250 and HRU ECO 300

For the HRU ECO 250 and the HRU ECO 300 you need two more parts:

- An adapter board.
- A PCI-e splitter cable.

### Install the adapter board

1. Disconnect the PCI-e cable from the HMI of the HRU.
2. Connect this PCI-e cable to the PCI-e splitter cable.
3. Connect one end of the splitter cable to the HMI.
4. Connect the other end of the splitter cable to the adapter board.
5. Connect the adapter board to the add-on with the network cable.

![HRU ECO 250/300 adapter installation](images/04-hru250-300-adapter-installed.png)

### Controlling the HRU ECO 250 and HRU ECO 300

The add-on can control these models only with its CC1101 RF module. The virtual remote does not work on these models.

You do not need to activate the RF module. The add-on finds the RF module when it starts and activates it automatically.

The Setup Wizard helps you:

1. In the step **Device**, the wizard detects the HRU ECO 250 or HRU ECO 300. It hides the virtual remote settings and shows a note that an RF remote is necessary.
2. In the step **RF**, configure an RF remote with the *Remote function* **Send**.
3. Pair (join) this RF remote with the HRU. The procedure is the same as for a physical remote.

If you skipped the step **RF** in the wizard, you can do this later on the **RF Devices** page.

> **Note:** if the menu does not show **RF Devices**, go to the **System settings** page. Make sure that the RF module is set to on. Then restart the add-on.

---

## Connecting the add-on to wifi

This chapter tells you how to connect the add-on to your wifi network and how to make the basic settings.

You need a phone, a tablet or a computer with wifi.

> **Note:** the add-on can use only 2.4 GHz wifi networks. It cannot use 5 GHz networks.

### Connecting to the add-on

After the installation, the add-on starts its own wifi network: the access point. The wifi status LED then blinks one time per second.

1. Open the wifi settings of your phone, tablet or computer.
2. Connect to the wifi network of the add-on:
   - Network name (SSID): **nrg-itho-XXXX**. The last 4 characters are different for each add-on.
   - Password: **password**
3. Open a browser.
4. Go to `http://nrg-itho-XXXX.local`. Replace XXXX with the 4 characters from the network name.

If this address does not work, go to <http://192.168.4.1>. This occurs, for example, on Android.

The access point stays on until the add-on has a connection to your wifi network. After that, the access point goes off after 15 minutes. You can change this time at *AP time out* on the **WiFi setup** page.

### Setup Wizard

The Setup Wizard starts automatically. It has five steps. The wizard skips the steps that do not apply to your add-on.

**Step 1: WiFi**

![Setup Wizard step 1: WiFi setup](images/17-wizard-step1-wifi.png)

1. Look at the list *Available networks* and select your wifi network. If your network is not in the list, click **Scan again**.
2. Type the password of your wifi network.
3. If you want a different name for the add-on, change the *Hostname*.
4. Click **Connect**.
5. Wait until the page shows *Connected to* with the name of your network and an IP address.
6. Write down this IP address. You need it later to open the web interface from your own network.

If the connection fails, the page tells you the cause: the password is wrong or the network was not found. Correct the entry and click **Connect** again.

**Step 2: Device**

![Setup Wizard step 2: Device settings](images/18-wizard-step2-device.png)

The wizard detects the type of your ventilation unit, for example CVE-Silent, HRU 350 or DemandFlow. It selects the most common settings for this type. To change them, click **Override Defaults**.

For a CVE-Silent, the wizard asks which model you have: with a built-in CO2 sensor (Optima Inside) or a standard model. Click the button of your model.

If your unit has no connection for I2C communication (for example the HRU 400), the wizard offers RF standalone mode. In this mode the add-on controls the unit only with RF commands.

**Step 3: RF**

The wizard skips this step if the add-on has no CC1101 RF module.

![Setup Wizard step 3: RF remote setup](images/19-wizard-step3-rf.png)

In this step you configure the RF remotes. You can pair (join) a remote with the ventilation unit now. You can also skip this step and do it later on the **RF Devices** page.

In RF standalone mode, pair (join) an emulated RFT CO2 remote with the unit in this step. The add-on uses this remote to control the unit and to read its status.

**Step 4: MQTT**

![Setup Wizard step 4: MQTT setup](images/20-wizard-step4-mqtt.png)

This step is optional.

> **Tip:** do you use Home Assistant? Then use our Home Assistant integration. It needs no MQTT server, and Home Assistant finds the add-on automatically. Leave *MQTT Active* off in this step and click **Next**. After the wizard, see [Home Assistant](#home-assistant).

Fill in the data of your MQTT server if you want to connect the add-on through MQTT, for example to Domoticz or to other home automation software.

Home Assistant MQTT Auto Discovery is the old method for Home Assistant. It is deprecated: it gets only bug fixes, and firmware 4.x removes it. Set it to on only if you already use it.

**Step 5: HA**

The wizard skips this step if MQTT is off.

![Setup Wizard step 5: Home Assistant discovery](images/21-wizard-step5-ha.png)

This step has no settings. It tells you that the add-on sends the fan speed and the fan status to Home Assistant. You can add more sensors later on the **HA discovery** page.

Click **Finish**.

### After the wizard

The wizard saves the settings and shows *Setup complete!*

1. Connect your phone, tablet or computer to your own wifi network again.
2. Open a browser.
3. Go to the IP address that you wrote down in step 1 of the wizard.

You now see the web interface of the add-on. You can change all settings later in the web interface. It is not necessary to do the wizard again.

---

## Controlling the Itho

The Itho can now be controlled via the add-on's web interface (<http://nrg-itho-A1B2.local>, replace A1B2), via a home automation integration (see [Connecting to home automation](#connecting-to-home-automation)) or directly via the API.

There are several ways to control the Itho and change its settings.

For CVE's, the HRU ECO 150 and the HRU ECO 200 there are 2 ways to control the speed: remote commands (virtual or RF) and the stepless PWM2I2C protocol. For other devices (for example the HRU ECO 350) only the remote commands (virtual remote and/or RF remote) are available. For the HRU ECO 250 and HRU ECO 300 only RF remote commands work. To send RF remote commands the CC1101 RF module must be present on the add-on. Virtual remote commands (where the add-on emulates a physical remote) are sent via the physical I2C connection with the Itho.

What is exactly possible per device is described in the [Device-specific information](#device-specific-information) chapter.

The landing page marks the active mode on the virtual remote buttons and, while a timer runs, shows the remaining time. With PWM2I2C on and *Force medium/auto mode* off, a warning appears as soon as the fan is in a mode other than medium or auto: the slider and buttons have no effect then (see *Common issues* below). The buttons of a remote sit in a frame; the title of the frame names the remote they send through (for example *virtual remote 0* with its name).

More details about the various options and any limitations can be found on the wiki:

<https://github.com/arjenhiemstra/ithowifi/wiki/Controlling-the-speed-of-a-fan>

### Common issues

- **The add-on reports "success", but the Itho does not react to a virtual remote.** The Itho does not know the virtual remote (any more). Pair again: power the Itho off and on and press the blue join button behind that remote on the **Virtual remotes** page within 2 minutes. Or take over the ID of your physical remote: select the virtual remote, click **Copy ID** and press the join combination on your physical remote within the countdown. The Itho already knows that ID, so no pairing is needed.
- **Some modes work from the physical remote, but not from the add-on.** This happens when the physical remote has put the Itho in a mode other than auto or medium. Create a virtual remote that sends an auto or medium command for every command, see <https://github.com/arjenhiemstra/ithowifi/wiki/Controlling-the-speed-of-a-fan#help-a-speed-command-does-not-work>.
- **A speed percentage does not work, or the speed command returns an error.** The stepless PWM2I2C protocol only exists on the CVE's, the HRU ECO 150 and the HRU ECO 200. On other devices use the remote commands (low, medium, high, timers), or an emulated RFT CO2 remote via RF for stepless control (see [RF Module](#rf-module)).
- **RF control of a CVE is unreliable.** On the CVE's the antennas of the add-on and the unit are close together. Control a CVE via I2C instead: with a virtual remote or PWM2I2C.
- **The Itho shows a sensor error (red LEDs) after you emulated an RFT CO2 remote.** The Itho expects a message from its CO2 sensor regularly. Switch on the keep-alive under *RF CO2 control* on the **System settings** page. <span class="fw-label">From firmware 3.3.0</span>
- **Does my physical remote lose its pairing when I pair the add-on?** No. An Itho remembers multiple remotes, the physical remote keeps working next to the add-on.
- **An old Itho (for example a CVE ECO 2 with a 9-pin connector) does not react to anything.** It only knows the old RF protocol, see *Older Itho units* in the [RF Module](#rf-module) chapter.

### Itho settings: backup and restore

<span class="fw-label">From firmware 3.4.0</span>

On the *Itho settings* page of the web interface you read all settings of the Itho and can change them. Always make a backup before you change any setting: the *Download backup* button saves a JSON file (name `itho-settings-<device type>-<date>.json`) with the device type, the Itho firmware and hardware version and all settings. A backup is also useful when you ask for support. The backup and restore buttons only appear after a complete, fresh read from the Itho; settings shown from the browser cache do not count (click *Retrieve settings* in that case).

How to make a backup and restore it later:

1. Click *Retrieve settings*. Failed reads are retried automatically; the status line tells you whether all settings were read, otherwise it lists which ones failed (button *Retry failed settings*).
2. Click *Download backup* and keep the file.
3. Restore: pick the backup file at *Choose file*. Older `settings.json` files from previous firmware versions also work. A file from another Itho device type is refused; if the Itho firmware version differs, settings are matched by name and a warning is shown.
4. Tick the settings you want to restore. Settings that already equal the backup are greyed out and unticked, settings that differ are pre-selected (buttons *Select all*, *Select changed*, *Select none*).
5. Click *Restore selected* and confirm. Each setting is written one by one and read back from the Itho; failed writes are retried up to 3 times.
6. Check the *Result* column (for example confirmed, unchanged, value outside the allowed range, failed) and the summary line with the number of confirmed, unchanged and failed settings.

The *Update* button of a single setting also writes the value and reads it back; the result is shown above the table.

### CO2 control

<span class="fw-label">From firmware 3.4.0</span>

The add-on can set the fan speed from CO2 readings itself, without home automation software. This is on the **CO2 control** page. The menu item appears when an RF CO2 sensor (RFT CO2 or Orcon CO2) is joined to the add-on, when a CO2 reading has been posted on the API, or when the control is on. It is off by default.

**Sensors.** The control uses the highest reading of the sensors you choose:

- RF CO2 sensors joined to the add-on on the **RF devices** page with the *Remote function* **Receive** or **Monitor Only**. Tick *Use* for every sensor that should count.
- Readings posted on the API with `POST /api/v2/co2control/measurement`, for example `{"co2":820,"source":"living"}`. `co2` is in ppm (1 to 10000), `source` is an optional name; up to four sources. Set *Readings from the API* to *Ignore* to leave them out.

A reading older than 15 minutes is no longer used (or older than the *Sensor lost after* time when that is shorter), so a sensor on the API has to post at least that often.

> **Note:** a sensor that is also joined to the ventilation unit steers the unit itself. Choose one of the two: remove the sensor from the unit before you use it here.

**Settings.** Once per minute the add-on calculates the ventilation level from the reading:

| Setting | Meaning | Default | Range |
|---|---|---|---|
| *CO2 control* | On or off | Off | |
| *Minimum ventilation up to (ppm)* | Up to this value the fan runs at the minimum ventilation | 800 | 400 to 4950 |
| *Maximum ventilation from (ppm)* | From this value the fan runs at the maximum ventilation; at least 50 above the previous value | 1200 | 450 to 5000 |
| *Minimum ventilation (%)* | Lowest level of the control | 20 | 0 to 99 |
| *Maximum ventilation (%)* | Highest level of the control | 100 | 1 to 100 |
| *Maximum change (% per minute)* | Largest step up or down per minute; 0 = no limit | 4 | 0 to 100 |
| *Sensor lost after (minutes)* | Time without a reading after which the fan goes to the minimum ventilation | 30 | 5 to 720 |
| *Manual command holds (minutes)* | Pause after a manual command; 0 = no pause | 60 | 0 to 720 |

Between the two ppm values the level rises in a straight line from the minimum to the maximum ventilation.

**Manual commands.** A speed or remote command from the web interface, the API, MQTT or a remote joined to the add-on pauses the control for the time set at *Manual command holds*. A timer pauses it for the length of the timer. During the pause the state is *manual* and the button **Resume CO2 control now** ends the pause.

**Sensor lost.** Without a reading the fan stays where it is (state *waiting*). After the time set at *Sensor lost after* the fan goes to the minimum ventilation (state *sensor lost*).

**Fan.** At *Set the fan with* you choose how the add-on sets the fan:

- **Automatic** (default): PWM2I2C speed on a CVE or HRU ECO 150/200, on other units the RF CO2 remote of the add-on (the *RFT CO2 send remote* under *RF CO2 control* on the **System settings** page), and without those the first virtual remote or the first RF remote with the function Send.
- **PWM2I2C speed**, **RF CO2 remote of the add-on**, **Virtual remote (low, medium, high)** or **RF remote (low, medium, high)**: your own choice. For the last two, fill in the *Remote index*: the index of the remote on its page, counted from 0.

A virtual remote or RF remote only knows low, medium and high: the lower third of the curve is low, the upper third high. If the chosen output cannot be used the page shows *Not available with the current settings.* and the state is *no output*.

The table at the top of the page shows the state, the CO2 value used with its sensor, the ventilation level with its target and the output in use. The settings and the state are also on the API: `GET /api/v2/co2control` reads them, `PUT /api/v2/co2control` changes settings, for example `{"enabled":1,"ppm_min":750,"ppm_max":1100}`.

### Humidity control

<span class="fw-label">From firmware 3.4.0</span>

The add-on can boost the fan itself when the humidity rises fast, for example during a shower, without home automation software. This is on the **Humidity control** page. The menu item appears when a humidity reading is available (from the sensor of the add-on or unit, an RF sensor or the API) or when the control is on. It is off by default.

**Sensors.** The control watches:

- the humidity sensor of the add-on or unit (see [Temperature/Humidity sensor](#temperaturehumidity-sensor)), every 10 seconds;
- RF sensors that report humidity and are joined to the add-on on the **RF devices** page with the *Remote function* **Receive** or **Monitor Only**;
- readings posted on the API with `POST /api/v2/humcontrol/measurement`, for example `{"hum":63.5,"source":"bathroom"}`. `hum` is in % (1 to 100), `source` is an optional name; up to four sources. Set *Readings from the API* to *Ignore* to leave them out.

Tick *Use* for every sensor that should count. Every sensor is judged on its own. Readings of one sensor less than 5 seconds apart are skipped; after more than 15 minutes without a reading the detection for that sensor starts again.

**Settings.**

| Setting | Meaning | Default | Range |
|---|---|---|---|
| *Humidity control* | On or off | Off | |
| *Rising above (% per minute)* | A reading counts when the humidity rises faster than this | 1.8 | 0.1 to 30 |
| *Rising readings in a row* | Number of such readings in a row that is needed | 3 | 1 to 10 |
| *Total rise needed (%)* | Rise those readings must add up to | 2 | 0.5 to 30 |
| *Boost ventilation (%)* | Fan level during the boost | 100 | 10 to 100 |
| *Boost lasts (minutes)* | Length of the boost | 30 | 1 to 240 |
| *Stop on a drop above (% per minute)* | A faster drop ends the boost early, for example when a window is opened; 0 = off | 18 | 0 to 100 |
| *Manual command holds (minutes)* | Time a manual command blocks a new boost; 0 = no pause | 60 | 0 to 720 |

A boost starts when that many readings in a row each rise faster than *Rising above* and together add up to the *Total rise needed*. A new rise during a boost starts the boost time again.

**Manual commands.** A speed or remote command from the web interface, the API, MQTT or a remote joined to the add-on ends a boost and blocks a new one for the time set at *Manual command holds*. A timer blocks it for the length of the timer.

**Start and stop by hand.** With the control on, the button **Start a boost now** starts a boost at once and **Stop** ends the boost. Both also end the pause after a manual command.

**Fan.** At *Set the fan with* you choose the output in the same way as for [CO2 control](#co2-control): **Automatic** (default), **PWM2I2C speed**, **RF CO2 remote of the add-on**, **Virtual remote (high, then low)** or **RF remote (high, then low)**. After the boost the fan goes back to the speed from before the boost (PWM2I2C), to no demand (RF CO2 remote) or to low (a virtual remote or RF remote, which sends high during the boost).

**Together with CO2 control.** When CO2 control is on, the boost goes through CO2 control and uses its fan output; the *Fan* settings on this page are hidden. The higher of the two levels wins.

The settings and the state are also on the API: `GET /api/v2/humcontrol` reads them, `PUT /api/v2/humcontrol` changes settings, for example `{"enabled":1,"level":80,"run_time":20}`. `{"start":true}` starts a boost and `{"stop":true}` ends it.

---

## Connecting to home automation

The add-on is easy to connect to home automation software. For Home Assistant, Homey and Domoticz there is a ready-made integration; other platforms connect via MQTT or the REST API.

### Home Assistant

The recommended integration is the [ithowifi-ha-integration](https://github.com/arjenhiemstra/ithowifi-ha-integration), NRG.Watch's own integration. It uses the REST API, so no MQTT broker is needed, and gives you among other things:

- automatic discovery of add-ons on your network
- a fan entity with speed control, preset modes (low, medium, high, auto, autonight, away) and timer buttons
- sensors matching your device: temperatures, humidity, fan speeds, CO2, bypass, filter, error codes and more
- per-remote sensors (for example an RFT CO2) and Itho Spider thermostats as climate entities

Installing on Home Assistant 2026.11 or newer: go to **Settings** > **Marketplace**, choose **Add from link**, enter `arjenhiemstra/ithowifi-ha-integration` and click **Add**, then **Install**. On older Home Assistant versions, install the integration through HACS as a custom repository. After that Home Assistant finds the add-on by itself: it appears under **Settings** > **Devices & services** as a discovered device. If it is not found, add it with its IP address.

Alternatives for Home Assistant: the community plugin [haithowifi](https://github.com/jasperslits/haithowifi) based on the MQTT API, and MQTT Auto Discovery from the add-on itself. Both need an MQTT broker (see *MQTT* below). MQTT Auto Discovery is deprecated (marked *Deprecated* on the **MQTT** page): it gets bug fixes only and will be removed in firmware 4.x. The MQTT API itself stays.

### Homey

For Homey there is the [Itho Daalderop app](https://homey.app/en-nl/app/nl.monkeysoft.nrgwatch/Itho-Daalderop/) by Monkeysoft in the Homey app store. The app uses the REST API: install the app, add the add-on as a device and control your Itho from Homey and your flows.

### Domoticz

For Domoticz there is the [ithowifi-domoticz-integration](https://github.com/arjenhiemstra/ithowifi-domoticz-integration), a Python plugin by NRG.Watch that uses the REST API, so no MQTT broker is needed. The plugin creates the same set of devices as the Home Assistant integration, in the form Domoticz knows: a selector for the ventilation mode and a dimmer for the speed, sensors for every status value of the unit, a selector per remote with the modes of that remote type, the values an RF remote reports, and for a heat pump, AutoTemp or DemandFlow the mode, faults, rooms and zones as their own devices. Activated Itho settings become setpoints.

Installing: clone the repository into the Domoticz plugins folder (`git clone https://github.com/arjenhiemstra/ithowifi-domoticz-integration ithowifi`), restart Domoticz and pick the type **IthoWiFi (NRG.Watch add-on for Itho)** under **Setup** > **Hardware** with the IP address of the add-on. Firmware 3.0.0 or newer; rooms, zones, faults and settings need 3.4.0. Set the log level of the hardware to all to see the plugin's messages in the Domoticz log.

The older *Domoticz MQTT* setting on the **MQTT** page (in/out topics, device and sensor IDX) is deprecated: it gets bug fixes only and will be removed in firmware 4.x. Use the plugin instead.

### Other platforms

- **Homebridge (Apple HomeKit):** the community plugin [Homebridge Itho Daalderop HUE](https://github.com/SanderBaron/homebridge-itho-daalderop-HUE) brings your CVE to Apple HomeKit. It talks to the add-on via the WebAPI or MQTT (MQTT recommended for instant updates) and optionally integrates with Philips Hue.
- **Other platforms:** connect via MQTT or the REST API.
- **Your own scripts and automations:** use the API, see *Using the API* below. The API documentation is also available in the add-on's web interface.

### MQTT

Do you want to connect the add-on to home automation via MQTT? Then you need an MQTT server (broker). Note that the web interface and the WebAPI also work without MQTT. If you don't have an MQTT server yet, the link below provides a good example of how to install one on, for example, a Raspberry Pi:

<https://randomnerdtutorials.com/how-to-install-mosquitto-broker-on-raspberry-pi/>

### Using the API (WebAPI and MQTT)

The add-on has two APIs with which you can read out and control the Itho, for example from your own scripts or home automation: a **WebAPI** (HTTP) and an **MQTT API**. Both accept the same commands.

The complete and always up-to-date list of endpoints and commands for your firmware version is in the web interface under the **API** menu (interactive documentation). The underlying OpenAPI specification can also be retrieved directly via `http://<add-on>/api/openapi.json`.

**WebAPI (HTTP)**

There are two variants:

- **REST API (v2)**: a JSON API under `/api/v2/…`. A selection of the endpoints:
  - `GET /api/v2/deviceinfo`: device and firmware information
  - `GET /api/v2/ithostatus`: all current status values
  - `GET /api/v2/speed` and `GET /api/v2/lastcmd`: current speed and last command
  - `GET /api/v2/remotes`, `/api/v2/vremotes` and `/api/v2/rfstatus`: (virtual) remotes and RF status
  - `GET` and `PUT /api/v2/settings`: read and change settings
  - `POST /api/v2/command`: send a command (for example a ventilation level)
  - `POST /api/v2/vremote` and `POST /api/v2/rfremote/command`, `/co2`, `/demand`, `/config`: virtual and RF remote commands
  - `POST /api/v2/wpu/outside_temp` and `/api/v2/wpu/manual_control`: WPU-specific
  - <span class="fw-label">From firmware 3.4.0</span> `GET /api/v2/wpu/faults`: WPU active and reported faults with texts (also on MQTT `<base>/wpufaults`; the Home Assistant integration shows them as "Fault" and "Current fault")
  - <span class="fw-label">From firmware 3.4.0</span> `GET /api/v2/wpu/fault_settings` and `POST /api/v2/wpu/fault_settings/refresh`: WPU fault settings (read-only), see [WPU (heat pump)](#wpu-heat-pump)
  - <span class="fw-label">From firmware 3.4.0</span> `GET /api/v2/autotemp/rooms`, `PUT /api/v2/autotemp/rooms` (room names) and `POST /api/v2/autotemp/rooms/refresh`: Autotemp room configuration, see [AutoTemp](#autotemp)
  - <span class="fw-label">From firmware 3.4.0</span> `GET /api/v2/demandflow/zones` and `PUT /api/v2/demandflow/zones` (zone names): the twelve zones of a DemandFlow / QualityFlow with their values, see [DemandFlow / QualityFlow](#demandflow-qualityflow)
  - <span class="fw-label">From firmware 3.4.0</span> `GET /api/v2/kwhmeters`: the RF kWh meters with their counters, see *RF kWh meters* in the [RF Module](#rf-module) chapter
  - `GET` and `PUT /api/v2/co2control` and `POST /api/v2/co2control/measurement`: settings and state of the CO2 control, and posting a CO2 reading, see [CO2 control](#co2-control)
  - `GET` and `PUT /api/v2/humcontrol` and `POST /api/v2/humcontrol/measurement`: settings and state of the humidity control, and posting a humidity reading, see [Humidity control](#humidity-control)
- **Legacy API (v1)**: a simple read-only API in query style via `/api.html`, for example:
  - `http://<add-on>/api.html?get=ithostatus`
  - `http://<add-on>/api.html?get=currentspeed` (other values: `lastcmd`, `queue`, `remotesinfo`)

  Reading and changing settings has moved to the REST API (`GET`/`PUT /api/v2/settings`).

<span class="fw-label">From firmware 3.4.0</span> **Timer with a free duration.** A timer command can carry its own duration in minutes with the field `duration` (1 to 255), on `POST /api/v2/command`, `/api/v2/vremote` and `/api/v2/rfremote/command`, as `duration=` on `api.html`, and in the JSON of MQTT and the websocket. The command `timer` always needs a duration; `timer1`, `timer2` and `timer3` without a duration use the timer 1 to 3 values from the Itho settings.

An RF command that the chosen remote type cannot send (for example `medium` on an RFT AUTO) returns an error with the reason instead of success.

**MQTT API**

If MQTT is configured, the add-on uses the topics below. The *base topic* is configurable (default `itho`):

- `itho/cmd`: publish your commands to the add-on here (same set as the WebAPI).
- `itho/cmd/response`: the add-on's response to a command.
- `itho/state`: the add-on publishes a JSON with all status values here.
- `itho/lwt`: the online/offline status of the add-on (Last Will & Testament).
- <span class="fw-label">From firmware 3.4.0</span> `itho/wpufaults`: heat pump only, the active and reported faults with texts (retained, published on change).
- <span class="fw-label">From firmware 3.4.0</span> `itho/kwhmeter/<id>`: one retained topic per RF kWh meter (id as `77_FC_4D`), published after every poll reply.
- `itho/debug/rf`: while the RF log is on (*RF Debug log level* 1, 2 or 3 on the **Syslog** page) the add-on publishes every RF log line here (not retained).
- `itho/debug/i2c`: while the I2C sniffer is on (on the **Debug** page) the add-on publishes every sniffer line here (not retained).

There is no separate setting for the debug topics: they follow the RF log and I2C sniffer switches in the web interface and only work while MQTT is connected. If MQTT cannot keep up, lines are dropped (with a warning in the system log). Nothing is buffered while MQTT is not connected.

A working example (Node-RED) that publishes to `itho/cmd` is in the [Node-red automation example](#node-red-automation-example).

---

## Device-specific information

The add-on automatically detects which Itho device is connected and adapts the available settings and readable status values accordingly. Below is described, per device (group), how it is controlled, which information the add-on reads out and what to watch out for.

In addition to the per-device control described below, the add-on can emulate an RFT CO2 remote for **every fan (CVE and HRU)** and for **DemandFlow**. After pairing it with the device, it can be controlled steplessly from 0-100%, in steps of half a percent. This works both with an I2C connection and in RF-standalone mode. Only with the CVE's can this RF communication be less reliable; see the *CVE family* section below.

> **Note:** which status values and settings are exactly available depends on the model and the firmware version of the Itho device. The web interface and the API page always show the current, complete list for your device. The values below are examples of what a device typically reports.

### Supported HRU models

The article number is on the nameplate/sticker of your Itho. x is any digit. A letter after the number (A, S) does not count.

| Model | Article number | Add-on |
|---|---|---|
| HRU ECO 150E / 150P | 03-0001x | CVE add-on |
| HRU ECO 200E / 200P | 03-0040x | CVE add-on |
| HRU ECO 250R / 250P | 03-0021x | non-CVE set (with adapter and RF module) |
| HRU ECO 300R / 300P | 03-0030x, 03-00500, 03-00501 | non-CVE set (with adapter and RF module) |
| HRU ECO 300 DUO Zone | 03-00502 | non-CVE set (with adapter and RF module) |
| HRU ECO 350 LR / LP / HR / HP | 03-00389, 03-0039x | non-CVE add-on |
| HRU 300V | 03-00851 | non-CVE add-on + RF module |
| HRU 375V | 03-00853 | non-CVE add-on + RF module |
| HRU 400 | 03-00584, 03-00632 | non-CVE add-on + RF module |
| HRU ECO LE / HE / LP / HP BAL | 545-426x, 545-427x | non-CVE add-on |
| HRU 3 (3) | 545-421x to 545-425x | non-CVE add-on |
| HRU 3 (2) | 545-41xx, 542-0005 | non-CVE add-on |
| HRU 3 (1) | 545-40xx | Not supported |
| HRU 2 | 540-7003 to 540-7009, 540-7010, 540-702x | Not supported |
| HRU 1 | 540-7001, 540-7002 | Not supported |

### CVE family (CVE, CVE-Silent, HRU ECO 200)

**Models:** CVE, CVE-Silent, the HRU ECO 150 (recognized in the web interface as *CVE-SilentExt*) and the HRU ECO 200 (recognized in the web interface as *CVE-SilentExtPlus*). The CVE ECO2 is also recognized, but only provides basic status.

**Control:** these units communicate via the physical I2C connection on the main board. The speed can be controlled in two ways:

- **Remote commands**: a *virtual remote* emulated by the add-on, or a physical/RF remote (RF requires the CC1101 module).
- **PWM2I2C**: a stepless protocol for continuous control (0-100%). This is only available on the CVE's, the HRU ECO 150 and the HRU ECO 200, not on the other devices.

By default the add-on is in PWM2I2C mode; the remote mode can be set via *System settings*.

> **Note (models with a built-in CO2 sensor):** on CVE-S Optima Inside models with a built-in CO2 sensor, PWM2I2C does not work: the PWM2I2C commands are overruled by the internal CO2 sensor. Use virtual remote control on these models. The built-in CO2 board goes on top of the add-on, see the steps under [Physical Installation CVE Add-on](#physical-installation-cve-add-on).

**What the add-on reads out (among others):** ventilation level/setpoint (%), requested and actual speed (rpm), selected mode, error code, startup counter, operating hours, **CO2 value (ppm)**, valve position and presence timer. Newer CVE's have a built-in humidity sensor; see the [Temperature/Humidity sensor](#temperaturehumidity-sensor) chapter.

The **CVE-Silent** additionally reports, among other things, the highest measured CO2 (ppm) and RH (%), the internal humidity (%) and temperature (°C), and absence timers. The **HRU ECO 200** has the most extensive set of the family, additionally including filter usage (hours), outside and exhaust temperature, average outlet temperature, bypass mode and position, and the maximum CO2/RH levels. The **HRU ECO 150** has its own settings and status list, with the same labels as the HRU ECO 200 for the values it reports.

> **Note (RF with CVE's):** on the CVE's the antennas of the add-on and the unit are close together. This can cause communication problems with RF control (such as an emulated RFT CO2 remote). On the CVE's, therefore, preferably use I2C control (virtual remote or PWM2I2C).

### HRU heat recovery via I2C (HRU ECO 350, HRU ECO BAL, HRU 3)

**Models:** HRU ECO 350 LR / LP / HR / HP, HRU ECO LE / HE / LP / HP BAL (in the web interface: *HRU ECO-fan*), HRU 3 (3) and HRU 3 (2).

**Control:** via the I2C connection, with remote commands (virtual remote or RF). The stepless PWM2I2C protocol is **not** available on these models: only the remote modes/commands. With a CC1101 RF module you can emulate an RFT CO2 remote and control the HRU stepless in 0.5% increments.

**What the add-on reads out (among others):** requested ventilation level (%), balance (%), supply and exhaust fan (both requested and actual speed), supply, exhaust, room and outside temperature (°C), valve and bypass position, frost and boiler timers, filter counter, global fault code, current mode, highest measured CO2 (ppm) and RH (%), air quality (%) and the remaining override timer. The HRU ECO BAL reports a comparable set around supply/exhaust, temperatures, bypass and filter usage.

<span class="fw-label">From firmware 3.4.0</span> **System overview (landing page):** when the add-on recognizes the unit as *HRU 350*, *HRU ECO-fan*, *HRU 250-300*, *CVE-SilentExt* (the HRU ECO 150) or *CVE-SilentExtPlus* (the HRU ECO 200), the landing page of the web interface shows a drawing of the unit above the fan controls: the heat exchanger, the four air flows with their temperatures (outdoor air in, supply to the house, extract from the house, exhaust air out), the supply and exhaust fan with speed or airflow, the bypass (open or closed) and the frost valve. When the temperature difference between the outdoor air and the extracted air is at least 3 °C and the bypass is closed, the heat exchanger shows a calculated heat recovery percentage. Next to the title are the requested speed and, while active, the timer, bypass open, frost protection and a fault. Below the drawing are tiles with the values the unit reports: room temperature, highest CO2, highest humidity, air quality, balance and filter counter.

> <span class="fw-label">From firmware 3.2.0</span> **DuoZone:** HRU units with two zones (DuoZone) are recognized; the zone data appears on the RF Status page of the web interface (and via `GET /api/v2/rfstatus`).

### HRU ECO 250 / HRU ECO 300 / HRU ECO 300 DUO Zone

**Control:** these models are controlled and read out **exclusively via RF (CC1101)**; the Virtual Remote option does not work here. An RF remote must therefore be paired from the add-on.

**Special hardware:** an adapter board and a PCI-e splitter cable are required. The physical installation is described in the [Additional information for the HRU ECO 250 and HRU ECO 300](#additional-information-for-the-hru-eco-250-and-hru-eco-300) chapter. On some revisions of the HRU ECO 300 the unit may supply too little power; in that case, connect a USB power supply to the add-on.

**What the add-on reads out (among others):** outside and mixed-air temperature (°C), supply and exhaust airflow (m³/h), inlet, exhaust and blown-out air temperature (°C), relative and absolute fan speed (%), the inbound and outbound mass flow (kg/h), bypass position (%), desired inlet temperature, extensive frost data, motor speed (rpm), the highest measured RH/CO2 and the fan's current consumption (mA).

The landing page shows the system overview with the heat exchanger and the air flows for these models too, see *System overview* under [HRU heat recovery via I2C](#hru-heat-recovery-via-i2c-hru-eco-350-hru-eco-bal-hru-3).

### Devices without I2C: RF standalone (e.g. HRU 400)

<span class="fw-label">From firmware 3.1.0</span>

Some units (for example the HRU 400) have no I2C connection usable by the add-on. For these there is **RF standalone mode**: the add-on skips I2C entirely and works only via RF (CC1101).

- **Activating:** the Setup Wizard offers this for devices without I2C; later it can also be done via *System settings*.
- The add-on can emulate an RFT CO2 remote. After it is paired with the HRU, the HRU can be controlled steplessly from 0-100% in steps of half a percent.
- With a paired, emulated RFT CO2 remote, the status (such as ventilation level and temperatures) can be requested periodically.
- <span class="fw-label">From firmware 3.4.0</span> **System overview:** when the unit is tracked on the **RF status** page and reports its air temperatures over RF, the landing page shows the same drawing as for the I2C units (heat exchanger, air flows with temperatures, fans, bypass), see *System overview* under [HRU heat recovery via I2C](#hru-heat-recovery-via-i2c-hru-eco-350-hru-eco-bal-hru-3). This works for the HRU 400 and for an Orcon heat recovery unit; values the unit does not send are left out.

This mode requires a CC1101 RF module.

### Orcon (Compact-10, MVS-15xxx, HRC)

<span class="fw-label">From firmware 3.3.0</span>

The add-on also supports the Orcon Compact-10, MVS-15xxx and HRC. In MVS-15xxx the xxx names the fitted humidity or CO2 option, for example MVS-15RH or MVS-15RH CO2B. These units have no connection for the add-on, so they are controlled entirely over RF: use the non-CVE add-on with the CC1101 RF module in RF standalone mode, powered through its USB connector.

- On the **RF devices** page add a remote of type **Orcon 15RF** with the remote function *Send* and pair it with the Orcon (join; see the Orcon manual for putting the unit in pairing mode). The add-on then behaves like an Orcon 15RF remote: away, low, medium, high, auto and timer 1 to 3.
- A remote of type **Orcon CO2** emulates an Orcon CO2 sensor. With it the ventilation demand can be set steplessly (RF CO2 control), like the emulated RFT CO2 remote on Itho units.
- The add-on can request the status of the Orcon. The MVS-15xxx reports its ventilation mode; it has no temperature or flow sensors.

### DemandFlow / QualityFlow

QualityFlow and DemandFlow are the same product: QualityFlow is the combination with an HRU, DemandFlow the combination with a CVE.

**Control:** via the I2C connection. DemandFlow is a demand-driven ventilation system with multiple rooms; control and read-out go via the web interface, MQTT and the WebAPI. A CC1101 RF module is not needed.

**What the add-on reads out (among others):** operating status and mode, relative humidity per bathroom (%), exhaust fan (%), CO2 in the plenum (ppm) plus the calculated CO2 per room (kitchen, toilet, living room, bedrooms, etc.), the calculated valve/flap positions and the calculated airflow per room (m³/h), and the error code.

<span class="fw-label">From firmware 3.4.0</span> **System overview (landing page):** with a DemandFlow or QualityFlow the landing page of the web interface shows a drawing of the system above the fan controls: the fan unit on top with the percentage of the exhaust fan (and of the supply fan when the unit reports it), below it the plenum with its CO2 value, and on its left and right the twelve zones, each with a valve and a card. The card shows the calculated CO2 (green below 800 ppm, orange below 1200 ppm, red above that), the airflow (m³/h) and, where measured, the humidity; the valve shows the zone number and the valve position. A zone without values is grey. Above the drawing are the status and the setting of the unit, and a fault in red.

Under the drawing, **Room names** lets you give every zone a name of your own (up to 23 characters); without one the card shows the zone name of the unit. The names are stored on the add-on; nothing is written to the unit. The zones with their values and names are available via `GET /api/v2/demandflow/zones`; `PUT /api/v2/demandflow/zones` sets the names.

### AutoTemp

**Models:** AutoTemp and AutoTemp Basic.

**Control:** via the I2C connection. AutoTemp is a zone control system (per room), for example for underfloor heating; control and read-out via the web interface, MQTT and the WebAPI. A CC1101 RF module is not needed. With an RF module the add-on reads and sets Itho Spider RF thermostats <span class="fw-label">From firmware 3.3.0</span>, see the RF chapter.

**What the add-on reads out (among others):** mode, condition and error code, and per room (up to 12 rooms) the measured temperature, the setpoint and the delivered power (% and kW), plus the valve positions per manifold/zone.

<span class="fw-label">From firmware 3.4.0</span> **System overview (landing page):** when an AutoTemp is connected, the landing page of the web interface shows a drawing of the installation instead of the fan controls: the heat source with flow and return, one manifold per distributor (master, sub 1, sub 2) with its valves, and a card per room (thermostat A to L) with the live temperature, setpoint and power. The master is at the bottom, next to the heat source, with the sub distributors above it. A distributor has 12 valve positions; the positions after the last valve in use are left out.

- a valve is grey when not fitted, dashed with an **X** when fitted but not linked to a thermostat (the AutoTemp controls this valve itself, for example a bathroom), or coloured with the letter of its room; the number in the valve is the live valve value;
- warnings are marked in the drawing and listed above it: a valve in two rooms, a room that uses a valve that is not fitted, or a room without valves between rooms that have them;
- when the AutoTemp reports a valve failure on a distributor, it is shown in red behind the name of that distributor;
- the dot on a room card shows how long ago its thermostat was heard.

Under the drawing, **Room names** lets you give every room a name of your own (for example "Living room" for thermostat A). The names are stored on the add-on, shown on the room cards, returned per room by the API and used by the Home Assistant integration for the room devices; nothing is written to the AutoTemp.

The configuration is read from the AutoTemp only when the page is opened for the first time since the add-on started, or when you press **Read from Autotemp**; never in the background. The page only reads: nothing is changed on the AutoTemp. The same data is available via `GET /api/v2/autotemp/rooms`, and **Download JSON** saves a copy.

### WPU (heat pump)

The WPU is a heat pump (referred to in the firmware as *Heatpump*), not a ventilation device. It has by far the most extensive set of readable values.

**Control:** via the I2C connection; read-out and settings via the web interface, MQTT and the WebAPI. A CC1101 RF module is not needed. With an RF module the add-on reads and sets Itho Spider RF thermostats <span class="fw-label">From firmware 3.3.0</span>, see the RF chapter.

**What the add-on reads out (among others):** a large number of temperatures (outside, boiler top/bottom, evaporator, suction and compressed gas, liquid, source in/out, CV supply and return, °C), CV pressure (bar), the current consumption of the compressor and the electric element (A), pump speeds for CV, source and boiler (%), valve positions, the status of compressor/element/trickle heating, various timers and an error code with detailed error bytes.

> The error code and error bytes in the status list are raw values. The texts of the faults are on the landing page, on the **Heat pump** page and in the API (see below).

<span class="fw-label">From firmware 3.4.0</span> **System overview (landing page):** with a WPU or an air to water heat pump the landing page of the web interface shows a drawing of the installation instead of the fan controls: the source (ground source with pump and flow, or the outdoor unit with fan and air temperature for an air to water heat pump), the heat pump with the compressor, the house with room temperature, setpoint and heat demand, the hot water tank with its temperatures, and the supply and return temperatures. Below the drawing are the refrigerant circuit values and the energy counters. Next to the title a badge shows the current mode (for example heating, hot water, cooling); when a fault is active a red badge shows its text.

**Heat pump page:** when a WPU is connected, the menu shows an extra item **Heat pump** (hidden for all other devices). It shows:

- the **current faults** (active, and reported earlier but no longer active), with texts;
- the **fault settings**: for every fault the heat pump stores how it reacts to it: priority (which fault is shown when several are active), fault time (how long the fault must be present), retry time, number of retries, how it is reported (thermostat, fault relay, unlimited retry) and which functions are blocked while the fault is active (CH, boiler, free cooling, deaeration, DHW element, air regeneration, compressor, element).

The fault settings are read from the heat pump only when you open the page for the first time since the add-on started, or when you press **Read from heat pump**; never in the background. Reading takes a few seconds. The page only reads: nothing is changed on the heat pump. The fault time and retry time are in seconds. The same data is available via `GET /api/v2/wpu/fault_settings`, and **Download JSON** saves a copy.

### Other recognized devices

The add-on also recognizes other Itho devices by name. Examples are Air curtain, LoadBoiler, GGBB, CO2 relay, OLB, RF+, Extended (Plus), AreaFlow and RF_CO2. For these devices the add-on shows only the basic information. It does not show the settings or the status list.

Do you have one of these devices and do you want more support for it? Send a request with the [contact form](https://www.nrgwatch.nl/en/pages/contact) on the website. Tell us the name of the device that the add-on shows.

---

## Temperature/Humidity sensor

The add-on can read a sensor for temperature and humidity in the ventilation unit. It shows the values in the web interface and sends them through the API and MQTT.

### Units with a built-in sensor

New Itho CVE units have a humidity sensor from the factory. The add-on reads this sensor automatically. You do not need to change a setting.

![CVE PCB with humidity sensor](images/05-vochtsensor-cve-pcb.jpg)

### Units without a sensor

Older Itho models have no humidity sensor. You can install the [temperature/humidity sensor from our webshop](https://www.nrgwatch.nl/en/products/hum-temp-sensor-for-itho-cve) yourself.

> **Note:** to install the sensor you need some technical skill.

1. Pull the plug of the ventilation unit from the wall socket.
2. Connect the sensor to the add-on with the supplied cable. You do not need to solder. The pictures show the connections of the sensor and the connection points on the add-on, with red marks and labels.
3. Check each wire: a wire must connect two connections with the same label. For example SDA on the sensor to SDA on the add-on, and SCL to SCL.
4. Put the plug of the ventilation unit into the wall socket.
5. Open the web interface and go to the **System settings** page.
6. Set *Additional sensor support* to **on**.
7. Restart the add-on.

| | |
|---|---|
| ![Humidity sensor pinout diagram](images/06-vochtsensor-pinout-diagram.png) | ![Add-on PCB with SCL/SDA/3v3/GND marking](images/07-vochtsensor-addon-pcb.png) |

Is your add-on the revision with the black PCB? Then use the connection points on the pin header next to the reset button.

![Black add-on PCB with SDA/SCL/GND/+5V marking](images/16-vochtsensor-addon-pcb-zwart.png)

> **Note:** with *Additional sensor support* on, the add-on reads the sensor and the unit does not. The unit then does not change the fan speed on humidity by itself.

A user did this successfully and described it on the Tweakers forum (in Dutch): <https://gathering.tweakers.net/forum/list_message/66500576#66500576>

---

## Virtual Remote

A virtual remote is a remote that the add-on emulates in software. The add-on uses it to send commands to the ventilation unit, the same commands as a physical remote sends.

A virtual remote uses the I2C connection. This is the wired connection between the add-on and the main board of the unit. You do not need the CC1101 RF module for a virtual remote.

You find the virtual remotes on the **Virtual remotes** page. The add-on can have more than one virtual remote.

### Units that can use a virtual remote

| Works | Does not work |
|---|---|
| CVE family | HRU ECO 250 |
| HRU ECO 350 | HRU ECO 300 |
| HRU ECO BAL | HRU 300V |
| HRU 3 | HRU 375V |
| | HRU 400 |

The units in the right column accept commands only through RF. See [RF Module](#rf-module).

For most ventilation units it is useful to have at least one virtual remote.

### Join a virtual remote to the unit

Before you can use a virtual remote, you must join it to the ventilation unit. This is the same as for a physical remote.

> **Note:** the unit accepts a join only for a short time after it gets power, usually 2 minutes. A restart of only the add-on is not sufficient. You must disconnect the power of the unit.

There are two methods.

**Method 1: the add-on sends the join automatically**

1. Go to the **System settings** page.
2. Set *Send join command* to **next power on**.
3. At *Join from virtual remote*, select the virtual remote that must send the join. <span class="fw-label">From firmware 3.3.0</span>
4. Click **Save**.
5. Pull the plug of the ventilation unit from the wall socket.
6. Put the plug into the wall socket again.

The add-on starts together with the unit and sends the join one time. After that, the setting goes to **off** automatically.

**Method 2: you send the join yourself**

1. Pull the plug of the ventilation unit from the wall socket.
2. Put the plug into the wall socket again.
3. Reload the web interface in your browser and wait until the page shows again. If the power of the unit was off, the add-on also starts again. A join command that you give before that does not arrive.
4. Go to the **Virtual remotes** page.
5. Click the **Join** button of the virtual remote within 2 minutes.

If the join does not work, read the manual of your unit. It tells how your unit accepts a new remote.

### Copy the ID of a physical remote

A virtual remote can use the ID of a physical remote that you already have. If this physical remote is already joined to the unit, a new join is not necessary.

1. Go to the **Virtual remotes** page.
2. Select a virtual remote.
3. Click **Copy ID**. The button becomes green and counts down.
4. During the countdown, do a join on the physical remote. Do not click a button on the page.

If the add-on supports the type of the remote, it detects the type automatically.

### Types of remotes

A virtual remote can emulate these types:

- RFT CVE (536-0020, 536-0024, 536-0124)
- RFT AUTO(-N) (536-0150)
- RFT DemandFlow/QualityFlow (536-0146)

You find pictures of these remotes on <https://github.com/arjenhiemstra/ithowifi/tree/master/remotes>.

### Virtual remote or emulated RF remote

The add-on can emulate a remote in two ways. Do not confuse them.

| | Virtual remote | Emulated RF remote |
|---|---|---|
| Connection to the unit | Wired, through I2C | Wireless, 868 MHz |
| CC1101 RF module necessary | No | Yes |
| Use it for | Units with an I2C connection | Units that work only through RF (HRU ECO 250/300/400), and to emulate wireless sensors such as the RFT CO2 |

---

## RF Module

The CC1101 RF module on the add-on receives and sends the RF signals of Itho remotes. The add-on supports the Itho remotes that are sold most. See [Supported remotes](#supported-remotes).

All functions in this chapter need the CC1101 RF module. The add-on finds the module automatically when it starts. The menu then shows the **RF devices** page.

On the **RF devices** page, each remote has a *Remote function*:

| Remote function | What the add-on does |
|---|---|
| **Receive** | The add-on receives the commands of a physical remote and sends them to the ventilation unit |
| **Monitor Only** | The add-on receives the commands and shows them. It does not control the unit. The remote stays joined to the unit |
| **Send** | The add-on is a remote itself: an emulated RF remote. It sends commands to the unit through RF |

### Move a physical remote to the add-on

You can move a physical remote from the ventilation unit to the add-on. The add-on then receives the commands of the remote and sends them to the unit. The add-on and your home automation software then always know the correct fan speed.

> **Note:** this is not possible for the HRU ECO 250, HRU ECO 300, HRU 300V, HRU 375V and HRU 400. For these units, keep the physical remotes joined to the unit. You can monitor them with the *Remote function* **Monitor Only**. Join the add-on to the unit as an extra remote, see [The add-on as an emulated RF remote](#the-add-on-as-an-emulated-rf-remote).

**Part 1: remove the remote from the unit**

1. Pull the plug of the ventilation unit from the wall socket.
2. Put the plug into the wall socket again.
3. Within 2 minutes, send a leave command with the remote:
   - Most remotes: push all 4 buttons at the same time.
   - Newer remotes, such as the RFT AUTO-N: push 2 buttons that are diagonal to each other for 3 to 8 seconds.

If you are not sure, read the manual of your remote.

**Part 2: join the remote to the add-on**

1. Wait until the unit has had power for more than 2 minutes. If you do not wait, the remote joins the unit again.
2. Reload the web interface in your browser and go to the **RF devices** page.
3. Click the *Learn/Leave mode* button. The add-on is now in learn/leave mode.
4. Send a join command with the remote. On most remotes you push 2 buttons that are diagonal to each other at the same time. If this does not work, read the manual of your remote.
5. Look at the table *RF remotes*. The ID of your remote shows in the first free position.

![RF Remotes setup screenshot](images/08-rf-remotes-setup-screenshot.png)

If the ID does not show after some tries, it is possible that the add-on does not support this remote yet. Send a message with the [contact form](https://www.nrgwatch.nl/en/pages/contact) on the website.

### The add-on as an emulated RF remote

The add-on can be an RF remote itself. It then sends speed commands and timer commands to the ventilation unit through RF, the same as a physical remote.

Use this for:

- Units without an I2C connection that the add-on can use: HRU ECO 250, HRU ECO 300, HRU 300V, HRU 375V and HRU 400.
- A sensor that the add-on emulates, for example an RFT CO2.

Before you can use an emulated RF remote, you must join it to the unit one time.

1. Go to the **RF devices** page.
2. Set the *Remote function* of a remote to **Send** and select the remote type.
3. Click **Update**.
4. Put the ventilation unit in its join mode. The table below gives the method for your unit.
5. Reload the **RF devices** page in your browser and wait until the page shows again. If the power of the unit was off, the add-on also starts again. A join command that you give before that does not arrive.
6. Within 2 minutes, click the blue **Join** button of the remote.

| Unit | How to put the unit in its join mode |
|---|---|
| CVE-S ECO, CVE ECO 2, HRU ECO 150, HRU ECO 200, HRU ECO 350 | Pull the plug from the wall socket, wait 15 seconds and put the plug in again. |
| HRU ECO 250, HRU ECO 300 | On the display of the unit, select the option **LEARN** in the menu *Communicatie*. |
| HRU 300V, HRU 375V | Use the Itho service app (screen *Koppelen van sensoren*). Or hold button B on the unit until the LED slowly flashes blue. |
| HRU 400 | Use the Itho service app (screen *Binding modus*). Or hold button B on the unit for 5 seconds until the LED slowly flashes blue. |

After that, the unit accepts a join for 2 minutes. The manual of your unit gives the procedure in detail.

> **Caution:** the HRU ECO 250, HRU ECO 300, HRU 300V, HRU 375V and HRU 400 do not go into join mode when you pull the plug.

After the join, you can use the add-on as a physical remote.

### RF remote types

On the **RF devices** page you select which remote the add-on emulates. The add-on then sends the commands of that remote.

| Type | Remark |
|---|---|
| RFT CVE, RFT-N, RFT AUTO-N, RFT DF/QF, RFT RV, RFT PIR, RFT Spider | |
| RFT CO2 | With this type you have stepless control of the unit, from 0 to 100 %. On a CVE this possibly does not work reliably, because the antennas of the add-on and the unit are too near to each other. On a CVE, use PWM2I2C for stepless control |
| RFT AUTO | Can also send `away`, only through the API <span class="fw-label">From firmware 3.3.1</span> |
| Orcon 15RF | For Orcon units. Joins with a handshake <span class="fw-label">From firmware 3.3.0</span> |
| Orcon CO2 | For Orcon units. Joins with a handshake. Sends away, low, medium, high, auto and timer 1 to 3 <span class="fw-label">From firmware 3.3.0</span> |
| RF (old protocol), RF (old protocol, variant 2) | For older Itho units, see [Older Itho units](#older-itho-units-old-rf-protocol) <span class="fw-label">From firmware 3.3.0</span> |

### Change the type of a remote

The ventilation unit remembers a joined remote by its ID and by its type.

If you change the type of a remote and keep the ID, the unit can ignore the commands of the new type. The web interface asks for a confirmation when you click **Update**. This applies to remotes with the function **Send** and to virtual remotes.

Do this instead:

1. Give the remote a new ID.
2. Select the new type.
3. Click **Update**.
4. Join the remote to the unit again.

### Older Itho units (old RF protocol)

<span class="fw-label">From firmware 3.3.0</span>

Older Itho units know only the old Itho RF protocol. They do not respond to the normal emulated RF remotes. This function is tested on an old CVE ECO 2.

For these units, use a remote of the type **RF (old protocol)**:

1. Go to the **RF devices** page.
2. Set the *Remote function* of a remote to **Send**.
3. Select the type **RF (old protocol)** and click **Update**.
4. Pull the plug of the ventilation unit from the wall socket.
5. Put the plug into the wall socket again.
6. Reload the web interface in your browser and wait until the page shows again. If the power of the unit was off, the add-on also starts again. A join command that you give before that does not arrive.
7. Within 2 minutes, click the blue **Join** button of the remote.

Limits of this type:

- It can send only low, medium, high, timer 1, timer 2, timer 3, join and leave.
- The unit sends nothing back. Thus the add-on shows no status for this unit.
- It is not available for virtual remotes.

Some old remotes use other command codes. Does the unit respond to its own remote after a join, but not to the add-on? Then try the type **RF (old protocol, variant 2)**. The join procedure is the same.

If the unit does not respond at all, see [Capture the old RF protocol](#capture-the-old-rf-protocol).

### See the RF commands (debug)

The web interface can show the RF commands that the add-on receives. Go to the **Syslog** page and select a level at *RF Debug log level*:

| Level | What you see |
|---|---|
| **Level 0** | Nothing. The debug option is off |
| **Level 1** | All Itho remote commands that the add-on recognizes, with the ID of the remote |
| **Level 2** | All RF packets from a remote that is configured on the add-on. See <https://github.com/arjenhiemstra/ithowifi/tree/master/remotes> for how to use this |
| **Level 3** | All RF packets that the add-on processes. Many of these packets do not come from Itho devices |

The RF log shows on the **Syslog** page after the add-on receives the first RF command. If MQTT has a connection, the add-on also sends the lines to the topic `<base topic>/debug/rf`. See [Using the API](#using-the-api-webapi-and-mqtt).

Each line of a received RF packet shows three values:

- `rssi`: the signal strength in dBm.
- `lqi`: the link quality.
- `foff`: the frequency offset.

While the RF log is on, a line `RFS:` shows each minute. This line gives the receive counters since the last restart.

The setting *RF status in syslog (flash)* writes the `RFS:` line to the system log too. This setting is off by default.

> **Caution:** set *RF status in syslog (flash)* to on only for a short time. One line each minute wears the flash memory.

![RF debug log screenshot](images/09-rf-debug-log-screenshot.png)

### Capture the old RF protocol

<span class="fw-label">From firmware 3.3.0</span>

Use this if an older Itho unit does not respond to a remote of the type RF (old protocol). On the **Syslog** page, at *Old Itho RF protocol capture*, you can see what the add-on receives.

| Option | What it does |
|---|---|
| **Receive** | The add-on listens only to the old protocol. Normal RF receive is off during this time. After 30 minutes the add-on goes back to normal RF receive automatically |
| **Receive (loose)** | Use this if **Receive** shows nothing while you push a button on a remote |
| **Signal scan (20 s)** | Logs each RF burst for 20 seconds, of all protocols |
| **Off** | Stops the capture and goes back to normal RF receive |

Each frame that the add-on receives shows as a line `RF1 rx`, with the decoded content and the raw bytes. Each frame that a remote of the type RF (old protocol) sends shows as a line `RF1 tx`.

These lines go to the RF log and to the system log. If MQTT has a connection, they also go to `<base topic>/debug/rf`.

### RF kWh meters

<span class="fw-label">From firmware 3.4.0</span>

The add-on can read kWh meters that answer through RF. Examples are the meters in Klimaatgarant installations.

**Set it to on**

1. Go to the **System settings** page.
2. At *RF kWh meters*, set *kWh meter polling* to on. It is off by default.
3. Save the settings. The menu now shows the **kWh meters** page.

**Add a meter**

1. Go to the **kWh meters** page.
2. Type the ID that is printed on the meter. The ID has six hex characters, for example `77FC4D`.
3. Give the meter a name.
4. Click **Save**.

You can add 8 meters at most.

The page also shows meters that the add-on receives through RF and that are not in your list. This includes the meters of your neighbours. Click **Add** to put such a meter in your list.

**Set the interval**

*Poll interval* is the time between two requests to each meter. The range is 10 to 3600 seconds. The default is 60 seconds.

**Read the counters**

- API: `GET /api/v2/kwhmeters`.
- MQTT: `<base topic>/kwhmeter/<id>`, one retained topic for each meter.
- Home Assistant integration: energy sensors with the name of the meter, one for each counter that is not zero.

---

## Updating firmware

You can easily update the add-on's firmware via the web interface.

1. Open the web interface and go to the **Update** menu.
2. The page lists the firmware versions from the GitHub releases. Stable versions are shown by default; tick *Show beta firmware version(s)* to see the test versions as well (newest features, may still contain bugs). Pick a version under *Firmware version*; the link to its release notes appears next to it.
3. Click the **Install** button (only shown when the chosen version differs from the installed one).
4. The add-on automatically retrieves the chosen firmware from GitHub and installs it. Follow the progress on the page; once the update is done, the add-on automatically reboots.

With a normal update your settings are preserved. Only a factory reset erases the configuration (see [Resetting the module](#resetting-the-module)).

**Progress in Home Assistant.** Both Home Assistant integrations, the REST and the MQTT one, show the add-on as an *update entity*; during an update the progress is shown as a progress bar.

**Uploading a firmware file yourself.** If the automatic retrieval does not work (for example without an internet connection), you can also manually upload a `.bin` firmware file on the Update page. The same can be done via the emergency firmware after a failsafe boot (see [Resetting the module](#resetting-the-module)).

---

## Resetting the module

### Fail safe boot / module factory reset

Should it unexpectedly happen that the module is no longer reachable due to an incorrect configuration, it is possible to boot the module in fail safe mode. This formats the file system with the configuration files, and the module starts a simplified web interface with which it is possible to flash new firmware.

The procedure for this reset is as follows:

1. press the reset button
2. wait until the WiFi status LED starts blinking rapidly (2x per sec)
3. then, within 2 sec, press the "Fail save" (on some revisions "default") button
4. shortly after, the WiFi LED will start blinking once per second
5. If you do not want to flash new firmware, skip this step.
   The add-on has now started an access point with a simplified "emergency" firmware. With this, only new firmware can be flashed. The web page can be reached at the following address: <http://192.168.4.1/update>
   Uploading new firmware can take a minute; wait calmly until the page refreshes and shows the result.
6. press the reset button

After this, all settings are erased and the add-on will start in factory default mode.

There is also a YouTube video available that shows this procedure:
<https://youtu.be/3sWclzq73n4>

This method is only available when using 'official' firmware, or firmware based on it.

**Hardware revisions up to 2.5** (see the back of the add-on):

To activate this mode for hardware revisions up to version 2.5, a different procedure must be followed:

Connect the two metal pads labelled 'failsafe' on the board to each other. This is easiest with a soldering iron and a bit of solder, or by connecting the pads with, for example, a screwdriver.

When powering on the Itho with the add-on installed, the add-on will perform the fail save procedure and remove all settings. New firmware can optionally also be loaded as described earlier.

After this procedure, remove any solder connection that is present, and put the module back into use as described in this manual.

---

## Hmmm… where do I find more information?

There is an enormous amount of useful information on the wiki:
<https://github.com/arjenhiemstra/ithowifi/wiki>
It is for users and by users. Feel free to make changes here too.

On tweakers.net there is a thread on the forum about this add-on.
It also contains more information about using this add-on in combination with e.g. Home Assistant, Domoticz and other systems.

You can also go there for questions.
The link is: <https://gathering.tweakers.net/forum/list_messages/1976492/0>

For further questions, feedback and code changes, you can get in touch via <info@nrgwatch.nl> or <https://www.github.com/arjenhiemstra/ithowifi>.

---

## Hardware revisions

Images may differ slightly from the product you received; the operation is identical.

**Hardware revision 1:**

![Hardware revision 1: Status LED, WiFi LED, connection to Itho board](images/10-hwrev1-led-locations.png)

**Hardware revision 2 (newer revisions with fail safe button):**

![Hardware revision 2 with fail safe button](images/11-hwrev2-new-failsafe-button.jpg)

**Hardware revision 2 (older revisions with failsafe solder option):**

![Hardware revision 2 with failsafe solder option](images/12-hwrev2-old-failsafe-solder.png)

---

## Installation example

Installation header for the add-on in the red circle.
Depending on the production date of the Itho box, the board may look slightly different.

![Itho main board with installation header circled in red](images/13-itho-basisprint-install-header.jpg)

Add-on correctly installed:

![Add-on correctly installed on the main board](images/14-addon-installed-on-basisprint.jpg)

---

## Node-red automation example

Below is a Node-RED example:

```json
[{"id":"78e45008.cda2f","type":"mqtt out","z":"79360772.4553e8","name":"itho","topic":"itho/cmd","qos":"0","retain":"true","broker":"b4eed736.102278","x":430,"y":1000,"wires":[]},{"id":"98cc2161.c3896","type":"inject","z":"79360772.4553e8","name":"itho level 127","topic":"","payload":"127","payloadType":"str","repeat":"","crontab":"","once":false,"onceDelay":0.1,"x":170,"y":1000,"wires":[["78e45008.cda2f"]]},{"id":"5a4ffa98.c88454","type":"inject","z":"79360772.4553e8","name":"itho level 254","topic":"","payload":"254","payloadType":"str","repeat":"","crontab":"","once":false,"onceDelay":0.1,"x":170,"y":1060,"wires":[["78e45008.cda2f"]]},{"id":"1e824b95.a04104","type":"inject","z":"79360772.4553e8","name":"itho level 0","topic":"","payload":"0","payloadType":"str","repeat":"","crontab":"","once":false,"onceDelay":0.1,"x":160,"y":940,"wires":[["78e45008.cda2f"]]},{"id":"b4eed736.102278","type":"mqtt-broker","z":"","name":"MQTT Server","broker":"192.168.1.2","port":"1883","clientid":"","usetls":false,"compatmode":false,"keepalive":"60","cleansession":true,"birthTopic":"","birthQos":"0","birthPayload":"","closeTopic":"","closeQos":"0","closePayload":"","willTopic":"","willQos":"0","willPayload":""}]
```

---

## Supported remotes

Itho remotes that have been tested working:

![Overview of Itho Daalderop RFT transmitters](images/15-appendix-d-rft-overview.png)
