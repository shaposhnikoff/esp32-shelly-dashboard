# ESP32 Shelly Dashboard

External 5" 1024 × 600 ESP32 display for a three-phase Shelly energy meter.
It shows voltage, current and power for each phase, plus total power.

![Firmware UI rendered on the host](docs/firmware-render.png)

<sub>The real LVGL UI rendered on a computer with one actual meter reading. Not a photo of the board.</sub>

**Status:** the firmware compiles for ESP32-S3 and its host tests pass. It has not been run on the board yet.

## Hardware

- Waveshare ESP32-S3-Touch-LCD-5 with the 1024 × 600 panel (16 MB flash, 8 MB PSRAM). Display code comes from [esp32-weather-clock](https://github.com/shaposhnikoff/esp32-weather-clock).
- Shelly Pro 3EM in three-phase mode, or the older Shelly 3EM. Both devices must reach each other over the local network.
- The Shelly password must be off: the firmware does not support authentication.

## Flash from the browser

Open <https://shaposhnikoff.github.io/esp32-shelly-dashboard/> in Chrome or Edge on a computer, connect the board over USB, enter the Wi-Fi and meter settings and press the button. Nothing needs to be installed.

The settings go from the page straight to the board, into a separate `config` partition. They are not sent anywhere, and the published firmware contains no passwords. Anyone with physical access to the board can read them from its flash.

The page is built by GitHub Actions on every push to `main`. It is published only after Pages is turned on once: **Settings → Pages → Source: GitHub Actions**. Every build also has a `web-flasher` artifact with the same page. To run it locally, unpack it and serve the folder on `localhost`; browsers do not allow USB access from a file.

To build the page yourself, run `make web` and `make web-serve` (needs Node.js 22).

## Build and flash from the command line

Needs [uv](https://docs.astral.sh/uv/) and a USB cable.

```sh
cp dashboard.config.example.toml dashboard.config.toml   # then set Wi-Fi name and password
make validate
make build
make ports
make deploy PORT=/dev/cu.usbmodem...
make check-device PORT=/dev/cu.usbmodem...               # waits for NTP and a meter reading
```

Here all settings are in `dashboard.config.toml` and are compiled into the image; the `config` partition is ignored. The file, the generated header and the firmware binaries contain the Wi-Fi password and are ignored by git.

| Setting | Default | Meaning |
|---|---|---|
| `shelly.host` | `192.168.10.69` | Meter address |
| `shelly.model` | `pro3em` | `pro3em` or `3em` |
| `shelly.poll_seconds` | 2 | Time between requests |
| `shelly.stale_after_seconds` | 10 | Older readings become dashes |
| `mains.breaker_amps` | 25 | Sets the end of the scale: 3 × amps × 230 V |
| `mains.voltage_min`, `voltage_max` | 207, 253 | Outside this range the phase is highlighted |
| `display.night_start`, `night_end` | 22:00, 07:00 | Night theme, local time |
| `display.brightness_day`, `brightness_night` | 80, 20 | Percent |

## Tests

```sh
make test      # config rules, flashing page settings, Shelly replies, warnings, Wi-Fi and NTP recovery
make lint
make preview   # renders the real UI to .pio/preview/frames
```

Run `make build` once first: it downloads the LVGL and cJSON sources that the native tests use. The tests also need Node.js 22.

## Design

| Day | Night |
|---|---|
| ![Day theme](design/png/day-normal.png) | ![Night theme](design/png/night-normal.png) |
| ![Day, voltage out of range](design/png/day-voltage.png) | ![Night, voltage out of range](design/png/night-voltage.png) |
| ![Day, no connection](design/png/day-offline.png) | ![Night, no connection](design/png/night-offline.png) |

## Files

- `src/`: firmware (ESP-IDF 5.5, LVGL 8.3.11)
- `web/`: the flashing page
- `tools/`: configuration, build, fonts and host preview
- `design/png/`: 1024 × 600 reference renders
- `design/html/`: the same screens as standalone pages; open in a browser (fonts load from Google Fonts)
- `design/themes.json`: colors of both themes

## Themes

| Role | Day | Night |
|---|---|---|
| Background | `#0B0B0C` | `#080101` |
| Main text | `#ECE8E0` | `#F0483A` |
| Phase names, scale labels | `#8A8883` | `#C03A2F` |
| Dividers | `#33322F` | `#3A100C` |
| Unlit scale ticks | `#3A3936` | `#451410` |
| Units, lit ticks, alerts | `#FF6A2E` | `#FF8A78` |

The night theme runs from 22:00 to 07:00 by default. Until the first time sync the day theme is shown.

## Behavior

- **Normal:** the header reads "ОБЩАЯ МОЩНОСТЬ".
- **Voltage out of range** (below 207 V or above 253 V, i.e. 230 V ± 10 %): the header names the phase, and its voltage gets an accent background with text in the background color. The warning ends only 2 V inside the range, so it does not flicker at the limit. With several phases the header reads "НАПРЯЖЕНИЕ L1, L3".
- **Large values:** from 10 000 W, and for exports of 1000 W or more, power is shown in kW.
- **No settings on the board** (web build only): the header reads "НУЖНА НАСТРОЙКА".
- **No connection to the Shelly or Wi-Fi:** the header says which one, and every value becomes dashes. Old readings are never left on screen.
- **Scale:** 35 ticks, 0 to 17.25 kW, assuming 3 × 25 A at 230 V. Set `mains.breaker_amps` to the actual main breaker.

## Layout

Positions are text boxes in px from the top-left corner. Phase rows repeat every 174 px.

| Element | x | y | Font |
|---|---|---|---|
| Header | 56 | 44 | Roboto Condensed 700, 30 px |
| Total power | 50 | 144 | Barlow Condensed 300, 244 px |
| Total unit | 56 | 364 | Roboto Condensed 300, 64 px |
| Scale labels | 56 to 480 | 528 | Roboto Condensed 700, 22 px |
| L1 name | 528 | 60 | Roboto Condensed 700, 26 px |
| L1 power | 528 | 94 | Barlow Condensed 300, 128 px |
| L1 voltage, right edge 968 | 806 | 75 | Roboto Condensed 700, 46 px (unit 300) |
| L1 current, right edge 968 | 829 | 137 | Roboto Condensed 700, 46 px (unit 300) |

## Data source

For a Shelly Pro 3EM in three-phase mode, `GET /rpc/EM.GetStatus?id=0` returns every value needed:

| Screen | L1 | L2 | L3 |
|---|---|---|---|
| Voltage, V | `a_voltage` | `b_voltage` | `c_voltage` |
| Current, A | `a_current` | `b_current` | `c_current` |
| Power, W | `a_act_power` | `b_act_power` | `c_act_power` |

Total power is `total_act_power`. A `null` field is shown as dashes, and power can be negative.
The older Shelly 3EM is read from `/status`.
See the [Shelly EM documentation](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/EM).
