# Building TureminOS

## The easy way: fork

Fork this repository on GitHub. The workflow `.github/workflows/build.yml` builds the firmware on every push and
keeps `turemin.bin` as an artifact of the run (Actions tab). Push a tag like `v1.17.1-mine.1` and it also creates a
release with the image. No tools on your computer needed.

## On your computer

You need: [arduino-cli](https://arduino.github.io/arduino-cli/) 1.5.1, Python 3, git, and a Turemin (or an ESP32-S3
DevKitC-1 N16R8 with a VL53L0X sensor) with a USB cable.

```bash
# 1. core and libraries (into ./.arduino, nothing global)
export ARDUINO_DIRECTORIES_USER="$PWD/.arduino"
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.3.12
arduino-cli lib install "Adafruit_VL53L0X@1.2.5" "Async TCP@3.5.0" "ESP Async WebServer@3.12.1" "ArduinoJson@7.4.3" "LovyanGFX@1.2.32"
git clone https://github.com/pschatzmann/Arduino-STK.git /tmp/Arduino-STK
git -C /tmp/Arduino-STK checkout 0e53d4f5ba8f054e662bd2c1fbf37405cc2393bb
mkdir -p .arduino/libraries/Arduino-STK
cp -R /tmp/Arduino-STK/{src,library.properties,LICENSE,README.md} .arduino/libraries/Arduino-STK/

# 2. your passwords (only used by development builds, never in a release build)
cp sketches/synth_wifi/config.example.h sketches/synth_wifi/config.h

# 3a. a release-style build (no open OTA port, like the official images) -> dist/turemin.bin
ALLOW_NO_CHANGELOG=1 tools/build_release.sh v1.17.1

# 3b. or a development build with over-the-air uploads (OTA password per device: tools/ota_pw.py)
FQBN="esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,USBMode=default"
arduino-cli compile --fqbn "$FQBN" sketches/synth_wifi
```

Board options that matter: Quad flash (do **not** use `FlashMode=opi`), `PSRAM=opi`, partition scheme
`app3M_fat9M_16MB`, `USBMode=default` (USB MIDI on the native port), `CDCOnBoot` disabled (serial log on the UART port).

## Flashing

- **Browser**: turemin.com/flash (Chrome/Edge), "Install" with your `turemin.bin`. Settings and presets stay.
- **USB**: `arduino-cli upload --fqbn "$FQBN" -p <port> sketches/synth_wifi`. A Turemin without BOOT button:
  app → Settings → TureminOS → "USB flash mode" first, or the command `bootloader`.
- **Over WiFi** (development builds only): `OTAPW=$(python3 tools/ota_pw.py <ip>)` then
  `arduino-cli upload --fqbn "$FQBN" -p <ip> --protocol network --upload-field "password=$OTAPW" sketches/synth_wifi`.

Back to the official TureminOS: install the newest release at turemin.com/flash.

## After changing ...

| you changed | then run |
|---|---|
| `ui/index.html`, `ui/games.html` | `python3 tools/embed_ui.py` (the app is embedded in the firmware) |
| `ui/lab/*` | `python3 tools/build_lab.py`, then `embed_ui.py` |
| a menu label (`encoder.ino`) | `python3 tools/gen_menu_tx.py` and a help text in `tools/help_texts.py` → `gen_help.py` |
| `CHANGELOG.md` | `python3 tools/gen_whatsnew.py` |
| parameters (`params.h`, only append at the end) | `python3 tools/gen_pdef.py` |

Host tests: `tools/test_*.sh` (need a C++ compiler).

## Rules that keep owners' settings safe

- New parameters only at the **end** of `ParamId`/`PARAM_DEFS` (`params.h`): settings and presets are stored by position.
- Keep the volume limit (`volmax`) and the speaker protection.
- A community build must say so: change the name shown on the About page and do not call it "Turemin" (see `TRADEMARK.md`).
