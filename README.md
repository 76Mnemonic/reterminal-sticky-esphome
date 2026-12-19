# reTerminal Sticky – ESPHome remote for Home Assistant

**English** | [Polski](README.pl.md)

Custom [ESPHome](https://esphome.io) firmware for the **Seeed reTerminal Sticky**
(ESP32-S3, 3.97" 800×480 touch e-paper, 3 buttons, microphone, buzzer, 750 mAh battery).
It turns the device into a battery-powered Home Assistant remote: a home dashboard, light and
device control, a voice assistant, to-do lists, camera snapshots, games and small tools.

> The UI language is **Polish**. This is a working example from a real home, not a plug-and-play
> product. Expect to spend an evening adapting entity IDs, areas and labels to your setup.

| Home | Remote (zones) | Actions | Sensors |
|---|---|---|---|
| ![Home](images/03_home.jpg) | ![Remote](images/02_pilot.jpg) | ![Actions](images/07_actions.jpg) | ![Sensors](images/09_sensors.jpg) |

| Assistant | Extras | Minesweeper | Battleship |
|---|---|---|---|
| ![Assistant](images/04_assistant.jpg) | ![Extras](images/08_extras.jpg) | ![Minesweeper](images/06_minesweeper.jpg) | ![Battleship](images/05_battleship.jpg) |

## Features

- **Home screen:** clock, weather, waste collection, open windows, lights on, problems and the next calendar event.
- **Remote:** zones (HA floors) → rooms (HA areas) → tiles. Tiles come from entities with the HA label `sticky`.
  Lights (long press = brightness popup), switches, covers, thermostats (TRVs), humidifiers and vacuums are supported.
- **Actions:** buttons and scripts with the label `sticky_akcje`, with a two-tap confirmation (or one tap if you choose so).
- **Sensors:** temperature, humidity, openings, motion, safety, low batteries, heating.
- **Assistant:** push-to-talk through an Assist pipeline, with the answer on a chosen speaker.
  The same screen also has voice reminders and an intercom.
- **Lists:** HA to-do lists with the label `sticky_listy`. You can tick items and remove ticked ones.
- **Doorbell and cameras:** snapshots rendered on e-paper (Floyd–Steinberg dithering).
- **Notifications** pushed from HA, and a **morning summary**.
- **System:** UPS, internet, HA updates, backups.
- **Extras:** calculator, stopwatch/timer, calendar, weather, radio (plays on a chosen speaker).
- **Games:** Minesweeper, Battleship, Chess (small negamax engine), Sudoku, Reversi, 2048.
- **Battery:** deep sleep after 2 min without touch, wake-up by button or every 30 min, partial e-paper refresh,
  charge limit.

## Repository layout

```text
esphome/sticky.yaml                 ESPHome device config (screens, touch, voice, sleep)
esphome/sticky/*.h                  C++ helpers: games, extras, radio, deep sleep
esphome/sticky/*.svg                extra icons (zones without a good MDI icon)
esphome/secrets.yaml.example        secrets you need to provide
homeassistant/packages/sticky.yaml  HA package: template sensors that feed the screens
images/                             photos
```

## How it works

The firmware does not hard-code your devices. The HA package builds template sensors
(`sensor.sticky_pilot`, `sensor.sticky_dom`, `sensor.sticky_listy`, `sensor.sticky_kalendarz`,
`sensor.sticky_pogoda`, `sensor.sticky_dzwonek`, `sensor.sticky_kamery`, `sensor.sticky_powiadomienie`,
`sensor.sticky_system`, …). Their attributes hold compact JSON prefixed with `#`. Without the prefix, HA would
parse the JSON into a dict and ESPHome would receive a Python repr. The device reads these attributes through
the ESPHome API and draws the screens itself. Actions go back as HA actions or events (`esphome.sticky_*`).

## Quick start

1. **HA package:** copy `homeassistant/packages/sticky.yaml` into your packages folder
   (`homeassistant: packages: !include_dir_named packages` in `configuration.yaml`).
   Check the configuration and restart HA once (later a template reload is enough).
2. **Labels:** create the labels below in HA and assign them to entities:
   - `sticky`: tiles on the remote,
   - `sticky_akcje`: Actions screen,
   - `sticky_listy`: to-do lists on the device,
   - `sticky_pulpit`: favourites on the home screen,
   - `oswietlenie`: lights counted as "on" on the home screen,
   - `bez_kontroli`: entities skipped by the problem checks.
3. **Adapt the package:** every entity ID in it is an example. See the how-tos below.
4. **Firmware:** copy `esphome/` to your ESPHome config folder, create `secrets.yaml` from
   `secrets.yaml.example` and set `ha_url` in `substitutions` to your HA address.
5. **Flash:** the first time over USB (the device shows up as a CH343 serial port, e.g. via
   [web.esphome.io](https://web.esphome.io)), later over OTA from the ESPHome Device Builder.
6. **Allow actions:** in HA go to **Settings → Devices & services → ESPHome → Sticky → Configure** and enable
   *Allow the device to perform Home Assistant actions*. Without it, tiles do nothing.

Tested with ESPHome 2026.12 and Home Assistant 2026.12.

## How-to

### Put a device on the remote

Add the label `sticky` to the entity. The tile appears in the zone of the entity's **floor**, in the room of its
**area**. Entities without an area are not shown. If a floor has only one room, the room level is skipped.

### Give a tile a shorter name

Long names do not fit. In the package, find `krotkie` (short names) and add `'entity_id': 'Short name'`.
Entities not on the list use their HA name.

### Change the order and icons of zones and rooms

- `kolejnosc`: order of zones (HA floor IDs, plus areas shown as separate zones, such as a garden shed or a terrace).
- `ikony_pom`: area ID → MDI icon name (without `mdi:`).
- Extra zone icons (`domek`, `taras`, `strych`, …) are SVG files in `esphome/sticky/`, mapped in `sticky.yaml`
  (search for `ik_domek`).

### Add a button to the Actions screen

Create an `input_button` or a script and give it the label `sticky_akcje`. The `akcje` dictionary in the package sets
the order, a short name and an icon. Actions listed in `jedno` need one tap, all others need two.

### Speakers (assistant, intercom, radio)

The speakers are named Biuro, Przedpokój and Salon (office, hall, living room). Search for `media_player.biuro`
in `esphome/sticky.yaml` and `esphome/sticky/radio.h` and replace the three entity IDs and names with yours.
The package also has `sensor.sticky_glosniki`. Keep the lists in the same order.

### Radio stations

`esphome/sticky/radio.h`: the `RD_STACJE` table holds the name, stream URL and content type.
HLS streams need `application/vnd.apple.mpegurl`.

### Cameras and doorbell

- `sensor.sticky_kamery`: the list `[name, icon, camera entity]`. Add your cameras there and in the trigger list above it.
- `sensor.sticky_dzwonek`: two examples, an Eufy doorbell (`image.doorbell_last_event_image`) and a camera-based
  doorbell (`camera.dzwonek_drzwi`). Remove the one you do not have.

### System screen (UPS, internet)

The section uses `sensor.ups_*` (NUT integration) and `sensor.router_*` (WAN sensors from a router integration).
Rename them or delete the parts you do not have.

### Flash over OTA when the device sleeps

A sleeping device does not answer OTA ("No route to host"). Turn on `input_boolean.sticky_nie_usypiaj`
(create it as a helper), wake the device with a button and install again. Turn it off afterwards.

## FAQ

**Is it plug and play?**
No. The package was written for one specific home. The structure (labels, floors, areas) works anywhere,
but the example entity IDs have to be replaced.

**A screen is empty or shows "—".**
Usually an entity from the package does not exist in your HA. Open **Developer tools → Template**, paste the
attribute template of that sensor and see what is missing. Remove the part you do not need.

**What else does the firmware expect from HA (not included in this repo)?**
`select.sticky_asystent` (created by ESPHome) with an Assist pipeline named `Interkom`, `script.sticky_interkom`,
`input_text.sticky_przypomnienie_glosnik`, `input_boolean.sticky_nie_usypiaj`, `todo.przypomnienia`,
`tts.piper` (Piper add-on), and author-specific helpers used on the home screen
(`sensor.historia_zdarzen`, `sensor.dashboard_problemy`, `sensor.dom_okna_otwarte`, `sensor.dom_swiatla_wlaczone`,
`input_boolean.monitoruj_dom`). Voice list creation and list deletion were done in Node-RED, so they are not here
either. Without these, the related features do nothing, but the rest works.

**Open windows are not counted.**
The list searches `binary_sensor` entities whose ID contains `czujnik_otwarcia`. Adjust the filter in
`sensor.sticky_dom`. Entities starting with `00_` (outbuildings) are skipped on purpose.

**A new icon does not show up.**
The device draws icons from MDI fonts built into the firmware, and only the glyphs listed in `sticky.yaml` are included
(search for `materialdesignicons`). Add the icon's code point to the glyph list of the right font and rebuild.

**Can I change the language?**
All texts are in Polish, directly in `sticky.yaml` and the package. There is no translation layer.

**Battery life?**
About 14–16 h without sleep. With deep sleep (2 min without touch, wake-up every 30 min) it lasts days.
The BQ27220 current reading is about 10× too high, but the percentage is reliable.

**The build fails or takes forever.**
The first build with the camera components (`http_request`, `online_image`) is a full build (~1450 files).
IRAM usage is close to 100%. Adding big components may not fit.

## Hardware notes

ESP32-S3R8, SSD1677 e-paper (portrait, `rotation: 90`, touch coordinates converted in a lambda), GT911 touch
(0x5D, GPIO2/3), SHT40 (0x44), PCF8563 RTC (0x51), BQ27220 fuel gauge (0x55, read in a lambda), PDM microphone
(`channel: left`, `correct_dc_offset: true`), buzzer GPIO48, buttons UP=GPIO5 / DOWN=GPIO6 / OK=GPIO4.
**PWR_HOLD GPIO45 and PWR_LOCK GPIO46 must be driven HIGH**, or the device powers off.
The hardware base comes from the Seeed Playground ESPHome generator (`model: seeed-reterminal-sticky`).

## License

MIT, see [LICENSE](LICENSE). Material Design Icons and the Inter font are downloaded at build time under their own
licenses.
