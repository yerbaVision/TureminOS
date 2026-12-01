# Third-party code

TureminOS is licensed under the GNU General Public License v3.0 or later (`LICENSE`). It builds on the work below.
Their licences stay with them; the full texts are in `licenses/` (or at the top of each source file).

## Inside this repository (`sketches/synth_wifi/src/`)

| Component | Author | Licence | Used for |
|---|---|---|---|
| Plaits, stmlib | Emilie Gillet (Mutable Instruments) | MIT (`licenses/Plaits-stmlib-MIT.txt`, headers) | the "Plaits" instrument |
| Rings reverb (`src/rings/dsp/fx`) | Emilie Gillet (Mutable Instruments) | MIT (headers) | plate reverb |
| KR-106 | Ultramaster | GPL-3.0 (`src/kr106/LICENSE-GPL-3.0.txt`) | Juno-style test engine, only in own builds, not in releases |

Changes to them are marked "Turemin:" in the files; how they were copied: `tools/vendor_plaits.py`, `tools/vendor_kr106.py`.

## Libraries installed at build time (part of the firmware image)

| Library | Author | Licence | Text |
|---|---|---|---|
| Arduino-ESP32 core 3.3.12 | Espressif Systems | LGPL-2.1 | `licenses/LGPL-2.1.txt` |
| ESP-IDF, mbedTLS, TinyUSB, FreeRTOS (inside the core) | Espressif, Arm, Ha Thach, Amazon | Apache-2.0 / MIT | `licenses/Apache-2.0.txt` |
| Async TCP 3.5.0, ESP Async WebServer 3.12.1 | ESP32Async (Hristo Gochkov and contributors) | LGPL-3.0 | `licenses/LGPL-3.0.txt` |
| Synthesis ToolKit (STK), Arduino port | Perry R. Cook, Gary P. Scavone; port by Phil Schatzmann | STK licence (MIT-like) | `licenses/STK.txt` |
| Adafruit_VL53L0X 1.2.5 | Adafruit Industries; VL53L0X API by STMicroelectronics | MIT; API: BSD-3-Clause | `licenses/VL53L0X-API-BSD-3-Clause.txt` |
| Adafruit BusIO | Adafruit Industries | MIT | `licenses/Adafruit_BusIO-MIT.txt` |
| LovyanGFX 1.2.32 | lovyan03 (with parts of Adafruit GFX) | FreeBSD / BSD | `licenses/LovyanGFX.txt`, `licenses/Adafruit_GFX-BSD.txt` |
| ArduinoJson 7.4.3 | Benoit Blanchon | MIT | `licenses/ArduinoJson-MIT.txt` |

**LGPL libraries**: TureminOS links them statically. Because the whole source of TureminOS is in this repository and
`BUILDING.md` explains how to build it, you can replace or change those libraries and build your own image, as the LGPL
requires.

## Not code

- Fonts on the display come from LovyanGFX (Adafruit GFX / FreeFont sets, see `licenses/LovyanGFX.txt`).
- The name **Turemin** and the logo are not covered by the GPL: see `TRADEMARK.md`.
- Instrument names are our own ("Rouds", "Jamond", "Mogg" are not the brands they may remind you of).
