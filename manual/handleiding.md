![NRG.Watch logo](images/00-nrgwatch-logo.png)

# Itho WiFi add-on: Gebruikershandleiding

**Versie:** V1.13

**Datum:** 14-06-2026

| | |
|---|---|
| ![CVE add-on revisie 1.x](images/01-addon-cve-rev1.jpg) | ![CVE add-on revisie 2.x](images/02-addon-cve-rev2.jpg) |
| **CVE add-on revisie 1.x** | **CVE add-on revisie 2.x** |
| ![Non-CVE add-on revisie 1.x](images/03-addon-noncve-rev1.jpg) | |
| **Non-CVE add-on revisie 1.x** | |

---

## Inhoudsopgave

- [Voorwoord](#voorwoord)
- [Fysieke Installatie CVE Add-on](#fysieke-installatie-cve-add-on)
- [Fysieke Installatie non-CVE Add-on](#fysieke-installatie-non-cve-add-on)
- [Extra informatie voor de HRU ECO 250 en HRU ECO 300](#extra-informatie-voor-de-hru-eco-250-en-hru-eco-300)
- [Add-on verbinden met wifi](#add-on-verbinden-met-wifi)
- [Itho bedienen](#itho-bedienen)
- [Koppelen met domotica](#koppelen-met-domotica)
- [Apparaat-specifieke informatie](#apparaat-specifieke-informatie)
- [Temperatuur/Vochtsensor](#temperatuurvochtsensor)
- [Virtual Remote](#virtual-remote)
- [RF-Module](#rf-module)
- [Firmware bijwerken](#firmware-bijwerken)
- [Module resetten](#module-resetten)
- [Hmmm, maar…. Waar vind ik verdere informatie?](#hmmm-maar-waar-vind-ik-verdere-informatie)
- [Hardware revisies](#hardware-revisies)
- [Installatievoorbeeld](#installatievoorbeeld)
- [Node-RED automatiseringsvoorbeeld](#node-red-automatiseringsvoorbeeld)
- [Ondersteunde afstandsbedieningen](#ondersteunde-afstandsbedieningen)

---

## Voorwoord

Bedankt voor de aanschaf van een (of meerdere) add-on modules, veel plezier met het gebruik!

Een belangrijke waarschuwing vooraf! Verschillende Itho apparaten (in ieder geval de CVE's en HRU ECO 200) zijn niet aanraakveilig als er spanning op staat, ook de laag voltage delen niet. Haal daarom altijd de spanning van het apparaat bij het installeren van een add-on op de printplaat. Zo voorkom je schade aan jezelf en je itho! Indien nodig, bedien de knopjes op de printplaat van de CVE add-on alleen met materiaal dat geen stroom kan geleiden.

Dit is een beknopte handleiding om je op weg te helpen de add-on fysiek te installeren en te verbinden met je eigen wifi netwerk. Informatie over verdere specifieke installaties is online te vinden.

**Firmwareversies.** Sommige functies zijn er pas vanaf een bepaalde firmwareversie. Bij die functies staat een label, bijvoorbeeld <span class="fw-label">Vanaf firmware 3.4.0</span>. Je hebt dan die versie of een nieuwere nodig. Is die versie nog geen stabiele versie? Dan vind je haar bij de beta-versies, zie [Firmware bijwerken](#firmware-bijwerken).

Deze handleiding, de plug-ins voor oa. Home Assistant en Homey, de wiki en verdere informatie online zijn een community effort, een verzameling van bijdragen van gebruikers voor gebruikers. Zonder deze bijdragen was oa. dit document er niet geweest. Het wordt zeer gewaardeerd als je aanvullingen, aanpassingen en/of suggesties hebt!

**Bronnen waar verdere informatie te vinden is:**

- Wiki pagina: <https://github.com/arjenhiemstra/ithowifi/wiki>
- Tweakers.net forum: <https://gathering.tweakers.net/forum/list_message/82125986>
- Tweakers.net forum (WPU specifiek): <https://gathering.tweakers.net/forum/list_messages/2154474>
- Meest gestelde vragen: <https://gathering.tweakers.net/forum/list_messages/1976492/0#label-faq>

---

## Fysieke Installatie CVE Add-on

De add-on is een printplaat (PCB). De add-on zit ter bescherming in een antistatisch zakje.

**In het zakje:**

- De add-on.
- Een PCB-afstandshouder.

**Gereedschap:** een platte schroevendraaier, om de deksel van de unit te openen. Voor het plaatsen van de add-on heb je geen gereedschap nodig.

> **Waarschuwing:** haal de stekker van de ventilatie-unit uit het stopcontact voordat je de unit opent.

### Open de unit

1. Haal de add-on en de PCB-afstandshouder uit het zakje.
2. Haal de stekker van de ventilatie-unit uit het stopcontact.
3. Zoek de uitstekende nokken aan de bovenkant en de onderkant van de unit. De nokken houden de deksel vast.
4. Duw de platte schroevendraaier tussen de deksel en een nok. Wip de deksel los van de nok.
5. Doe dit bij elke nok.
6. Verwijder de deksel. Je ziet nu het kastje van de basisprint.
7. Open het kastje:
   - Kastje met een deurtje: zet de platte schroevendraaier in het midden van het deurtje en open het deurtje.
   - Kastje met een zwarte kap: pak de kap aan beide uiteinden vast. Duw de uiteinden opzij en trek de kap tegelijk omhoog.

Is jouw unit anders? Lees dan de installatiehandleiding van de fabrikant.

### Plaats de add-on

> **Let op:** heb je een CVE-S Optima Inside (met ingebouwde CO2-sensor)? Dan zijn de stappen anders. Zie [Plaats de add-on in een CVE-S Optima Inside](#plaats-de-add-on-in-een-cve-s-optima-inside).

1. Zoek de 2×4 pin interface op de basisprint. De rode cirkel in de foto toont de plaats. De basisprint van jouw unit kan er iets anders uitzien.
   ![Itho basisprint met installatie-header in rood omcirkeld](images/13-itho-basisprint-install-header.jpg)
2. Zoek het gat in de basisprint dat op dezelfde plaats zit als het gat in de add-on.
3. Duw de korte, kromme kant van de PCB-afstandshouder in dit gat.
4. Duw de add-on op de 2×4 pin interface. De afstandshouder gaat in het gat van de add-on. De foto toont de add-on op de juiste plaats.
   ![Add-on correct geïnstalleerd op de basisprint](images/14-addon-installed-on-basisprint.jpg)

De afstandshouder houdt de add-on op zijn plaats. Zonder de afstandshouder kunnen soldeerpunten na verloop van tijd lostrillen. Wil je de add-on eerst testen? Dan kun je de afstandshouder na de test plaatsen.

> ### Plaats de add-on in een CVE-S Optima Inside
>
> Bij een CVE-S Optima Inside (met ingebouwde CO2-sensor) zit een klein bordje met de CO2-sensor op de 2×4 pin interface. Volg deze stappen:
>
> 1. Haal het CO2-bordje van de basisprint. Bewaar de kleine afstandshouders die vrijkomen.
> 2. Plaats de meegeleverde PCB-afstandshouder in de basisprint.
> 3. Duw de add-on op de 2×4 pin interface.
> 4. Plaats een van de kleine afstandshouders tussen de add-on en het CO2-bordje.
> 5. Duw het CO2-bordje op de add-on. De add-on heeft hiervoor extra lange pinnen. De CO2-sensor blijft gewoon werken.
>
> Stel de add-on na de installatie in op aansturing met de virtual remote. PWM2I2C werkt niet op deze modellen. Zie [CVE-familie](#cve-familie-cve-cve-silent-hru-eco-200).

### Sluit de stroom aan en controleer de leds

1. Steek de stekker van de ventilatie-unit in het stopcontact.
2. Kijk naar de leds op de add-on. De tekst op de add-on toont welke led de *WIFI status* led is en welke led de *itho status* led.
   ![Add-on met de WIFI status led en de itho status led](images/11-hwrev2-new-failsafe-button.jpg)

Jouw add-on kan er anders uitzien. Zie [Hardware revisies](#hardware-revisies) voor de andere revisies.

| Led | Wat je ziet | Betekenis |
|---|---|---|
| Itho status led | Kort aan, daarna uit | De add-on communiceert met de basisprint |
| Wifi status led | Knippert | De add-on heeft een access point gestart |

### Sluit de unit

1. Sluit het kastje van de basisprint.
2. Plaats de deksel terug op de unit.

De add-on is nu geïnstalleerd. Ga verder met [Add-on verbinden met wifi](#add-on-verbinden-met-wifi).

---

## Fysieke Installatie non-CVE Add-on

De add-on is een printplaat (PCB). De add-on zit ter bescherming in een antistatisch zakje.

Heb je een behuizing besteld? Dan zit de add-on al in de behuizing.

> **Let op:** haal de add-on niet uit de behuizing. De behuizing kan daardoor beschadigen.

**Je hebt nodig:** een korte netwerkkabel van goede kwaliteit (CAT6a, STP, 25 cm).

1. Zit de add-on in een antistatisch zakje? Haal de add-on dan uit het zakje.
2. Zoek de COM/Service poort op je Itho unit. Deze poort lijkt op een netwerkpoort (RJ45 connector).
3. Sluit de netwerkkabel aan op de add-on.
4. Sluit de andere kant van de kabel aan op de COM/Service poort.

De add-on is nu geïnstalleerd. De add-on start een access point. Ga verder met [Add-on verbinden met wifi](#add-on-verbinden-met-wifi).

### Voeding

De add-on krijgt stroom van de Itho unit via de netwerkkabel. In bijna alle gevallen is dat genoeg.

Sommige revisies van de HRU ECO 300 leveren niet genoeg stroom. De communicatie met de HRU is dan niet stabiel. Sluit in dat geval een USB-voeding aan op de add-on.

---

## Extra informatie voor de HRU ECO 250 en HRU ECO 300

Voor de HRU ECO 250 en de HRU ECO 300 heb je twee extra onderdelen nodig:

- Een adapterbordje.
- Een PCI-e splitterkabel.

### Installeer het adapterbordje

1. Haal de PCI-e kabel uit de HMI van de HRU.
2. Sluit deze PCI-e kabel aan op de PCI-e splitterkabel.
3. Sluit één kant van de splitterkabel aan op de HMI.
4. Sluit de andere kant van de splitterkabel aan op het adapterbordje.
5. Verbind het adapterbordje met de add-on via de netwerkkabel.

![HRU ECO 250/300 adapter installatie](images/04-hru250-300-adapter-installed.png)

### Bediening van de HRU ECO 250 en HRU ECO 300

De add-on kan deze modellen alleen bedienen met de CC1101 RF module. De virtual remote werkt niet op deze modellen.

Je hoeft de RF module niet te activeren. De add-on vindt de RF module bij het opstarten en activeert de module automatisch.

De Setup Wizard helpt je:

1. In de stap **Device** herkent de wizard de HRU ECO 250 of HRU ECO 300. De wizard verbergt de instellingen van de virtual remote en toont een melding dat een RF-remote nodig is.
2. Configureer in de stap **RF** een RF-remote met de *Remote function* **Send**.
3. Koppel (join) deze RF-remote aan de HRU. De procedure is dezelfde als voor een fysieke remote.

Heb je de stap **RF** in de wizard overgeslagen? Dan kun je dit later doen op de pagina **RF Devices**.

> **Let op:** toont het menu geen **RF Devices**? Ga dan naar de pagina **System settings**. Controleer of de RF module aan staat. Herstart daarna de add-on.

---

## Add-on verbinden met wifi

Dit hoofdstuk vertelt hoe je de add-on met je wifi-netwerk verbindt en hoe je de basisinstellingen maakt.

Je hebt een telefoon, een tablet of een computer met wifi nodig.

> **Let op:** de add-on kan alleen 2,4 GHz wifi-netwerken gebruiken. 5 GHz netwerken werken niet.

### Verbinden met de add-on

Na de installatie start de add-on een eigen wifi-netwerk: het access point. De wifi status led knippert dan één keer per seconde.

1. Open de wifi-instellingen van je telefoon, tablet of computer.
2. Maak verbinding met het wifi-netwerk van de add-on:
   - Netwerknaam (SSID): **nrg-itho-XXXX**. De laatste 4 tekens zijn voor elke add-on anders.
   - Wachtwoord: **password**
3. Open een browser.
4. Ga naar `http://nrg-itho-XXXX.local`. Vervang XXXX door de 4 tekens uit de netwerknaam.

Werkt dit adres niet? Ga dan naar <http://192.168.4.1>. Dit komt bijvoorbeeld voor op Android.

Het access point blijft aan totdat de add-on verbinding heeft met je wifi-netwerk. Daarna gaat het access point na 15 minuten uit. Je kunt deze tijd aanpassen bij *AP time out* op de pagina **WiFi setup**.

### Setup Wizard

De Setup Wizard start automatisch. De wizard heeft vijf stappen. De wizard slaat de stappen over die niet voor jouw add-on gelden.

**Stap 1: WiFi**

![Setup Wizard stap 1: WiFi setup](images/17-wizard-step1-wifi.png)

1. Kijk in de lijst *Available networks* en kies je wifi-netwerk. Staat je netwerk niet in de lijst? Klik dan op **Scan again**.
2. Typ het wachtwoord van je wifi-netwerk.
3. Wil je een andere naam voor de add-on? Pas dan de *Hostname* aan.
4. Klik op **Connect**.
5. Wacht tot de pagina *Connected to* toont met de naam van je netwerk en een IP-adres.
6. Schrijf dit IP-adres op. Je hebt het later nodig om de web interface vanuit je eigen netwerk te openen.

Lukt de verbinding niet? Dan toont de pagina de oorzaak: het wachtwoord is fout of het netwerk is niet gevonden. Verbeter de invoer en klik opnieuw op **Connect**.

**Stap 2: Device**

![Setup Wizard stap 2: Device settings](images/18-wizard-step2-device.png)

De wizard herkent het type van je ventilatie-unit, bijvoorbeeld CVE-Silent, HRU 350 of DemandFlow. De wizard kiest de meest gebruikte instellingen voor dit type. Wil je ze aanpassen? Klik dan op **Override Defaults**.

Bij een CVE-Silent vraagt de wizard welk model je hebt: met ingebouwde CO2-sensor (Optima Inside) of een standaard model. Klik op de knop van jouw model.

Heeft je unit geen aansluiting voor I2C-communicatie (bijvoorbeeld de HRU 400)? Dan biedt de wizard de RF standalone modus aan. In deze modus bedient de add-on de unit alleen met RF-commando's.

**Stap 3: RF**

De wizard slaat deze stap over als de add-on geen CC1101 RF module heeft.

![Setup Wizard stap 3: RF remote setup](images/19-wizard-step3-rf.png)

In deze stap configureer je de RF-remotes. Je kunt nu een remote koppelen (join) aan de ventilatie-unit. Je kunt deze stap ook overslaan en dit later doen op de pagina **RF Devices**.

Koppel (join) in RF standalone modus in deze stap een geëmuleerde RFT CO2-remote aan de unit. De add-on gebruikt deze remote om de unit te bedienen en de status uit te lezen.

**Stap 4: MQTT**

![Setup Wizard stap 4: MQTT setup](images/20-wizard-step4-mqtt.png)

Deze stap is optioneel.

> **Tip:** gebruik je Home Assistant? Gebruik dan onze Home Assistant integratie. Je hebt daarvoor geen MQTT-server nodig en Home Assistant vindt de add-on automatisch. Laat *MQTT Active* in deze stap uit en klik op **Next**. Zie na de wizard [Home Assistant](#home-assistant).

Vul de gegevens van je MQTT-server in als je de add-on via MQTT wilt koppelen, bijvoorbeeld aan Domoticz of andere domotica software.

Home Assistant MQTT Auto Discovery is de oude methode voor Home Assistant. Deze methode is verouderd: er komen alleen nog bugfixes en in firmware 4.x verdwijnt de methode. Zet dit alleen aan als je het al gebruikt.

**Stap 5: HA**

De wizard slaat deze stap over als MQTT uit staat.

![Setup Wizard stap 5: Home Assistant discovery](images/21-wizard-step5-ha.png)

Deze stap heeft geen instellingen. De stap vertelt dat de add-on de ventilatorsnelheid en de ventilatorstatus naar Home Assistant stuurt. Je kunt later meer sensoren toevoegen op de pagina **HA discovery**.

Klik op **Finish**.

### Na de wizard

De wizard slaat de instellingen op en toont *Setup complete!*

1. Verbind je telefoon, tablet of computer weer met je eigen wifi-netwerk.
2. Open een browser.
3. Ga naar het IP-adres dat je in stap 1 van de wizard hebt opgeschreven.

Je ziet nu de web interface van de add-on. Je kunt alle instellingen later aanpassen in de web interface. Het is niet nodig om de wizard opnieuw te doorlopen.

---

## Itho bedienen

De Itho is nu te bedienen via de web interface van de add-on (<http://nrg-itho-A1B2.local>, A1B2 vervangen), via een domotica-koppeling (zie [Koppelen met domotica](#koppelen-met-domotica)) of rechtstreeks via de API.

Er zijn verschillende mogelijkheden om de Itho te bedienen en de instellingen aan te passen.

Voor CVE's, de HRU ECO 150 en de HRU ECO 200 zijn er 2 manieren om de snelheid te regelen: remote-commando's (virtual of RF) en het traploze PWM2I2C-protocol. Voor andere apparaten (bijvoorbeeld de HRU ECO 350) zijn alleen de remote-commando's (virtual remote en/of RF-remote) beschikbaar. Voor de HRU ECO 250 en HRU ECO 300 werken uitsluitend RF-remote commando's. Om RF-remote commando's te versturen moet de CC1101 RF-module aanwezig zijn op de add-on. Virtual-remote commando's (waarbij de add-on een fysieke remote emuleert) worden via de fysieke I2C-verbinding met de Itho verstuurd.

Wat per apparaat precies mogelijk is, staat in het hoofdstuk [Apparaat-specifieke informatie](#apparaat-specifieke-informatie).

De startpagina markeert de actieve stand op de knoppen van de virtual remote en toont, zolang een timer loopt, de resterende tijd. Staat PWM2I2C aan en *Force medium/auto mode* uit, dan verschijnt een waarschuwing zodra de ventilator in een andere stand dan medium of auto staat: de schuif en de knoppen hebben dan geen effect (zie *Veelvoorkomende problemen* hieronder). De knoppen van een remote staan in een kader; de titel van het kader noemt de remote waarmee ze versturen (bijvoorbeeld *virtual remote 0* met de naam ervan).

Meer details over de verschillende mogelijkheden en de eventuele beperkingen zijn op de wiki te vinden:

<https://github.com/arjenhiemstra/ithowifi/wiki/Controlling-the-speed-of-a-fan>

### Veelvoorkomende problemen

- **De add-on meldt "success", maar de Itho reageert niet op een virtual remote.** De virtual remote is dan niet (meer) bij de Itho bekend. Koppel opnieuw: haal de spanning van de Itho, zet hem weer aan en druk binnen 2 minuten op de blauwe join-knop achter die remote op de **Virtual remotes** pagina. Of neem het ID van je fysieke afstandsbediening over: selecteer de virtual remote, klik op **Copy ID** en druk binnen de afgetelde tijd op de join-combinatie van je fysieke remote. De Itho kent dat ID al, dus koppelen is dan niet nodig.
- **Sommige standen werken wel vanaf de fysieke remote, maar niet vanaf de add-on.** Dat gebeurt als de fysieke remote de Itho in een andere stand dan auto of medium heeft gezet. Maak een virtual remote die voor elk commando een auto- of medium-commando stuurt, zie <https://github.com/arjenhiemstra/ithowifi/wiki/Controlling-the-speed-of-a-fan#help-a-speed-command-does-not-work>.
- **Een snelheidspercentage werkt niet, of het speed-commando geeft een foutmelding.** Het traploze PWM2I2C-protocol bestaat alleen op de CVE's, de HRU ECO 150 en de HRU ECO 200. Gebruik op andere apparaten de remote-commando's (low, medium, high, timers), of een geëmuleerde RFT CO2-remote via RF voor traploze bediening (zie [RF-Module](#rf-module)).
- **RF-bediening van een CVE werkt niet betrouwbaar.** Bij de CVE's zitten de antennes van de add-on en de unit dicht bij elkaar. Bedien een CVE daarom via I2C: met een virtual remote of PWM2I2C.
- **De Itho geeft een sensorfout (rode leds) nadat je een RFT CO2-remote hebt geëmuleerd.** De Itho verwacht regelmatig een bericht van zijn CO2-sensor. Zet bij *RF CO2 control* op de **System settings** pagina de keep-alive aan. <span class="fw-label">Vanaf firmware 3.3.0</span>
- **Verliest mijn fysieke afstandsbediening zijn koppeling als ik de add-on koppel?** Nee. Een Itho onthoudt meerdere remotes, de fysieke remote blijft gewoon werken naast de add-on.
- **Een oude Itho (bijvoorbeeld een CVE ECO 2 met 9-polige stekker) reageert nergens op.** Die kent alleen het oude RF-protocol, zie *Oudere Itho units* in het hoofdstuk [RF-Module](#rf-module).

### Itho-instellingen: back-up en herstellen

<span class="fw-label">Vanaf firmware 3.4.0</span>

Op de pagina *Itho settings* in de web interface lees je alle instellingen van de Itho uit en kun je ze aanpassen. Maak altijd eerst een back-up voordat je een instelling wijzigt: met de knop *Download backup* sla je een JSON-bestand op (naam `itho-settings-<apparaattype>-<datum>.json`) met het apparaattype, de Itho firmware- en hardwareversie en alle instellingen. Een back-up is ook handig als je een vraag stelt voor support. De knoppen voor back-up en herstel verschijnen alleen na een complete, verse uitlezing van de Itho; instellingen uit de browsercache tellen niet mee (klik dan op *Retrieve settings*).

Zo maak je een back-up en zet je die later terug:

1. Klik op *Retrieve settings*. Mislukte uitlezingen worden automatisch opnieuw geprobeerd; de statusregel meldt of alle instellingen gelezen zijn, anders staat er welke niet gelukt zijn (knop *Retry failed settings*).
2. Klik op *Download backup* en bewaar het bestand.
3. Terugzetten: kies het back-upbestand bij *Choose file*. Oudere `settings.json`-bestanden van vorige firmwareversies werken ook. Een bestand van een ander Itho-apparaattype wordt geweigerd; bij een andere Itho firmwareversie worden de instellingen op naam gekoppeld en krijg je een waarschuwing.
4. Vink aan wat je wilt terugzetten. Instellingen die al gelijk zijn aan de back-up staan grijs en zijn niet aangevinkt, afwijkende instellingen zijn vooraf geselecteerd (knoppen *Select all*, *Select changed*, *Select none*).
5. Klik op *Restore selected* en bevestig. Elke instelling wordt een voor een geschreven en teruggelezen van de Itho; mislukte schrijfacties worden tot 3 keer herhaald.
6. Controleer de kolom *Result* (bijvoorbeeld bevestigd, ongewijzigd, waarde buiten het toegestane bereik, mislukt) en de samenvattingsregel met het aantal bevestigde, ongewijzigde en mislukte instellingen.

De knop *Update* bij een losse instelling schrijft de waarde ook en leest hem terug; het resultaat staat boven de tabel.

### CO2-regeling

<span class="fw-label">Vanaf firmware 3.4.0</span>

De add-on kan de ventilatorsnelheid zelf regelen op CO2-metingen, zonder domotica software. Dat doe je op de pagina **CO2 control**. Het menu-item verschijnt als er een RF CO2-sensor (RFT CO2 of Orcon CO2) aan de add-on gekoppeld is, als er een CO2-meting via de API is gepost, of als de regeling aan staat. Standaard staat de regeling uit.

**Sensoren.** De regeling gebruikt de hoogste meting van de sensoren die je kiest:

- RF CO2-sensoren die op de **RF devices**-pagina aan de add-on gekoppeld zijn met de *Remote function* **Receive** of **Monitor Only**. Vink *Use* aan bij elke sensor die mee moet tellen.
- Metingen die via de API gepost worden met `POST /api/v2/co2control/measurement`, bijvoorbeeld `{"co2":820,"source":"living"}`. `co2` is in ppm (1 tot 10000), `source` is een optionele naam; maximaal vier bronnen. Zet *Readings from the API* op *Ignore* om ze niet mee te tellen.

Een meting die ouder is dan 15 minuten wordt niet meer gebruikt (of ouder dan de tijd bij *Sensor lost after* als die korter is); een sensor op de API moet dus minstens zo vaak posten.

> **Let op:** een sensor die ook aan de ventilatie-unit gekoppeld is, stuurt de unit zelf aan. Kies een van de twee: ontkoppel de sensor van de unit voordat je hem hier gebruikt.

**Instellingen.** Eén keer per minuut berekent de add-on het ventilatieniveau uit de meting:

| Instelling | Betekenis | Standaard | Bereik |
|---|---|---|---|
| *CO2 control* | Aan of uit | Uit | |
| *Minimum ventilation up to (ppm)* | Tot deze waarde draait de ventilator op de minimale ventilatie | 800 | 400 tot 4950 |
| *Maximum ventilation from (ppm)* | Vanaf deze waarde draait de ventilator op de maximale ventilatie; minstens 50 boven de vorige waarde | 1200 | 450 tot 5000 |
| *Minimum ventilation (%)* | Laagste niveau van de regeling | 20 | 0 tot 99 |
| *Maximum ventilation (%)* | Hoogste niveau van de regeling | 100 | 1 tot 100 |
| *Maximum change (% per minute)* | Grootste stap omhoog of omlaag per minuut; 0 = geen limiet | 4 | 0 tot 100 |
| *Sensor lost after (minutes)* | Tijd zonder meting waarna de ventilator naar de minimale ventilatie gaat | 30 | 5 tot 720 |
| *Manual command holds (minutes)* | Pauze na een handmatig commando; 0 = geen pauze | 60 | 0 tot 720 |

Tussen de twee ppm-waarden loopt het niveau in een rechte lijn op van de minimale naar de maximale ventilatie.

**Handmatige commando's.** Een snelheids- of remote-commando vanuit de web interface, de API, MQTT of een remote die aan de add-on gekoppeld is, pauzeert de regeling voor de tijd bij *Manual command holds*. Een timer pauzeert de regeling voor de duur van de timer. Tijdens de pauze is de status *manual* en beëindig je de pauze met de knop **Resume CO2 control now**.

**Sensor kwijt.** Zonder meting blijft de ventilator staan waar hij staat (status *waiting*). Na de tijd bij *Sensor lost after* gaat de ventilator naar de minimale ventilatie (status *sensor lost*).

**Ventilator.** Bij *Set the fan with* kies je hoe de add-on de ventilator aanstuurt:

- **Automatic** (standaard): PWM2I2C-snelheid op een CVE of HRU ECO 150/200, op andere units de RF CO2-remote van de add-on (de *RFT CO2 send remote* bij *RF CO2 control* op de **System settings** pagina), en zonder die twee de eerste virtual remote of de eerste RF-remote met de functie Send.
- **PWM2I2C speed**, **RF CO2 remote of the add-on**, **Virtual remote (low, medium, high)** of **RF remote (low, medium, high)**: je eigen keuze. Vul bij de laatste twee de *Remote index* in: de index van de remote op zijn pagina, geteld vanaf 0.

Een virtual remote of RF-remote kent alleen low, medium en high: het onderste derde deel van de curve is low, het bovenste derde deel high. Is de gekozen uitgang niet bruikbaar, dan toont de pagina *Not available with the current settings.* en is de status *no output*.

De tabel bovenaan de pagina toont de status, de gebruikte CO2-waarde met de sensor, het ventilatieniveau met het doel en de gebruikte uitgang. De instellingen en de status staan ook in de API: met `GET /api/v2/co2control` lees je ze uit, met `PUT /api/v2/co2control` wijzig je instellingen, bijvoorbeeld `{"enabled":1,"ppm_min":750,"ppm_max":1100}`.

### Vochtregeling

<span class="fw-label">Vanaf firmware 3.4.0</span>

De add-on kan de ventilator zelf tijdelijk hoger zetten (boost) als de luchtvochtigheid snel stijgt, bijvoorbeeld tijdens het douchen, zonder domotica software. Dat doe je op de pagina **Humidity control**. Het menu-item verschijnt als er een vochtmeting beschikbaar is (van de sensor van de add-on of unit, een RF-sensor of de API) of als de regeling aan staat. Standaard staat de regeling uit.

**Sensoren.** De regeling kijkt naar:

- de vochtsensor van de add-on of unit (zie [Temperatuur/Vochtsensor](#temperatuurvochtsensor)), elke 10 seconden;
- RF-sensoren die luchtvochtigheid melden en op de **RF devices**-pagina aan de add-on gekoppeld zijn met de *Remote function* **Receive** of **Monitor Only**;
- metingen die via de API gepost worden met `POST /api/v2/humcontrol/measurement`, bijvoorbeeld `{"hum":63.5,"source":"bathroom"}`. `hum` is in % (1 tot 100), `source` is een optionele naam; maximaal vier bronnen. Zet *Readings from the API* op *Ignore* om ze niet mee te tellen.

Vink *Use* aan bij elke sensor die mee moet tellen. Elke sensor wordt apart beoordeeld. Metingen van één sensor die minder dan 5 seconden na elkaar komen worden overgeslagen; na meer dan 15 minuten zonder meting begint de detectie voor die sensor opnieuw.

**Instellingen.**

| Instelling | Betekenis | Standaard | Bereik |
|---|---|---|---|
| *Humidity control* | Aan of uit | Uit | |
| *Rising above (% per minute)* | Een meting telt als de luchtvochtigheid sneller stijgt dan dit | 1,8 | 0,1 tot 30 |
| *Rising readings in a row* | Aantal van zulke metingen achter elkaar dat nodig is | 3 | 1 tot 10 |
| *Total rise needed (%)* | Stijging die deze metingen samen moeten halen | 2 | 0,5 tot 30 |
| *Boost ventilation (%)* | Ventilatieniveau tijdens de boost | 100 | 10 tot 100 |
| *Boost lasts (minutes)* | Duur van de boost | 30 | 1 tot 240 |
| *Stop on a drop above (% per minute)* | Een snellere daling beëindigt de boost eerder, bijvoorbeeld als er een raam open gaat; 0 = uit | 18 | 0 tot 100 |
| *Manual command holds (minutes)* | Tijd dat een handmatig commando een nieuwe boost blokkeert; 0 = geen pauze | 60 | 0 tot 720 |

Een boost start als zoveel metingen achter elkaar elk sneller stijgen dan *Rising above* en samen de *Total rise needed* halen. Een nieuwe stijging tijdens een boost laat de boosttijd opnieuw ingaan.

**Handmatige commando's.** Een snelheids- of remote-commando vanuit de web interface, de API, MQTT of een remote die aan de add-on gekoppeld is, beëindigt een boost en blokkeert een nieuwe voor de tijd bij *Manual command holds*. Een timer blokkeert een boost voor de duur van de timer.

**Met de hand starten en stoppen.** Staat de regeling aan, dan start de knop **Start a boost now** direct een boost en beëindigt **Stop** de boost. Beide beëindigen ook de pauze na een handmatig commando.

**Ventilator.** Bij *Set the fan with* kies je de uitgang op dezelfde manier als bij de [CO2-regeling](#co2-regeling): **Automatic** (standaard), **PWM2I2C speed**, **RF CO2 remote of the add-on**, **Virtual remote (high, then low)** of **RF remote (high, then low)**. Na de boost gaat de ventilator terug naar de snelheid van voor de boost (PWM2I2C), naar geen vraag (RF CO2-remote) of naar low (een virtual remote of RF-remote, die tijdens de boost high stuurt).

**Samen met de CO2-regeling.** Staat de CO2-regeling aan, dan loopt de boost via de CO2-regeling en gebruikt hij de uitgang daarvan; de instellingen onder *Fan* op deze pagina zijn dan verborgen. Het hoogste van de twee niveaus wint.

De instellingen en de status staan ook in de API: met `GET /api/v2/humcontrol` lees je ze uit, met `PUT /api/v2/humcontrol` wijzig je instellingen, bijvoorbeeld `{"enabled":1,"level":80,"run_time":20}`. Met `{"start":true}` start je een boost en met `{"stop":true}` beëindig je hem.

---

## Koppelen met domotica

De add-on is eenvoudig te koppelen aan domotica software. Voor Home Assistant, Homey en Domoticz is er een kant-en-klare integratie; andere platforms koppel je via MQTT of de REST API.

### Home Assistant

De aanbevolen koppeling is de [ithowifi-ha-integration](https://github.com/arjenhiemstra/ithowifi-ha-integration), de integratie van NRG.Watch zelf. Hij werkt via de REST API, dus zonder MQTT broker, en geeft je onder meer:

- automatische detectie van add-ons in je netwerk
- een fan entiteit met snelheidsregeling, standen (low, medium, high, auto, autonight, away) en timerknoppen
- sensoren passend bij je apparaat: temperaturen, luchtvochtigheid, toerentallen, CO2, bypass, filter, foutcodes en meer
- sensoren per remote (bijvoorbeeld een RFT CO2) en Itho Spider thermostaten als climate entiteiten

Installeren op Home Assistant 2026.11 of nieuwer: ga naar **Instellingen** > **Marketplace**, kies **Add from link**, vul `arjenhiemstra/ithowifi-ha-integration` in en klik op **Add** en daarna op **Install**. Op oudere versies van Home Assistant installeer je de integratie via HACS als custom repository. Daarna vindt Home Assistant de add-on vanzelf: hij verschijnt onder **Instellingen** > **Apparaten en diensten** bij de ontdekte apparaten. Wordt hij niet gevonden, voeg hem dan toe met zijn IP-adres.

Alternatieven voor Home Assistant: de community plugin [haithowifi](https://github.com/jasperslits/haithowifi) op basis van de MQTT API, en MQTT Auto Discovery vanuit de add-on zelf. Beide hebben een MQTT broker nodig (zie *MQTT* hieronder). MQTT Auto Discovery is verouderd (op de **MQTT** pagina gemarkeerd als *Deprecated*): er komen alleen nog bugfixes en in firmware 4.x verdwijnt het. De MQTT API zelf blijft bestaan.

### Homey

Voor Homey is er de [Itho Daalderop app](https://homey.app/nl-nl/app/nl.monkeysoft.nrgwatch/Itho-Daalderop/) van Monkeysoft in de Homey app store. De app werkt via de REST API: installeer de app, voeg de add-on toe als apparaat en bedien je Itho vanuit Homey en je flows.

### Domoticz

Voor Domoticz is er de [ithowifi-domoticz-integration](https://github.com/arjenhiemstra/ithowifi-domoticz-integration), een Python plugin van NRG.Watch zelf die via de REST API werkt, dus zonder MQTT broker. De plugin maakt dezelfde set apparaten als de Home Assistant integratie, in de vorm die Domoticz kent: een selector voor de ventilatiestand en een dimmer voor de snelheid, sensoren voor alle statuswaarden van de unit, een selector per afstandsbediening met de standen van dat type, de waarden die een RF afstandsbediening meldt, en voor warmtepomp, AutoTemp en DemandFlow de modus, storingen, kamers en zones als eigen apparaten. Geactiveerde Itho instellingen worden setpoints.

Installeren: kloon de repository in de plugins map van Domoticz (`git clone https://github.com/arjenhiemstra/ithowifi-domoticz-integration ithowifi`), herstart Domoticz en kies bij **Setup** > **Hardware** het type **IthoWiFi (NRG.Watch add-on for Itho)** met het IP-adres van de add-on. Firmware 3.0.0 of nieuwer; kamers, zones, storingen en instellingen vragen 3.4.0. Zet het logniveau van de hardware op alles om de meldingen van de plugin in het Domoticz log te zien.

De oudere instelling *Domoticz MQTT* op de **MQTT** pagina (in/out topics, device en sensor IDX) is verouderd: er komen alleen nog bugfixes en in firmware 4.x verdwijnt hij. Gebruik de plugin.

### Andere platforms

- **Homebridge (Apple HomeKit):** de community plugin [Homebridge Itho Daalderop HUE](https://github.com/SanderBaron/homebridge-itho-daalderop-HUE) brengt je CVE naar Apple HomeKit. Hij communiceert via de WebAPI of MQTT (MQTT aanbevolen voor directe updates) en biedt optioneel een koppeling met Philips Hue.
- **Andere platforms:** koppelen via MQTT of de REST API.
- **Eigen scripts en automatiseringen:** gebruik de API, zie *De API gebruiken* hieronder. De documentatie van de API staat ook in de web interface van de add-on.

### MQTT

Wil je de add-on via MQTT koppelen aan domotica? Dan heb je een MQTT-server (broker) nodig. De web interface en de WebAPI werken overigens ook zonder MQTT. Heb je nog geen MQTT-server, dan vind je via onderstaande link een prima voorbeeld hoe je deze installeert op bijvoorbeeld een Raspberry Pi:

<https://randomnerdtutorials.com/how-to-install-mosquitto-broker-on-raspberry-pi/>

### De API gebruiken (WebAPI en MQTT)

De add-on heeft twee API's waarmee je de Itho kunt uitlezen en bedienen, bijvoorbeeld vanuit eigen scripts of domotica: een **WebAPI** (HTTP) en een **MQTT API**. Beide accepteren dezelfde commando's.

De volledige en altijd actuele lijst met endpoints en commando's voor jouw firmwareversie vind je in de web interface onder het menu **API** (interactieve documentatie). De onderliggende OpenAPI-specificatie is ook rechtstreeks op te halen via `http://<add-on>/api/openapi.json`.

**WebAPI (HTTP)**

Er zijn twee varianten:

- **REST API (v2)**: een JSON-API onder `/api/v2/…`. Een greep uit de endpoints:
  - `GET /api/v2/deviceinfo`: apparaat- en firmware-informatie
  - `GET /api/v2/ithostatus`: alle actuele statuswaarden
  - `GET /api/v2/speed` en `GET /api/v2/lastcmd`: huidige snelheid en laatste commando
  - `GET /api/v2/remotes`, `/api/v2/vremotes` en `/api/v2/rfstatus`: (virtuele) remotes en RF-status
  - `GET` en `PUT /api/v2/settings`: instellingen uitlezen en wijzigen
  - `POST /api/v2/command`: een commando sturen (bijvoorbeeld een ventilatiestand)
  - `POST /api/v2/vremote` en `POST /api/v2/rfremote/command`, `/co2`, `/demand`, `/config`: virtual- en RF-remote commando's
  - `POST /api/v2/wpu/outside_temp` en `/api/v2/wpu/manual_control`: WPU-specifiek
  - <span class="fw-label">Vanaf firmware 3.4.0</span> `GET /api/v2/wpu/faults`: actieve en gemelde storingen van de WPU met teksten (ook op MQTT `<base>/wpufaults`; de Home Assistant integratie toont ze als "Fault" en "Current fault")
  - <span class="fw-label">Vanaf firmware 3.4.0</span> `GET /api/v2/wpu/fault_settings` en `POST /api/v2/wpu/fault_settings/refresh`: storingsinstellingen van de WPU (alleen lezen), zie [WPU (warmtepomp)](#wpu-warmtepomp)
  - <span class="fw-label">Vanaf firmware 3.4.0</span> `GET /api/v2/autotemp/rooms`, `PUT /api/v2/autotemp/rooms` (kamernamen) en `POST /api/v2/autotemp/rooms/refresh`: kamerconfiguratie van de Autotemp, zie [AutoTemp](#autotemp)
  - <span class="fw-label">Vanaf firmware 3.4.0</span> `GET /api/v2/demandflow/zones` en `PUT /api/v2/demandflow/zones` (zonenamen): de twaalf zones van een DemandFlow / QualityFlow met hun waarden, zie [DemandFlow / QualityFlow](#demandflow-qualityflow)
  - <span class="fw-label">Vanaf firmware 3.4.0</span> `GET /api/v2/kwhmeters`: de RF kWh-meters met hun tellers, zie *RF kWh-meters* in het hoofdstuk [RF-Module](#rf-module)
  - `GET` en `PUT /api/v2/co2control` en `POST /api/v2/co2control/measurement`: instellingen en status van de CO2-regeling, en een CO2-meting posten, zie [CO2-regeling](#co2-regeling)
  - `GET` en `PUT /api/v2/humcontrol` en `POST /api/v2/humcontrol/measurement`: instellingen en status van de vochtregeling, en een vochtmeting posten, zie [Vochtregeling](#vochtregeling)
- **Legacy API (v1)**: eenvoudige uitlees-API in query-stijl via `/api.html`, bijvoorbeeld:
  - `http://<add-on>/api.html?get=ithostatus`
  - `http://<add-on>/api.html?get=currentspeed` (overige waarden: `lastcmd`, `queue`, `remotesinfo`)

  Het uitlezen en wijzigen van instellingen is verplaatst naar de REST API (`GET`/`PUT /api/v2/settings`).

<span class="fw-label">Vanaf firmware 3.4.0</span> **Timer met een vrije duur.** Een timercommando kan zijn eigen duur in minuten meekrijgen met het veld `duration` (1 tot 255), op `POST /api/v2/command`, `/api/v2/vremote` en `/api/v2/rfremote/command`, als `duration=` op `api.html`, en in de JSON van MQTT en de websocket. Het commando `timer` heeft altijd een duur nodig; `timer1`, `timer2` en `timer3` zonder duur gebruiken de waarden timer 1 tot 3 uit de Itho-instellingen.

Een RF-commando dat het gekozen remote-type niet kan versturen (bijvoorbeeld `medium` op een RFT AUTO) geeft een foutmelding met de reden terug in plaats van success.

**MQTT API**

Als MQTT is geconfigureerd, gebruikt de add-on onderstaande topics. Het *base topic* is instelbaar (standaard `itho`):

- `itho/cmd`: publiceer hier je commando's naar de add-on (dezelfde set als de WebAPI).
- `itho/cmd/response`: het antwoord van de add-on op een commando.
- `itho/state`: hier publiceert de add-on een JSON met alle statuswaarden.
- `itho/lwt`: de online/offline status van de add-on (Last Will & Testament).
- <span class="fw-label">Vanaf firmware 3.4.0</span> `itho/wpufaults`: alleen bij een warmtepomp, de actieve en gemelde storingen met teksten (retained, gepubliceerd bij een wijziging).
- <span class="fw-label">Vanaf firmware 3.4.0</span> `itho/kwhmeter/<id>`: één retained topic per RF kWh-meter (id als `77_FC_4D`), gepubliceerd na elk antwoord op een uitvraag.
- `itho/debug/rf`: zolang de RF-log aan staat (*RF Debug log level* 1, 2 of 3 op de **Syslog** pagina) publiceert de add-on hier elke regel van de RF-log (niet retained).
- `itho/debug/i2c`: zolang de I2C sniffer aan staat (op de **Debug** pagina) publiceert de add-on hier elke regel van de sniffer (niet retained).

Voor de debug-topics is er geen aparte instelling: ze volgen de schakelaars van de RF-log en de I2C sniffer in de web interface en werken alleen als MQTT verbonden is. Kan MQTT het aantal regels niet bijhouden, dan worden regels overgeslagen (met een waarschuwing in de systeemlog). Terwijl MQTT niet verbonden is, wordt niets bewaard.

Een werkend voorbeeld (Node-RED) dat naar `itho/cmd` publiceert, staat in het [Node-RED automatiseringsvoorbeeld](#node-red-automatiseringsvoorbeeld).

---

## Apparaat-specifieke informatie

De add-on herkent automatisch welk Itho-apparaat is aangesloten en past de beschikbare instellingen en uitleesbare statuswaarden daarop aan. Hieronder staat per apparaat(groep) hoe het wordt aangestuurd, welke informatie de add-on uitleest en waar je op moet letten.

Naast de hieronder per apparaat beschreven aansturing kan vanaf de add-on bij **elke ventilator (CVE en HRU)** en **DemandFlow** een RFT CO2-remote geëmuleerd worden. Na koppeling met het apparaat kan het daarmee traploos van 0-100% aangestuurd worden, in stapjes van een half procent. Dit werkt zowel bij een I2C-aansluiting als in RF-standalone modus. Alleen bij de CVE's kan deze RF-communicatie minder betrouwbaar zijn; zie het hoofdstuk *CVE-familie* hieronder.

> **Let op:** welke statuswaarden en instellingen precies beschikbaar zijn, hangt af van het model én de firmwareversie van het Itho-apparaat. De web interface en de API-pagina tonen altijd de actuele, volledige lijst voor jouw apparaat. De waarden hieronder zijn voorbeelden van wat een apparaat zoal rapporteert.

### Ondersteunde HRU-modellen

Het artikelnummer staat op het typeplaatje/sticker van je Itho. x is een willekeurig cijfer. Een letter achter het nummer (A, S) telt niet mee.

| Model | Artikelnummer | Add-on |
|---|---|---|
| HRU ECO 150E / 150P | 03-0001x | CVE add-on |
| HRU ECO 200E / 200P | 03-0040x | CVE add-on |
| HRU ECO 250R / 250P | 03-0021x | non-CVE set (met adapter en RF-module) |
| HRU ECO 300R / 300P | 03-0030x, 03-00500, 03-00501 | non-CVE set (met adapter en RF-module) |
| HRU ECO 300 DUO Zone | 03-00502 | non-CVE set (met adapter en RF-module) |
| HRU ECO 350 LR / LP / HR / HP | 03-00389, 03-0039x | non-CVE add-on |
| HRU 300V | 03-00851 | non-CVE add-on + RF-module |
| HRU 375V | 03-00853 | non-CVE add-on + RF-module |
| HRU 400 | 03-00584, 03-00632 | non-CVE add-on + RF-module |
| HRU ECO LE / HE / LP / HP BAL | 545-426x, 545-427x | non-CVE add-on |
| HRU 3 (3) | 545-421x t/m 545-425x | non-CVE add-on |
| HRU 3 (2) | 545-41xx, 542-0005 | non-CVE add-on |
| HRU 3 (1) | 545-40xx | Niet ondersteund |
| HRU 2 | 540-7003 t/m 540-7009, 540-7010, 540-702x | Niet ondersteund |
| HRU 1 | 540-7001, 540-7002 | Niet ondersteund |

### CVE-familie (CVE, CVE-Silent, HRU ECO 200)

**Modellen:** CVE, CVE-Silent, de HRU ECO 150 (in de web interface herkend als *CVE-SilentExt*) en de HRU ECO 200 (in de web interface herkend als *CVE-SilentExtPlus*). Ook de CVE ECO2 wordt herkend, maar biedt alleen basisstatus.

**Aansturing:** deze units communiceren via de fysieke I2C-verbinding op de basisprint. De snelheid kan op twee manieren geregeld worden:

- **Remote-commando's**: een *virtual remote* die de add-on emuleert, of een fysieke/RF-remote (RF vereist de CC1101-module).
- **PWM2I2C**: een traploos protocol voor staploze regeling (0-100%). Dit is alleen beschikbaar op de CVE's, de HRU ECO 150 en de HRU ECO 200, niet op de andere apparaten.

Standaard staat de add-on in PWM2I2C-modus; de remote-modus kun je instellen via *System settings*.

> **Let op (modellen met ingebouwde CO2-sensor):** bij CVE-S Optima Inside-modellen met een ingebouwde CO2-sensor werkt PWM2I2C niet: de PWM2I2C-commando's worden overruled door de interne CO2-sensor. Gebruik bij deze modellen virtual remote-aansturing. Het ingebouwde CO2-bordje komt bovenop de add-on, zie de stappen bij [Fysieke Installatie CVE Add-on](#fysieke-installatie-cve-add-on).

**Wat de add-on uitleest (o.a.):** ventilatieniveau/-setpoint (%), gevraagd en actueel toerental (rpm), gekozen stand, foutcode, opstartteller, bedrijfsuren, **CO2-waarde (ppm)**, klepstand en aanwezigheidstimer. Nieuwere CVE's hebben een ingebouwde vochtsensor; zie het hoofdstuk [Temperatuur/Vochtsensor](#temperatuurvochtsensor).

De **CVE-Silent** meldt aanvullend onder meer de hoogst gemeten CO2 (ppm) en RH (%), de interne luchtvochtigheid (%) en temperatuur (°C) en afwezigheidstimers. De **HRU ECO 200** heeft de meest uitgebreide set van de familie, met daarnaast onder meer filtergebruik (uren), buiten- en afblaastemperatuur, gemiddelde uitblaastemperatuur, bypassmodus en -stand, en de maximale CO2-/RH-niveaus. De **HRU ECO 150** heeft zijn eigen instellingen en statuslijst, met dezelfde labels als de HRU ECO 200 voor de waarden die hij meldt.

> **Let op (RF bij CVE's):** bij de CVE's zitten de antennes van de add-on en de unit dicht bij elkaar. Dit kan bij RF-aansturing (zoals een geëmuleerde RFT CO2-remote) tot communicatieproblemen leiden. Gebruik bij de CVE's daarom bij voorkeur de I2C-aansturing (virtual remote of PWM2I2C).

### HRU warmteterugwinning via I2C (HRU ECO 350, HRU ECO BAL, HRU 3)

**Modellen:** HRU ECO 350 LR / LP / HR / HP, HRU ECO LE / HE / LP / HP BAL (in de web interface: *HRU ECO-fan*), HRU 3 (3) en HRU 3 (2).

**Aansturing:** via de I2C-verbinding, met remote-commando's (virtual remote of RF). Het traploze PWM2I2C-protocol is bij deze modellen **niet** beschikbaar: alleen de remote-standen/commando's. Met een CC1101 RF-module kun je een RFT CO2-remote emuleren en de HRU traploos regelen in stappen van 0,5%.

**Wat de add-on uitleest (o.a.):** gevraagde ventilatiestand (%), balans (%), toevoer- en afvoerventilator (zowel gevraagd als actueel toerental), toevoer-, afvoer-, ruimte- en buitentemperatuur (°C), klep- en bypassstand, vorst- en boilertimers, filterteller, globale foutcode, actuele modus, hoogst gemeten CO2 (ppm) en RH (%), luchtkwaliteit (%) en de resterende override-timer. De HRU ECO BAL rapporteert een vergelijkbare set rond toevoer/afvoer, temperaturen, bypass en filtergebruik.

<span class="fw-label">Vanaf firmware 3.4.0</span> **Systeemoverzicht (startpagina):** herkent de add-on de unit als *HRU 350*, *HRU ECO-fan*, *HRU 250-300*, *CVE-SilentExt* (de HRU ECO 150) of *CVE-SilentExtPlus* (de HRU ECO 200), dan toont de startpagina van de web interface boven de ventilatorknoppen een tekening van de unit: de warmtewisselaar, de vier luchtstromen met hun temperatuur (buitenlucht in, toevoer naar de woning, afvoer uit de woning, afblaas naar buiten), de toevoer- en afvoerventilator met toerental of debiet, de bypass (open of dicht) en de vorstklep. Is het temperatuurverschil tussen de buitenlucht en de afgezogen lucht minstens 3 °C en is de bypass dicht, dan staat in de warmtewisselaar een berekend terugwinpercentage. Naast de titel staan de gevraagde snelheid en, als ze actief zijn, de timer, bypass open, vorstbeveiliging en een storing. Onder de tekening staan tegels met de waarden die de unit meldt: kamertemperatuur, hoogste CO2, hoogste luchtvochtigheid, luchtkwaliteit, balans en filterteller.

> <span class="fw-label">Vanaf firmware 3.2.0</span> **DuoZone:** HRU-units met twee zones (DuoZone) worden herkend; de zonegegevens verschijnen op de RF Status-pagina van de web interface (en via `GET /api/v2/rfstatus`).

### HRU ECO 250 / HRU ECO 300 / HRU ECO 300 DUO Zone

**Aansturing:** deze modellen worden **uitsluitend via RF (CC1101)** aangestuurd en uitgelezen; de Virtual Remote-optie werkt hier niet. Er moet daarvoor een RF-remote vanaf de add-on gekoppeld worden.

**Speciale hardware:** een adapterbordje en een PCI-e splitterkabel zijn nodig. De fysieke installatie hiervan staat in het hoofdstuk [Extra informatie voor de HRU ECO 250 en HRU ECO 300](#extra-informatie-voor-de-hru-eco-250-en-hru-eco-300). Bij sommige revisies van de HRU ECO 300 kan de unit te weinig stroom leveren; sluit in dat geval een USB-voeding aan op de add-on.

**Wat de add-on uitleest (o.a.):** buiten- en gemengde-luchttemperatuur (°C), toevoer- en afvoerdebiet (m³/h), inlaat-, afvoer- en uitgeblazen-luchttemperatuur (°C), relatieve en absolute ventilatorsnelheid (%), de massflow in- en uitgaand (kg/h), bypassstand (%), gewenste inlaattemperatuur, uitgebreide vorstgegevens, motortoerental (rpm), de hoogst gemeten RH/CO2 en het stroomverbruik van de ventilator (mA).

De startpagina toont ook voor deze modellen het systeemoverzicht met de warmtewisselaar en de luchtstromen, zie *Systeemoverzicht* bij [HRU warmteterugwinning via I2C](#hru-warmteterugwinning-via-i2c-hru-eco-350-hru-eco-bal-hru-3).

### Apparaten zonder I2C: RF-standalone (bijv. HRU 400)

<span class="fw-label">Vanaf firmware 3.1.0</span>

Sommige units (bijvoorbeeld de HRU 400) hebben geen voor de add-on bruikbare I2C-verbinding. Hiervoor is de **RF-standalone modus**: de add-on slaat I2C volledig over en werkt alleen via RF (CC1101).

- **Activeren:** de Setup Wizard biedt dit aan bij apparaten zonder I2C; later kan het ook via *System settings*.
- Vanaf de add-on kan een RFT CO2-remote geëmuleerd worden. Nadat deze aan de HRU is gekoppeld, kan de HRU hiermee traploos aangestuurd worden van 0-100% in stapjes van een half procent.
- Met een gekoppelde, geëmuleerde RFT CO2-remote kan periodiek de status (zoals ventilatiestand en temperaturen) opgevraagd worden.
- <span class="fw-label">Vanaf firmware 3.4.0</span> **Systeemoverzicht:** wordt de unit gevolgd op de pagina **RF status** en stuurt hij zijn luchttemperaturen via RF, dan toont de startpagina dezelfde tekening als bij de I2C-units (warmtewisselaar, luchtstromen met temperaturen, ventilatoren, bypass), zie *Systeemoverzicht* bij [HRU warmteterugwinning via I2C](#hru-warmteterugwinning-via-i2c-hru-eco-350-hru-eco-bal-hru-3). Dit werkt voor de HRU 400 en voor een Orcon WTW; waarden die de unit niet stuurt worden weggelaten.

Voor deze modus is een CC1101 RF-module vereist.

### Orcon (Compact-10, MVS-15xxx, HRC)

<span class="fw-label">Vanaf firmware 3.3.0</span>

De add-on ondersteunt ook de Orcon Compact-10, MVS-15xxx en HRC. Bij MVS-15xxx staat xxx voor de ingebouwde vocht- of CO2-optie, bijvoorbeeld MVS-15RH of MVS-15RH CO2B. Deze units hebben geen aansluiting voor de add-on en worden volledig via RF aangestuurd: gebruik de non-CVE add-on met de CC1101 RF-module in RF-standalone modus, gevoed via de USB-aansluiting.

- Voeg op de pagina **RF devices** een remote van het type **Orcon 15RF** toe met de remote-functie *Send* en koppel deze aan de Orcon (join; zie de handleiding van de Orcon voor het in koppelstand zetten van de unit). De add-on gedraagt zich dan als een Orcon 15RF-afstandsbediening: afwezig, laag, midden, hoog, auto en timer 1 t/m 3.
- Een remote van het type **Orcon CO2** emuleert een Orcon CO2-sensor. Hiermee kan de ventilatievraag traploos gestuurd worden (RF CO2 control), net als met de geëmuleerde RFT CO2-remote bij Itho-units.
- De add-on kan de status van de Orcon opvragen. De MVS-15xxx meldt zijn ventilatiestand; temperatuur- of debietsensoren heeft hij niet.

### DemandFlow / QualityFlow

QualityFlow en DemandFlow zijn hetzelfde product: QualityFlow is de combinatie met een HRU, DemandFlow de combinatie met een CVE.

**Aansturing:** via de I2C-verbinding. DemandFlow is een vraaggestuurd ventilatiesysteem met meerdere ruimtes; bediening en uitlezing lopen via de web interface, MQTT en de WebAPI. Een CC1101 RF-module is niet nodig.

**Wat de add-on uitleest (o.a.):** bedrijfsstatus en -modus, relatieve vochtigheid per badkamer (%), afvoerventilator (%), CO2 in het plenum (ppm) plus de berekende CO2 per ruimte (keuken, toilet, woonkamer, slaapkamers, enzovoort), de berekende klep-/flapstanden en het berekende luchtdebiet per ruimte (m³/h), en de foutcode.

<span class="fw-label">Vanaf firmware 3.4.0</span> **Systeemoverzicht (startpagina):** met een DemandFlow of QualityFlow toont de startpagina van de web interface boven de ventilatorknoppen een tekening van het systeem: bovenaan de ventilatorunit met het percentage van de afvoerventilator (en van de toevoerventilator als de unit dat meldt), daaronder het plenum met zijn CO2-waarde, en links en rechts daarvan de twaalf zones, elk met een klep en een kaartje. Op het kaartje staan de berekende CO2 (groen onder 800 ppm, oranje onder 1200 ppm, daarboven rood), het luchtdebiet (m³/h) en, waar gemeten, de luchtvochtigheid; in de klep staan het zonenummer en de klepstand. Een zone zonder waarden is grijs. Boven de tekening staan de status en de instelling van de unit, en een storing in rood.

Onder de tekening kun je bij **Room names** elke zone een eigen naam geven (maximaal 23 tekens); zonder eigen naam staat de zonenaam van de unit op het kaartje. De namen worden op de add-on bewaard; er wordt niets naar de unit geschreven. De zones met hun waarden en namen zijn beschikbaar via `GET /api/v2/demandflow/zones`; met `PUT /api/v2/demandflow/zones` stel je de namen in.

### AutoTemp

**Modellen:** AutoTemp en AutoTemp Basic.

**Aansturing:** via de I2C-verbinding. AutoTemp is een zoneregeling (per kamer), bijvoorbeeld voor vloerverwarming; bediening en uitlezing via de web interface, MQTT en de WebAPI. Een CC1101 RF-module is niet nodig. Met een RF-module leest en bedient de add-on Itho Spider RF-thermostaten <span class="fw-label">Vanaf firmware 3.3.0</span>, zie het RF-hoofdstuk.

**Wat de add-on uitleest (o.a.):** modus, conditie en foutcode, en per ruimte (tot 12 kamers) de gemeten temperatuur, het setpoint en het afgegeven vermogen (% en kW), plus de klepstanden per verdeler/zone.

<span class="fw-label">Vanaf firmware 3.4.0</span> **Systeemoverzicht (startpagina):** met een AutoTemp toont de startpagina van de web interface een tekening van de installatie in plaats van de ventilatorknoppen: de warmtebron met aanvoer en retour, per verdeler (master, sub 1, sub 2) een verdeelbalk met zijn kleppen, en per kamer (thermostaat A tot L) een kaartje met de actuele temperatuur, het setpoint en het vermogen. De master staat onderaan, bij de warmtebron, met de sub-verdelers erboven. Een verdeler heeft 12 klepposities; de posities na de laatste klep die in gebruik is, worden weggelaten.

- een klep is grijs als hij niet aanwezig is, gestreept met een **X** als hij aanwezig is maar niet aan een thermostaat gekoppeld (de AutoTemp regelt deze klep zelf, bijvoorbeeld een badkamer), of gekleurd met de letter van de kamer; het getal in de klep is de actuele klepwaarde;
- afwijkingen worden in de tekening gemarkeerd en erboven vermeld: een klep in twee kamers, een kamer met een klep die niet aanwezig is, of een kamer zonder kleppen tussen kamers die ze wel hebben;
- meldt de AutoTemp een klepstoring op een verdeler, dan staat die in rood achter de naam van die verdeler;
- de stip op een kamerkaartje laat zien hoe lang geleden de thermostaat is gehoord.

Onder de tekening kun je bij **Room names** elke kamer een eigen naam geven (bijvoorbeeld "Woonkamer" voor thermostaat A). De namen worden op de add-on bewaard, op de kamerkaartjes getoond, per kamer door de API teruggegeven en door de Home Assistant integratie gebruikt voor de kamer-apparaten; er wordt niets naar de AutoTemp geschreven.

De configuratie wordt alleen van de AutoTemp gelezen bij het eerste openen van de pagina sinds de start van de add-on, of als je op **Read from Autotemp** drukt; nooit op de achtergrond. De pagina leest alleen: er wordt niets op de AutoTemp gewijzigd. Dezelfde gegevens zijn beschikbaar via `GET /api/v2/autotemp/rooms`, en met **Download JSON** sla je een kopie op.

### WPU (warmtepomp)

De WPU is een warmtepomp (in de firmware aangeduid als *Heatpump*), geen ventilatie-apparaat. Het heeft veruit de uitgebreidste set uitleesbare waarden.

**Aansturing:** via de I2C-verbinding; uitlezing en instellingen via de web interface, MQTT en de WebAPI. Een CC1101 RF-module is niet nodig. Met een RF-module leest en bedient de add-on Itho Spider RF-thermostaten <span class="fw-label">Vanaf firmware 3.3.0</span>, zie het RF-hoofdstuk.

**Wat de add-on uitleest (o.a.):** een groot aantal temperaturen (buiten, boiler boven/onder, verdamper, zuig- en persgas, vloeistof, bron aan/af, CV-aanvoer en -retour, °C), CV-druk (bar), het stroomverbruik van compressor en elektrisch element (A), pompsnelheden voor CV, bron en boiler (%), klepstanden, de status van compressor/element/steunverwarming, diverse timers en een foutcode met gedetailleerde foutbytes.

> De foutcode en foutbytes in de statuslijst zijn ruwe waarden. De teksten van de storingen staan op de startpagina, op de pagina **Heat pump** en in de API (zie hieronder).

<span class="fw-label">Vanaf firmware 3.4.0</span> **Systeemoverzicht (startpagina):** met een WPU of een lucht-water warmtepomp toont de startpagina van de web interface een tekening van de installatie in plaats van de ventilatorknoppen: de bron (bodembron met pomp en flow, of de buitenunit met ventilator en luchttemperatuur bij een lucht-water warmtepomp), de warmtepomp met de compressor, het huis met kamertemperatuur, setpoint en warmtevraag, het tapwatervat met zijn temperaturen, en de aanvoer- en retourtemperatuur. Onder de tekening staan de waarden van het koudemiddelcircuit en de energietellers. Naast de titel toont een badge de actuele modus (bijvoorbeeld verwarmen, tapwater, koelen); bij een actieve storing toont een rode badge de tekst ervan.

**Pagina Heat pump:** als een WPU is aangesloten, staat in het menu een extra item **Heat pump** (verborgen bij alle andere apparaten). Daarop staan:

- de **actuele storingen** (actief, en eerder gemeld maar niet meer actief), met teksten;
- de **storingsinstellingen**: per storing slaat de warmtepomp op hoe hij erop reageert: prioriteit (welke storing getoond wordt als er meerdere actief zijn), storingstijd (hoe lang de storing aanwezig moet zijn), herhaaltijd, aantal herhalingen, hoe hij gemeld wordt (thermostaat, storingsrelais, onbeperkt herhalen) en welke functies geblokkeerd zijn zolang de storing actief is (CV, boiler, vrije koeling, ontluchten, tapwaterelement, luchtregeneratie, compressor, element).

De storingsinstellingen worden alleen van de warmtepomp gelezen bij het eerste openen van de pagina sinds de start van de add-on, of als je op **Read from heat pump** drukt; nooit op de achtergrond. Het lezen duurt een paar seconden. De pagina leest alleen: er wordt niets op de warmtepomp gewijzigd. De storingstijd en herhaaltijd zijn in seconden. Dezelfde gegevens zijn beschikbaar via `GET /api/v2/wpu/fault_settings`, en met **Download JSON** sla je een kopie op.

### Overige herkende apparaten

De add-on herkent ook andere Itho-apparaten op naam. Voorbeelden zijn Air curtain, LoadBoiler, GGBB, CO2 relay, OLB, RF+, Extended (Plus), AreaFlow en RF_CO2. Van deze apparaten toont de add-on alleen de basisinformatie. De add-on toont geen instellingen en geen statuslijst.

Heb je een van deze apparaten en wil je meer ondersteuning? Stuur dan een verzoek via het [contactformulier](https://www.nrgwatch.nl/pages/contact) op de website. Vermeld de naam van het apparaat die de add-on toont.

---

## Temperatuur/Vochtsensor

De add-on kan een sensor voor temperatuur en luchtvochtigheid in de ventilatie-unit uitlezen. De add-on toont de waarden in de web interface en stuurt ze via de API en MQTT.

### Units met een ingebouwde sensor

Nieuwe Itho CVE units hebben af fabriek een vochtsensor. De add-on leest deze sensor automatisch uit. Je hoeft geen instelling aan te passen.

![CVE PCB met vochtsensor](images/05-vochtsensor-cve-pcb.jpg)

### Units zonder sensor

Oudere Itho modellen hebben geen vochtsensor. Je kunt de [temperatuur/vochtsensor uit onze webshop](https://www.nrgwatch.nl/products/hum-temp-sensor-for-itho-cve) zelf inbouwen.

> **Let op:** voor het inbouwen heb je wat technische vaardigheid nodig.

1. Haal de stekker van de ventilatie-unit uit het stopcontact.
2. Sluit de sensor met de meegeleverde kabel aan op de add-on. Solderen is niet nodig. De foto's tonen de aansluitingen van de sensor en de aansluitpunten op de add-on, met rode markeringen en labels.
3. Controleer elk draadje: een draadje moet twee aansluitingen met hetzelfde label verbinden. Bijvoorbeeld SDA op de sensor met SDA op de add-on, en SCL met SCL.
4. Steek de stekker van de ventilatie-unit in het stopcontact.
5. Open de web interface en ga naar de pagina **System settings**.
6. Zet *Additional sensor support* op **on**.
7. Herstart de add-on.

| | |
|---|---|
| ![Vochtsensor pinout diagram](images/06-vochtsensor-pinout-diagram.png) | ![Add-on PCB met SCL/SDA/3v3/GND markering](images/07-vochtsensor-addon-pcb.png) |

Heb je de revisie van de add-on met de zwarte print? Gebruik dan de aansluitpunten op de pinheader naast de reset-knop.

![Zwarte add-on PCB met SDA/SCL/GND/+5V markering](images/16-vochtsensor-addon-pcb-zwart.png)

> **Let op:** met *Additional sensor support* aan leest de add-on de sensor uit en de unit niet. De unit past de ventilatorsnelheid dan niet meer zelf aan op de luchtvochtigheid.

Een gebruiker heeft dit met succes gedaan en beschreven op het Tweakers forum: <https://gathering.tweakers.net/forum/list_message/66500576#66500576>

---

## Virtual Remote

Een virtual remote is een remote die de add-on in software nabootst. De add-on stuurt hiermee commando's naar de ventilatie-unit, dezelfde commando's die een fysieke remote stuurt.

Een virtual remote gebruikt de I2C-verbinding. Dit is de bedrade verbinding tussen de add-on en de basisprint van de unit. Voor een virtual remote heb je de CC1101 RF module niet nodig.

Je vindt de virtual remotes op de pagina **Virtual remotes**. De add-on kan meer dan één virtual remote hebben.

### Units die een virtual remote kunnen gebruiken

| Werkt | Werkt niet |
|---|---|
| CVE-familie | HRU ECO 250 |
| HRU ECO 350 | HRU ECO 300 |
| HRU ECO BAL | HRU 300V |
| HRU 3 | HRU 375V |
| | HRU 400 |

De units in de rechterkolom accepteren alleen commando's via RF. Zie [RF-Module](#rf-module).

Voor de meeste ventilatie-units is het handig om minstens één virtual remote te hebben.

### Koppel een virtual remote aan de unit

Voordat je een virtual remote kunt gebruiken, moet je de remote koppelen (join) aan de ventilatie-unit. Dit is hetzelfde als bij een fysieke remote.

> **Let op:** de unit accepteert een join alleen korte tijd nadat de unit stroom krijgt, meestal 2 minuten. Alleen de add-on herstarten is niet genoeg. Je moet de stroom van de unit halen.

Er zijn twee methodes.

**Methode 1: de add-on stuurt de join automatisch**

1. Ga naar de pagina **System settings**.
2. Zet *Send join command* op **next power on**.
3. Kies bij *Join from virtual remote* de virtual remote die de join moet sturen. <span class="fw-label">Vanaf firmware 3.3.0</span>
4. Klik op **Save**.
5. Haal de stekker van de ventilatie-unit uit het stopcontact.
6. Steek de stekker weer in het stopcontact.

De add-on start tegelijk met de unit en stuurt de join één keer. Daarna gaat de instelling automatisch op **off**.

**Methode 2: je stuurt de join zelf**

1. Haal de stekker van de ventilatie-unit uit het stopcontact.
2. Steek de stekker weer in het stopcontact.
3. Laad de web interface opnieuw in je browser en wacht tot de pagina weer zichtbaar is. Als de stroom van de unit af is geweest, start ook de add-on opnieuw op. Een join-commando dat je eerder geeft, komt niet aan.
4. Ga naar de pagina **Virtual remotes**.
5. Klik binnen 2 minuten op de knop **Join** van de virtual remote.

Lukt de join niet? Lees dan de handleiding van je unit. Daarin staat hoe jouw unit een nieuwe remote accepteert.

### Kopieer het ID van een fysieke remote

Een virtual remote kan het ID gebruiken van een fysieke remote die je al hebt. Is deze fysieke remote al gekoppeld aan de unit? Dan is een nieuwe join niet nodig.

1. Ga naar de pagina **Virtual remotes**.
2. Kies een virtual remote.
3. Klik op **Copy ID**. De knop wordt groen en telt af.
4. Doe tijdens het aftellen een join op de fysieke remote. Klik niet op een knop op de pagina.

Ondersteunt de add-on het type van de remote? Dan herkent de add-on het type automatisch.

### Typen remotes

Een virtual remote kan deze typen nabootsen:

- RFT CVE (536-0020, 536-0024, 536-0124)
- RFT AUTO(-N) (536-0150)
- RFT DemandFlow/QualityFlow (536-0146)

Foto's van deze remotes vind je op <https://github.com/arjenhiemstra/ithowifi/tree/master/remotes>.

### Virtual remote of geëmuleerde RF-remote

De add-on kan een remote op twee manieren nabootsen. Haal ze niet door elkaar.

| | Virtual remote | Geëmuleerde RF-remote |
|---|---|---|
| Verbinding met de unit | Bedraad, via I2C | Draadloos, 868 MHz |
| CC1101 RF module nodig | Nee | Ja |
| Gebruik bij | Units met een I2C-verbinding | Units die alleen via RF werken (HRU ECO 250/300/400), en om draadloze sensoren zoals de RFT CO2 na te bootsen |

---

## RF-Module

De CC1101 RF module op de add-on ontvangt en verstuurt de RF-signalen van Itho remotes. De add-on ondersteunt de meest verkochte Itho remotes. Zie [Ondersteunde afstandsbedieningen](#ondersteunde-afstandsbedieningen).

Alle functies in dit hoofdstuk hebben de CC1101 RF module nodig. De add-on vindt de module automatisch bij het opstarten. Het menu toont dan de pagina **RF devices**.

Op de pagina **RF devices** heeft elke remote een *Remote function*:

| Remote function | Wat de add-on doet |
|---|---|
| **Receive** | De add-on ontvangt de commando's van een fysieke remote en stuurt ze door naar de ventilatie-unit |
| **Monitor Only** | De add-on ontvangt de commando's en toont ze. De add-on bedient de unit niet. De remote blijft gekoppeld aan de unit |
| **Send** | De add-on is zelf een remote: een geëmuleerde RF-remote. De add-on stuurt commando's via RF naar de unit |

### Zet een fysieke remote over naar de add-on

Je kunt een fysieke remote overzetten van de ventilatie-unit naar de add-on. De add-on ontvangt dan de commando's van de remote en stuurt ze door naar de unit. De add-on en je domotica software weten dan altijd de juiste ventilatorsnelheid.

> **Let op:** dit kan niet bij de HRU ECO 250, HRU ECO 300, HRU 300V, HRU 375V en HRU 400. Laat bij deze units de fysieke remotes gekoppeld aan de unit. Je kunt ze volgen met de *Remote function* **Monitor Only**. Koppel de add-on als extra remote aan de unit, zie [De add-on als RF-remote](#de-add-on-als-rf-remote).

**Deel 1: ontkoppel de remote van de unit**

1. Haal de stekker van de ventilatie-unit uit het stopcontact.
2. Steek de stekker weer in het stopcontact.
3. Stuur binnen 2 minuten een leave-commando met de remote:
   - De meeste remotes: druk alle 4 knoppen tegelijk in.
   - Nieuwere remotes, zoals de RFT AUTO-N: druk 2 knoppen die schuin tegenover elkaar zitten 3 tot 8 seconden in.

Twijfel je? Lees dan de handleiding van je remote.

**Deel 2: koppel de remote aan de add-on**

1. Wacht tot de unit langer dan 2 minuten stroom heeft. Wacht je niet, dan koppelt de remote weer aan de unit.
2. Laad de web interface opnieuw in je browser en ga naar de pagina **RF devices**.
3. Klik op de knop bij *Learn/Leave mode*. De add-on staat nu in de learn/leave mode.
4. Stuur een join-commando met de remote. Bij de meeste remotes druk je 2 knoppen die schuin tegenover elkaar zitten tegelijk in. Werkt dit niet? Lees dan de handleiding van je remote.
5. Kijk in de tabel *RF remotes*. Het ID van je remote staat op de eerste vrije positie.

![RF Remotes setup screenshot](images/08-rf-remotes-setup-screenshot.png)

Verschijnt het ID na een paar pogingen niet? Dan ondersteunt de add-on deze remote mogelijk nog niet. Stuur een bericht via het [contactformulier](https://www.nrgwatch.nl/pages/contact) op de website.

### De add-on als RF-remote

De add-on kan zelf een RF-remote zijn. De add-on stuurt dan snelheidscommando's en timer-commando's via RF naar de ventilatie-unit, net als een fysieke remote.

Gebruik dit voor:

- Units zonder I2C-verbinding die de add-on kan gebruiken: HRU ECO 250, HRU ECO 300, HRU 300V, HRU 375V en HRU 400.
- Een sensor die de add-on nabootst, bijvoorbeeld een RFT CO2.

Voordat je een geëmuleerde RF-remote kunt gebruiken, moet je de remote één keer koppelen (join) aan de unit.

1. Ga naar de pagina **RF devices**.
2. Zet de *Remote function* van een remote op **Send** en kies het type remote.
3. Klik op **Update**.
4. Zet de ventilatie-unit in de join-modus. De tabel hieronder geeft de manier voor jouw unit.
5. Laad de pagina **RF devices** opnieuw in je browser en wacht tot de pagina weer zichtbaar is. Als de stroom van de unit af is geweest, start ook de add-on opnieuw op. Een join-commando dat je eerder geeft, komt niet aan.
6. Klik binnen 2 minuten op de blauwe knop **Join** van de remote.

| Unit | Zo zet je de unit in de join-modus |
|---|---|
| CVE-S ECO, CVE ECO 2, HRU ECO 150, HRU ECO 200, HRU ECO 350 | Haal de stekker uit het stopcontact, wacht 15 seconden en steek de stekker er weer in. |
| HRU ECO 250, HRU ECO 300 | Kies op het display van de unit de optie **LEARN** in het menu *Communicatie*. |
| HRU 300V, HRU 375V | Gebruik de Itho service-app (scherm *Koppelen van sensoren*). Of houd knop B op de unit ingedrukt tot de led langzaam blauw knippert. |
| HRU 400 | Gebruik de Itho service-app (scherm *Binding modus*). Of houd knop B op de unit 5 seconden ingedrukt tot de led langzaam blauw knippert. |

De unit accepteert daarna 2 minuten lang een join. De handleiding van je unit beschrijft de procedure in detail.

> **Let op:** de HRU ECO 250, HRU ECO 300, HRU 300V, HRU 375V en HRU 400 komen niet in de join-modus door de stekker eruit te halen.

Na de join kun je de add-on gebruiken als een fysieke remote.

### Typen RF-remotes

Op de pagina **RF devices** kies je welke remote de add-on nabootst. De add-on stuurt dan de commando's van die remote.

| Type | Opmerking |
|---|---|
| RFT CVE, RFT-N, RFT AUTO-N, RFT DF/QF, RFT RV, RFT PIR, RFT Spider | |
| RFT CO2 | Met dit type regel je de unit traploos, van 0 tot 100 %. Bij een CVE werkt dit mogelijk niet betrouwbaar, omdat de antennes van de add-on en de unit te dicht bij elkaar zitten. Gebruik bij een CVE PWM2I2C voor traploze regeling |
| RFT AUTO | Kan ook `away` sturen, alleen via de API <span class="fw-label">Vanaf firmware 3.3.1</span> |
| Orcon 15RF | Voor Orcon units. Koppelt met een handshake <span class="fw-label">Vanaf firmware 3.3.0</span> |
| Orcon CO2 | Voor Orcon units. Koppelt met een handshake. Stuurt away, low, medium, high, auto en timer 1 tot 3 <span class="fw-label">Vanaf firmware 3.3.0</span> |
| RF (old protocol), RF (old protocol, variant 2) | Voor oudere Itho units, zie [Oudere Itho units](#oudere-itho-units-oud-rf-protocol) <span class="fw-label">Vanaf firmware 3.3.0</span> |

### Wijzig het type van een remote

De ventilatie-unit onthoudt een gekoppelde remote op het ID en op het type.

Wijzig je het type van een remote en blijft het ID gelijk? Dan kan de unit de commando's van het nieuwe type negeren. De web interface vraagt om een bevestiging als je op **Update** klikt. Dit geldt voor remotes met de functie **Send** en voor virtual remotes.

Doe het zo:

1. Geef de remote een nieuw ID.
2. Kies het nieuwe type.
3. Klik op **Update**.
4. Koppel de remote opnieuw aan de unit.

### Oudere Itho units (oud RF-protocol)

<span class="fw-label">Vanaf firmware 3.3.0</span>

Oudere Itho units kennen alleen het oude Itho RF-protocol. Ze reageren niet op de gewone geëmuleerde RF-remotes. Deze functie is getest op een oude CVE ECO 2.

Gebruik voor deze units een remote van het type **RF (old protocol)**:

1. Ga naar de pagina **RF devices**.
2. Zet de *Remote function* van een remote op **Send**.
3. Kies het type **RF (old protocol)** en klik op **Update**.
4. Haal de stekker van de ventilatie-unit uit het stopcontact.
5. Steek de stekker weer in het stopcontact.
6. Laad de web interface opnieuw in je browser en wacht tot de pagina weer zichtbaar is. Als de stroom van de unit af is geweest, start ook de add-on opnieuw op. Een join-commando dat je eerder geeft, komt niet aan.
7. Klik binnen 2 minuten op de blauwe knop **Join** van de remote.

Beperkingen van dit type:

- Het type kan alleen low, medium, high, timer 1, timer 2, timer 3, join en leave sturen.
- De unit stuurt niets terug. De add-on toont dus geen status voor deze unit.
- Het type is niet beschikbaar voor virtual remotes.

Sommige oude remotes gebruiken andere commandocodes. Reageert de unit na een join wel op de eigen remote, maar niet op de add-on? Probeer dan het type **RF (old protocol, variant 2)**. De join-procedure is dezelfde.

Reageert de unit helemaal niet? Zie dan [Neem het oude RF-protocol op](#neem-het-oude-rf-protocol-op).

### Bekijk de RF-commando's (debug)

De web interface kan de RF-commando's tonen die de add-on ontvangt. Ga naar de pagina **Syslog** en kies een niveau bij *RF Debug log level*:

| Niveau | Wat je ziet |
|---|---|
| **Level 0** | Niets. De debug optie staat uit |
| **Level 1** | Alle Itho remote-commando's die de add-on herkent, met het ID van de remote |
| **Level 2** | Alle RF-pakketten van een remote die op de add-on is ingesteld. Zie <https://github.com/arjenhiemstra/ithowifi/tree/master/remotes> voor het gebruik hiervan |
| **Level 3** | Alle RF-pakketten die de add-on verwerkt. Veel van deze pakketten komen niet van Itho apparaten |

Het RF-log verschijnt op de pagina **Syslog** nadat de add-on het eerste RF-commando heeft ontvangen. Heeft MQTT verbinding? Dan stuurt de add-on de regels ook naar het topic `<base topic>/debug/rf`. Zie [De API gebruiken](#de-api-gebruiken-webapi-en-mqtt).

Elke regel van een ontvangen RF-pakket toont drie waarden:

- `rssi`: de signaalsterkte in dBm.
- `lqi`: de linkkwaliteit.
- `foff`: de frequentie-afwijking.

Zolang het RF-log aan staat, verschijnt elke minuut een regel `RFS:`. Deze regel geeft de ontvangsttellers sinds de laatste herstart.

De instelling *RF status in syslog (flash)* schrijft de regel `RFS:` ook naar het systeemlog. Deze instelling staat standaard uit.

> **Let op:** zet *RF status in syslog (flash)* alleen korte tijd aan. Een regel per minuut belast het flashgeheugen.

![RF debug log screenshot](images/09-rf-debug-log-screenshot.png)

### Neem het oude RF-protocol op

<span class="fw-label">Vanaf firmware 3.3.0</span>

Gebruik dit als een oudere Itho unit niet reageert op een remote van het type RF (old protocol). Op de pagina **Syslog** zie je bij *Old Itho RF protocol capture* wat de add-on ontvangt.

| Optie | Wat de optie doet |
|---|---|
| **Receive** | De add-on luistert alleen naar het oude protocol. De gewone RF-ontvangst staat in die tijd uit. Na 30 minuten gaat de add-on automatisch terug naar de gewone RF-ontvangst |
| **Receive (loose)** | Gebruik dit als **Receive** niets toont terwijl je een knop op een remote indrukt |
| **Signal scan (20 s)** | Logt 20 seconden lang elke RF-burst, van alle protocollen |
| **Off** | Stopt de opname en gaat terug naar de gewone RF-ontvangst |

Elk frame dat de add-on ontvangt, verschijnt als een regel `RF1 rx`, met de gedecodeerde inhoud en de ruwe bytes. Elk frame dat een remote van het type RF (old protocol) verstuurt, verschijnt als een regel `RF1 tx`.

Deze regels gaan naar het RF-log en naar het systeemlog. Heeft MQTT verbinding? Dan gaan ze ook naar `<base topic>/debug/rf`.

### RF kWh-meters

<span class="fw-label">Vanaf firmware 3.4.0</span>

De add-on kan kWh-meters uitlezen die via RF antwoorden. Voorbeelden zijn de meters in Klimaatgarant-installaties.

**Zet het aan**

1. Ga naar de pagina **System settings**.
2. Zet bij *RF kWh meters* de instelling *kWh meter polling* aan. De instelling staat standaard uit.
3. Sla de instellingen op. Het menu toont nu de pagina **kWh meters**.

**Voeg een meter toe**

1. Ga naar de pagina **kWh meters**.
2. Typ het ID dat op de meter staat. Het ID heeft zes hex-tekens, bijvoorbeeld `77FC4D`.
3. Geef de meter een naam.
4. Klik op **Save**.

Je kunt maximaal 8 meters toevoegen.

De pagina toont ook meters die de add-on via RF ontvangt en die niet in je lijst staan. Daar horen ook de meters van je buren bij. Klik op **Add** om zo'n meter in je lijst te zetten.

**Stel het interval in**

*Poll interval* is de tijd tussen twee verzoeken aan elke meter. Het bereik is 10 tot 3600 seconden. De standaardwaarde is 60 seconden.

**Lees de tellers uit**

- API: `GET /api/v2/kwhmeters`.
- MQTT: `<base topic>/kwhmeter/<id>`, één retained topic per meter.
- Home Assistant integratie: energiesensoren met de naam van de meter, één per teller die niet nul is.

---

## Firmware bijwerken

De firmware van de add-on werk je eenvoudig bij via de web interface.

1. Open de web interface en ga naar het menu **Update**.
2. De pagina toont de firmwareversies uit de GitHub releases. Standaard zie je de stabiele versies; vink *Show beta firmware version(s)* aan om ook de testversies te zien (nieuwste functies, kan nog fouten bevatten). Kies een versie bij *Firmware version*; de link naar de release notes verschijnt ernaast.
3. Klik op de knop **Install** (alleen zichtbaar als de gekozen versie afwijkt van de geïnstalleerde).
4. De add-on haalt de gekozen firmware automatisch op van GitHub en installeert deze. Volg de voortgang op de pagina; zodra de update klaar is, herstart de add-on automatisch.

Bij een normale update blijven je instellingen behouden. Alleen een factory reset wist de configuratie (zie [Module resetten](#module-resetten)).

**Voortgang in Home Assistant.** Beide Home Assistant-integraties, de REST- en de MQTT-variant, tonen de add-on als *update entity*; tijdens een update wordt de voortgang als voortgangsbalk getoond.

**Zelf een firmwarebestand uploaden.** Lukt het automatisch ophalen niet (bijvoorbeeld zonder internetverbinding), dan kun je op de Update-pagina ook handmatig een `.bin`-firmwarebestand uploaden. Datzelfde kan via de nood-firmware na een failsafe boot (zie [Module resetten](#module-resetten)).

---

## Module resetten

### Fail safe boot / module factory reset

Mocht het onverhoopt voorkomen dat de module door een verkeerde configuratie niet meer bereikbaar is, dan is het mogelijk om de module te booten in fail safe mode. Hierbij wordt het bestandssysteem met configuratie bestanden geformatteerd, en start de module een vereenvoudigde web interface waarmee het mogelijk is om een nieuwe firmware te flashen.

De procedure voor deze reset is als volgt:

1. reset knop indrukken
2. wachten totdat de WiFi status led snel gaat knipperen (2x per sec)
3. druk vervolgens binnen 2 sec op de "Fail save" (sommige revisies "default") knop
4. Kort hierna zal het wifi ledje 1x per seconde gaan knipperen
5. Als je geen nieuwe firmware wilt flashen, sla dan deze stop over.
   De add-on heeft nu een access point gestart met een vereenvoudige "nood" firmware. Hiermee kan alleen een nieuwe firmware geflashed worden. De webpagina is te bereiken op het volgende adres: <http://192.168.4.1/update>
   Het uploaden van een nieuwe firmware kan een minuut duren, wacht rustig af totdat de pagina refreshed en het resultaat laat zien.
6. reset knop indrukken

hierna zijn alle instellingen gewist en zal de add-on in factory default mode starten.

Er is ook een youtube filmpje beschikbaar die deze procedure laat zien:
<https://youtu.be/3sWclzq73n4>

Deze methode is alleen beschikbaar als er gebruik wordt gemaakt van een 'officiële' firmware of, een firmware die hierop gebaseerd is.

**Hardware revisies t/m 2.5** (zie achterkant add-on):

Om deze mode te activeren voor de hardware revisies t/m versie 2.5 moet een andere procedure gevolgd worden:

Verbind de twee metalen vlakjes waarbij 'failsafe' staat op de print met elkaar. Dit gaat het makkelijkst met een soldeerbout en een beetje soldeer of door de vlakjes met bijvoorbeeld een schroevendraaier met elkaar te verbinden.

Bij het aanzetten van de Itho met de add-on geinstalleerd zal de add-on de fail save procedure uitvoeren en alle instellingen verwijderen. Ook kan eventueel een nieuwe firmware geladen worden zoals eerder beschreven.

Verwijder na deze procedure de eventueel aanwezige soldeerverbinding, en neem de module weer in gebruik zoals beschreven in deze handleiding.

---

## Hmmm, maar…. Waar vind ik verdere informatie?

Er staat ontzettend veel nuttige informatie op de wiki:
<https://github.com/arjenhiemstra/ithowifi/wiki>
Deze is voor gebruikers en door gebruikers. Voel je vrij om hier ook aanpassingen te doen.

Op tweakers.net, loopt een draadje op het forum over deze add-on.
Hier staat ook meer informatie over het gebruik van deze add-on, in combinatie met bv. Home Assistant, Domoticz andere systemen.

Verder kun je daar terecht voor vragen.
De link is: <https://gathering.tweakers.net/forum/list_messages/1976492/0>

Voor verdere vragen, feedback en code aanpassingen kun je contact opnemen via <info@nrgwatch.nl> of <https://www.github.com/arjenhiemstra/ithowifi>.

---

## Hardware revisies

Afbeeldingen kunnen iets afwijken met het product dat u ontvangen heeft, de werking is echter gelijk.

**Hardware revisie 1:**

![Hardware revisie 1: Status LED, Wifi led, Connectie itho print](images/10-hwrev1-led-locations.png)

**Hardware revisie 2 (nieuwe revisies met fail safe knop):**

![Hardware revisie 2 met fail safe knop](images/11-hwrev2-new-failsafe-button.jpg)

**Hardware revisie 2 (oude revisies met failsafe soldeer optie):**

![Hardware revisie 2 met failsafe soldeer optie](images/12-hwrev2-old-failsafe-solder.png)

---

## Installatievoorbeeld

Installatie header voor de add-on in de rode cirkel.
Afhankelijk van de productiedatum van de Itho box, kan de print er iets anders uit zien.

![Itho basisprint met installatie header rood omcirkeld](images/13-itho-basisprint-install-header.jpg)

Add-on correct geïnstalleerd:

![Add-on correct geïnstalleerd op basisprint](images/14-addon-installed-on-basisprint.jpg)

---

## Node-RED automatiseringsvoorbeeld

Hieronder treft u een Node-red voorbeeld aan:

```json
[{"id":"78e45008.cda2f","type":"mqtt out","z":"79360772.4553e8","name":"itho","topic":"itho/cmd","qos":"0","retain":"true","broker":"b4eed736.102278","x":430,"y":1000,"wires":[]},{"id":"98cc2161.c3896","type":"inject","z":"79360772.4553e8","name":"itho level 127","topic":"","payload":"127","payloadType":"str","repeat":"","crontab":"","once":false,"onceDelay":0.1,"x":170,"y":1000,"wires":[["78e45008.cda2f"]]},{"id":"5a4ffa98.c88454","type":"inject","z":"79360772.4553e8","name":"itho level 254","topic":"","payload":"254","payloadType":"str","repeat":"","crontab":"","once":false,"onceDelay":0.1,"x":170,"y":1060,"wires":[["78e45008.cda2f"]]},{"id":"1e824b95.a04104","type":"inject","z":"79360772.4553e8","name":"itho level 0","topic":"","payload":"0","payloadType":"str","repeat":"","crontab":"","once":false,"onceDelay":0.1,"x":160,"y":940,"wires":[["78e45008.cda2f"]]},{"id":"b4eed736.102278","type":"mqtt-broker","z":"","name":"MQTT Server","broker":"192.168.1.2","port":"1883","clientid":"","usetls":false,"compatmode":false,"keepalive":"60","cleansession":true,"birthTopic":"","birthQos":"0","birthPayload":"","closeTopic":"","closeQos":"0","closePayload":"","willTopic":"","willQos":"0","willPayload":""}]
```

---

## Ondersteunde afstandsbedieningen

Itho afstandsbedieningen die werkend zijn getest:

![Overzicht RFT-zenders Itho Daalderop](images/15-appendix-d-rft-overview.png)
