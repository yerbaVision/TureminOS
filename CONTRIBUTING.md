# Contributing

Thanks for wanting to make the Turemin better.

- **Ideas and bugs**: open an issue. For a bug, say which TureminOS version (Device > About) and what you did. The app
  can also send a problem report with the log (Settings > Report a problem).
- **Pull requests**: small and focused. Build it (`BUILDING.md`), test it on a Turemin if you can, and write one line
  for `CHANGELOG.md` under "Unreleased" (plain English, what a player notices). The build workflow builds your fork
  on every push, so you can try your version before you open the pull request.
- **How pull requests get in**: this repository is a published copy of the TureminOS source; development happens in a
  separate repository that also holds the hardware. Pull requests are therefore **not merged here directly**. If we
  take your change, we carry it over with you as co-author of the commit, close the pull request with a note, and it
  appears here with the next release (and you are thanked in `CHANGELOG.md`). Please don't be surprised when your
  pull request is closed instead of merged: that is how it lands.
- **Style**: the code is plain Arduino C++. In the audio path: no allocations, no `double`, no library calls like
  `powf`/`expf` per sample (the audio task runs from RAM; use the helpers in `fastmath.h`). Comments in English.
- **Settings**: new parameters only at the end of `params.h`; never change the meaning of an existing one.
- **Licence**: by contributing you agree that your contribution is published under GPL-3.0-or-later.
- **Security**: not in a public issue, see `SECURITY.md`.
