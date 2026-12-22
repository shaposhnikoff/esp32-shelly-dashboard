# ESP32 Shelly Dashboard

External 5" 1024 × 600 ESP32 display for a three-phase Shelly energy meter.
It shows voltage, current and power for each phase, plus total power.

**Status:** screen design only, no firmware yet. All numbers in the mockups are sample data.

| Day | Night |
|---|---|
| ![Day theme](design/png/day-normal.png) | ![Night theme](design/png/night-normal.png) |
| ![Day, voltage out of range](design/png/day-voltage.png) | ![Night, voltage out of range](design/png/night-voltage.png) |
| ![Day, no connection](design/png/day-offline.png) | ![Night, no connection](design/png/night-offline.png) |

## Files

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

The switching schedule is not decided yet. Proposed: night theme from 22:00 to 07:00.

## Behavior

- **Normal:** the header reads "ОБЩАЯ МОЩНОСТЬ".
- **Voltage out of range** (below 207 V or above 253 V, i.e. 230 V ± 10 %): the header names the phase, and its voltage gets an accent background with text in the background color.
- **No connection to the Shelly:** every value becomes dashes. Old readings are never left on screen.
- **Scale:** 35 ticks, 0 to 17.25 kW, assuming 3 × 25 A at 230 V. Adjust it to the actual main breaker.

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

Total power is `total_act_power`. Any field can be `null`, and power can be negative.
See the [Shelly EM documentation](https://shelly-api-docs.shelly.cloud/gen2/ComponentsAndServices/EM).
