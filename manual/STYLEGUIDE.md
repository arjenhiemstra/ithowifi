# Style guide for the manual

This guide is for everyone who writes or changes the user manual (`manual.md` and `handleiding.md`).

The goal: a user with no technical background can follow the manual the first time, also when English or Dutch is not their first language.

The rules come from Simplified Technical English (ASD-STE100) and from the Dutch language level B1. We use the writing rules of these standards. We do not use the STE dictionary.

## The rules in short

1. One sentence gives one fact or one instruction.
2. Keep sentences short: 20 words at most in a step, 25 words at most in a description.
3. Write in the active voice. Say who or what does the action.
4. Start a step with the verb: "Push the add-on onto the interface."
5. Use one word for one thing, everywhere. See the term list below.
6. Use common words. If a technical word is necessary, explain it the first time.

## Sentences

- Write "The add-on starts an access point", not "An access point will be started".
- Use the present tense. Do not use "will", "would" or "should" for normal behaviour.
- Speak to the reader directly: "you" in English, "je" in Dutch. Do not use "u".
- Do not put a rule or a condition in brackets. Give it its own sentence.
- Do not use "this can be done by" or "it is possible to". Give the instruction.
- Write a condition before the action: "If the menu does not show RF Devices, go to System settings."
- Do not use a dash to join two sentences. Write two sentences.
- Do not use words that add no fact: "simply", "just", "easily", "of course", "please".

## Procedures

- Use a numbered list for actions that the user does in sequence.
- One action in each step. A second sentence can give the result: "Remove the cover. You now see the housing of the main board."
- Give a long procedure a few blocks, each with a heading that names the task: "Open the unit", "Place the add-on".
- Say what the user needs before the first step: parts, tools, conditions.
- Say what the user sees when a step is correct, for example which LED is on.
- End a procedure with the result and the next chapter: "The add-on is now installed. Continue with ...".
- If two models need a different action, give each model its own line in the step.

## Warnings and notes

Put a warning before the step that it applies to. Use these four labels and no others:

| English | Dutch | Use for |
|---|---|---|
| **Warning** | **Waarschuwing** | Risk of injury, for example mains voltage |
| **Caution** | **Let op** | Risk of damage to the product, or a setting that breaks something |
| **Note** | **Let op** | Information the user needs to prevent a problem |
| **Tip** | **Tip** | Advice that is useful but not necessary |

Start the warning with the instruction. Then give the reason if it is not obvious.

### Version labels

A function that needs a certain firmware version gets a version label. Write it as `<span class="fw-label">From firmware 3.4.0</span>` in English and `<span class="fw-label">Vanaf firmware 3.4.0</span>` in Dutch.

- A whole section: put the label on its own line directly below the heading.
- One paragraph or list item: put the label at the start.
- A table row or a step: put the label at the end.

Use the version of the first stable release that has the function, also while that version is still in beta. Take the version from the release notes, not from memory. Do not write the version in the sentence itself.

## Structure

- A heading for a task starts with a verb: "Choose the sensors". A heading for a subject is a noun: "Settings".
- A paragraph has six sentences at most.
- Use a bullet list for three or more items of the same type.
- Use a table for settings (name, meaning, default, range) and for "what you see / what it means".
- Give an example with real numbers when a rule has a calculation.
- Do not explain the same thing in two places. Link to the place where it is explained.

## Names and formatting

- Names of pages and buttons: bold, spelled as in the web interface. **System settings**, **Resume CO2 control now**.
- Names of settings and of states: italic, spelled as in the web interface. *Manual command holds*, *waiting*.
- The web interface is in English only. Do not translate names of pages, buttons, settings and states in the Dutch manual.
- API paths, MQTT payloads and values that the user types: code format.
- Numbers: write digits for values and settings (30 minutes, 800 ppm). Put a space between the number and the unit (25 cm, 20 %).
- Write "wifi" in lower case.

## Term list

Use the term in the first column. Do not use the words in the last column.

| English | Dutch | Not |
|---|---|---|
| add-on | add-on | module, board, print (for the product as a whole) |
| ventilation unit, unit | ventilatie-unit, unit | device, box, system, Itho (as a noun for the unit) |
| main board | basisprint | motherboard, PCB of the Itho, hoofdprint |
| cover | deksel | lid, cap (the cap is the black part over the main board) |
| housing (of the main board) | kastje (van de basisprint) | box, case |
| 2×4 pin interface | 2×4 pin interface | header, connector |
| PCB spacer | PCB-afstandshouder | standoff, pillar |
| enclosure (of the non-CVE add-on) | behuizing | case, box |
| network cable | netwerkkabel | patch cable, UTP cable, LAN cable |
| web interface | web interface | web UI, GUI, website |
| page (of the web interface) | pagina | screen, tab, menu (the menu is the list of pages) |
| setting | instelling | option, parameter, config |
| remote | remote | remote control, afstandsbediening |
| virtual remote | virtual remote | emulated remote, software remote |
| RF remote | RF-remote | wireless remote |
| join | koppelen (join) | pair, bind, learn |
| leave | ontkoppelen (leave) | unpair, unbind |
| fan speed | ventilatorsnelheid | fan level, speed level |
| ventilation level (in %) | ventilatieniveau | fan percentage |
| reading (of a sensor) | meting | measurement value, sample |
| state (of a control) | status | mode |
| restart | herstarten | reboot, power cycle |
| home automation software | domotica software | smart home system, home automation platform |
| wifi | wifi | WiFi, Wi-Fi, WLAN |
| access point | access point | hotspot, AP |
| LED | led | light, lamp |

"Join" is the word on the remotes and in the web interface. Use "join" for the action and say "pair (join)" the first time in a chapter.

Add a term to this list when a new subject needs one. Do not add a second word for a thing that is already in the list.

## Two languages

- `handleiding.md` and `manual.md` have the same chapters, the same headings, the same lists and the same tables, in the same sequence.
- Write the Dutch text at language level B1: short sentences, common words, no formal or old words such as "indien", "tevens", "middels", "realiseren", "dient te".
- A question followed by the answer is good Dutch for a condition: "Is jouw unit anders? Lees dan de handleiding van de fabrikant."
- Translate the meaning, not the words. Each language must read as if it was written in that language.

## Example

Before:

> To reach the Itho's main board, remove the cover of the unit. This can be done by releasing the clips on the top and bottom with a flat screwdriver. You now see the housing that contains the main board; it is easily reached by opening the little door, or in case of a black cap it can be removed by combining some sideways pressure with an upward pulling motion.

After:

> 3. Find the protruding notches at the top and the bottom of the unit. They hold the cover.
> 4. Push the flat screwdriver between the cover and a notch. Pry the cover loose from the notch.
> 5. Do this for each notch.
> 6. Remove the cover. You now see the housing of the main board.
> 7. Open the housing:
>    - Housing with a small door: put the flat screwdriver in the middle of the door and open the door.
>    - Housing with a black cap: hold the cap at both ends. Push the ends sideways and pull the cap up at the same time.

## Check before you commit

- Can each step be done without reading the step again?
- Does each sentence have one fact?
- Is each name the same as in the web interface and in the term list?
- Are the Dutch and the English text the same in structure and in content?
- Is each fact checked in the firmware or on a real unit?
- Is the HTML regenerated with `manual/build/build.mjs`?
