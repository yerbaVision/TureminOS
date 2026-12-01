# TureminOS

TureminOS is the software of the **Turemin**, an instrument you play in the air: two laser distance sensors replace
the keys. One hand plays the pitch (sliding like a theremin, or on a scale), the other shapes the sound (filter,
effects, chords, drums ...). It runs on an ESP32-S3 and was built in Cologne. More at [turemin.com](https://turemin.com).

## What it does

- Dozens of instruments: synth waves, wavetable, Plaits, physical models (flute, sax, violin ...), FM and modal
  instruments, organs, a theremin voice; 48 preset slots and sound packs
- Effects: drive, amp, filter, phaser, chorus, echo, reverb, shimmer, whammy, ring mod, freeze ...
- Drum machine, looper, arpeggiator, backing track (bass + chords + drums), pitch sweep
- Several Turemins jam together over WiFi (shared tempo and key, roles, auto jam)
- A web app served by the instrument itself (phone or computer), a 2.8" display with menus, light rings
- USB MIDI and TRS MIDI out, MIDI in (keyboards), game controllers, hand games
- Updates over the internet (signed releases), pairing in the home network, problem reports

The user guide is in [`docs/MANUAL.md`](docs/MANUAL.md), every change in [`CHANGELOG.md`](CHANGELOG.md).

## Layout

| Folder | What |
|---|---|
| `sketches/synth_wifi/` | the firmware (Arduino, ESP32-S3), one `.ino` file per topic |
| `ui/` | the web app (`index.html`), hand games (`games.html`), Design Lab (`lab/`) |
| `tools/` | build, generators (menus, help texts, what's new), tests, serial tools |
| `tests/` | host tests of DSP parts (`tools/test_*.sh`) |
| `packs/` | sound packs (text) |

## Build it yourself

See [`BUILDING.md`](BUILDING.md). Short version: arduino-cli, the esp32 core 3.3.12, five libraries, then
`tools/build_release.sh v1.2.3`. Or fork this repository: GitHub Actions builds your image on every push.

Your own build installs over USB (turemin.com/flash or `arduino-cli upload`). The automatic update over WiFi only
takes releases signed with the TureminOS release key, so a Turemin with your build stays on your build until you
flash an official release again.

## Contributing, security, licence

- Ideas and bugs: issues and pull requests are welcome, see [`CONTRIBUTING.md`](CONTRIBUTING.md).
- Security problems: please write privately, see [`SECURITY.md`](SECURITY.md).
- Licence: **GPL-3.0-or-later** ([`LICENSE`](LICENSE)). Third-party code: [`THIRD_PARTY.md`](THIRD_PARTY.md).
- The name "Turemin" and the logo are not part of the licence: [`TRADEMARK.md`](TRADEMARK.md).
- The hardware (circuit board, case) is not open source.
