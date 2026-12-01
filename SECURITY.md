# Security policy

TureminOS runs on the Turemin, a hands-free instrument built on an ESP32-S3. This page says how to report a
security problem and what we look at.

## Reporting a vulnerability

Please **do not open a public issue** for a security problem. Report it privately on GitHub instead: in the TureminOS
repository, tab **Security** > **Report a vulnerability** (only the maintainers see it). Include:

- what you found and where (file, command, page),
- how to reproduce it (the TureminOS version from Device > About, steps, a short script if you have one),
- what an attacker could do with it.

You get an answer within 7 days. We fix confirmed problems as fast as we can and name you in the changelog if you
like. Please give us 90 days before you publish details.

## In scope

- **Updates**: the update path over the internet (signed releases: a Turemin installs only images signed with the
  TureminOS release key, version.json, rollback).
- **Network control**: the Turemin's web app and WebSocket (`/ws`), its own WiFi, pairing in the home network
  (4-digit code on the display, tokens), commands that need the app or pairing, `/screen.bmp`, DNS rebinding.
- **The flash tool** at turemin.com/flash and the copies of the release files it installs.
- **Problem reports** sent from the app (what they contain, the report endpoint).

## Out of scope

- Physical access over USB: an owner can always flash any firmware over the USB cable. That is on purpose (it is
  their instrument), there is no Secure Boot.
- Builds you made yourself, community firmware and forks.
- Denial of service by flooding the Turemin's WiFi or radio jamming.
- The Turemin Club website (report those the same way, they are handled separately).

## Supported versions

Only the newest TureminOS release gets security fixes. Every Turemin can update itself
(Device > Software update) or be updated at turemin.com/flash.
