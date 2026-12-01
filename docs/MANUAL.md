# Turemin manual

The Turemin runs **TureminOS** (its firmware). Status: TureminOS v1.17.3. What changed in each version: [CHANGELOG.md](../CHANGELOG.md).

Names in **bold** are the labels on the device or in the app. "SL" and "SR" are the left and
the right sensor.

TureminOS is open source (GPL-3.0): read, change and build it yourself, code and build guide at
[github.com/yerbaVision/TureminOS](https://github.com/yerbaVision/TureminOS). Own builds install over USB (turemin.com/flash).

## Contents
1. [The idea](#1-the-idea)
2. [Getting started](#2-getting-started)
3. [The device: display, encoder, buttons](#3-the-device-display-encoder-buttons)
4. [The app](#4-the-app)
5. [Playing notes](#5-playing-notes)
6. [Sounds and presets](#6-sounds-and-presets)
7. [Effects and equalizer](#7-effects-and-equalizer)
8. [Rhythm: arpeggio, repeat, patterns](#8-rhythm-arpeggio-repeat-patterns)
9. [Drums and looper](#9-drums-and-looper)
10. [The modulation hand](#10-the-modulation-hand)
11. [Tempo, metronome, MIDI clock](#11-tempo-metronome-midi-clock)
12. [MIDI, OSC, Hue](#12-midi-osc-hue)
13. [Setup: calibration, sensors, volume limit](#13-setup-calibration-sensors-volume-limit)
14. [Software updates](#14-software-updates)
15. [If something is wrong](#15-if-something-is-wrong)

## 1. The idea

Two sensors look upwards and measure how high a hand is above them.

- The **pitch hand** plays the notes: its height is the pitch. No hand, no sound.
- The **mod hand** changes the sound while you play: filter, volume, reverb, or the drums.

On the main board the right sensor is the pitch hand. To swap the hands: **Device → Sensors → Pitch hand** (left or right).
A hand is seen from about 3 cm up to the far end of the playing range (40 cm by default).

## 2. Getting started

1. Power the board over USB. The logo appears and a short chime plays (**Device → Display → Start sound**: none,
   chime, hero, a power-chord fanfare, or own: a short melody stored on this Turemin, sent with the `startmel`
   commands or `tools/midi_to_startmel.py` from the first bars of a MIDI file).
2. Hold a hand above the pitch sensor and move it up and down.
3. To change things, use the encoder on the device or open the app:
   - On the device open **Menu → Device → Connect phone**. Scan the first QR code to join the
     Turemin WiFi (each Turemin has its own name, *Turemin-* and four characters, e.g. *Turemin-FA9C*), the app opens by itself. If it does not, scan the second code or open
     `http://192.168.4.1`.
   - In the home network the app is at `http://turemin.local`. Set the network up once in the app:
     **Settings → WiFi → Search for networks**, pick yours from the list, enter its password, **Join**.
   - **Pairing in the home network**: there, a phone or computer first sees the app as **view only** (it can watch and
     play the games, not change anything). Tap **Pair** in the orange bar at the top: the Turemin shows a 4-digit code
     on its display for 60 seconds, type it in. The phone stays paired (also after a restart). In the Turemin's own WiFi
     no pairing is needed: its WiFi password already protects it. **Device → Forget paired phones** removes all of them
     (they pair again with a new code). Five wrong codes = a 5-minute pause.
   - **Join by hand** (laptop, or a phone that cannot scan): the WiFi name and password are shown as text under the QR code
     (tutorial step "Your phone", and Device → Connect phone). Every Turemin has its own password.
   - **Reset**: **Device → Reset → Reset settings** puts every setting back to the default (your sounds, the WiFi and paired
     phones stay). **Factory reset** erases everything (your own sounds, settings, home WiFi, paired phones, highscores, the
     nickname) and the Turemin restarts like new, with the factory sounds and a new WiFi password. Both ask: press a second
     time within 4 seconds. In the app: **Settings → Defaults / Factory reset**.
   - **WiFi off**: **Device → WiFi** switches the radio off completely (own WiFi and home network; no app, no
     updates, no jam). It stays off after a restart; switch it on again in the same row. App: Settings → WiFi →
     *Turn WiFi off*.

**Tutorial.** A new device starts with a short tour on the display, with a little bossa nova playing in the
background. First the Turemin gets to know you: your **language** (English, Deutsch, Español – the fourth
one in the list does not exist, and it will tell you so), a **nickname** (turn for a letter, press to add it,
*<* deletes, *OK* is done), your **generation**, your **job** and your **favourite music** (there is a right answer),
and a hand scan that checks whether you are
human (it only pretends to read anything; nothing leaves the device; the scanner beeps while it runs). It has an
opinion on all of it. Then the lessons: pitch hand, the other hand (and where to choose what it does), volume (on the
main board with the **volume wheel**, an arrow shows where it is), **the four knobs** (turn, press, hold for the next
page), sounds (with their icons), scale, drums, **the menu** (its sections and what is in them), **your phone** (a QR code to join the Turemin WiFi and open the app)
and a last page with the menu basics. Each step says
what to do, shows your hands live and goes on when you have tried it, with a cheeky comment. Press the **big knob** to
skip a step, hold it to leave the tour. Press **knob 1** (the left small knob) to go **back** one page (not in the
knobs step, there the knobs are the lesson). A small map of the knobs in the bottom left shows which one is meant: the
blinking one is the one to use, knob 1 in amber with "back". The tutorial and its comments speak the chosen language
(**Language**: **Device → Language** or **Device → Display → Language**; app: top of **Settings**).
At the end the logo appears with "Welcome, <your name>. Now have fun!".
**More tricks (tour 2)** (**Menu → Device → Help → More tricks**): hold, freeze, whammy, the looper (press, play two
bars, play on top), the pedal board and the games, each tried out the same way.
Start it again any time with **Menu → Device → Help → Tutorial** or in the app (Settings → "Start the tutorial").
**Tutorial on next start** shows it once the next time you switch on (then it turns itself off), e.g. before you hand the
instrument to someone. Until each lesson comes, the hands make no sound and the four knobs do nothing.
If the app does not open by itself after scanning the WiFi code, open **192.168.4.1** (or **turemin.local**) in the browser;
to keep it as an app: iPhone **Share → Add to Home Screen**, Android **menu → Install app**.
The tour sets up its own sounds and puts everything back at the end; only the volume you chose stays.

Everything you change is saved by itself after a few seconds and is back after a restart.
Hold and mute are never saved.

## 3. The device: display, encoder, buttons

### Play view
- Top right: **WiFi** – green with 1–3 bars = connected to your home WiFi (signal), grey = only the Turemin's own WiFi
  (a blue dot: a phone is connected to it), struck through red = WiFi off.
- Bottom row: what the four knobs do right now (always shown on the 2.8" display, with or without knobs).
- **Click sounds**: a soft tick when you turn in the menu, a different one when you press and when you go back, a dull
  one at the end of a list. Not while you change a sound's own value (you hear the sound). Device → Display → Click
  sounds / Click volume.
- Top: the sound's icon and the preset name; below it the instrument, the scale and the tempo (only if
  something uses it).
- Centre: the note you play, large. Without a scale a small bar shows how well it is in tune: the needle
  moves smoothly, rests green in the middle when you are within 10 cents, and the note only changes when the hand
  is clearly past the middle between two notes (so a trembling hand does not make it flicker).
- **Pictures**: every instrument shows a picture in the middle, with the note and tuner beside it, and it moves with
  what you play: the struck bar, tine, key or string lights up, strings swing, the bow strokes, the bell swings, the
  drawbars show their settings and the Leslie turns. Some sounds have their own: theremin (Classic Theremin,
  Etherwave), Vox Theremin (a speech bubble with the vowel), Singing Saw, Tannerin, the Acid sounds (a little bass
  machine with a running light), Chiptune, Synthwave Arp, Crystal, Wind, Sub Drone (a speaker cone), Glass Bells,
  Fart, Fuzz Lead (a pedal), the saw leads, and the singing monk. With a picture the background visual is left out.
- Left and right: one bar per hand, on the side where its sensor is. The pitch bar has marks at
  every C and the lowest and highest note at its ends.
- Under the note: what the mod hand controls right now, e.g. "CUTOFF 60%".
- Bottom: small labels for states that are on (CPU when the processor is busy, HOLD, MUTE, ARP, MET, DRUMS,
  MIDI ONLY, and the looper:
  LOOP WAIT, REC, LOOP, OVERDUB). While a loop runs, a thin line under the header shows where it is.
- An orange dot in the top right corner: a newer software version is available.
- Behind the note, dimmed: a moving picture of the sound (**Device → Display → Play view**):

| Play view | What you see |
|---|---|
| Off | nothing moves |
| Wave | the wave of the voice, two cycles, standing still; it changes its shape with the filter, drive, pulse width ... |
| Particles | sparks fly from the pitch hand, in the colour of the board LED (low = blue, middle = green, high = red); louder = more. The mod hand swirls them, new notes and beats make them burst. Without hands a few embers rise |
| Spectrum | the frequencies of the sound as 20 bars, low on the left |
| Stereo | left and right as a figure: a vertical line is mono, chorus, reverb and ping-pong make it wide |

  When the processor is very busy the picture moves more slowly, so the sound keeps priority.


### Encoder
| In the play view | In the menu |
|---|---|
| turn: volume (with the volume wheel on: **browse presets**) | turn: choose a row, or change the value while editing |
| press: open the menu | press: open / start editing / done |
| hold: **pedal board** (set it: Device ▸ Knobs ▸ Menu knob hold) | hold: one level back |

**Browsing presets:** turn the knob in the play view (volume wheel on), or set **Menu knob hold** to "Preset browser". A panel shows the preset with its icon and the ones
before and after it. Turn to go to the next or previous preset; each one is loaded at once, so you hear it.
The chosen sound is stored about 1.5 s after the last change, so the Turemin starts with it next time.
Press, or leave the knob for 5 seconds, to close the panel. Presets come in the order of their **category** (Theremin, Lead, Bass, Pads & strings, Keys, Bells & mallets, Organ, Voice, Rhythm & arp, FX & fun); the panel shows the category above the name. The app groups the presets the same way. A sound gets its category from the instrument; to choose another, use
**Category** in the app (Sound, next to the icon) and save the preset.

The menu closes by itself after 30 seconds.

### Menu
Rows with an arrow **▸** open a submenu (its first row is *< Back*; holding the knob also goes back one level).

| Section | Rows | Submenus |
|---|---|---|
| **Sound** | New sound, Preset, Instrument, Instrument change, Scale, Key, Global key, Chords, Glide, Share this sound, Sound packs | ▸ Notes (lowest note, range, pitch curve, transpose, fine tune, pitch hand leaves) · ▸ Synth (unison, pulse width, noise) · ▸ Plaits (engine, harmonics, timbre, morph, decay) · ▸ Arp & tempo (arpeggio, tempo, global tempo, metronome) · ▸ Pitch sweep (sweep amount, speed, shape, sync, length, snap to scale) · ▸ Backing track (as in Drums+Loop) · ▸ Jam (jam, session setup, auto jam, phrase length, role, guided start, tempo, Find Turemins) · ▸ Surprise (dice sound, dice pattern, classic sound) |
| **Drums+Loop** | Drums, Play mode, Style, Kit, Tempo, Global tempo, Fill now | ▸ Backing track (backing on, progression, surprise me, chord sound, chord length, backing bass, backing volume, follow chords, style, key, tempo; also under Sound) · ▸ Jam (same as in Sound) · ▸ Feel (density, swing, tone, section, mod hand, snap hits to beat, drum volume) · ▸ Looper (record / overdub, play / stop, clear, length, volume) |
| **Effects** | Pedal board, Octaver, All effects off | ▸ Drive (drive, amount, crusher) · ▸ Filter (filter, type, cutoff, resonance, filter LFO, auto-wah, voice, Whammy, Whammy shift, ring modulator, ring frequency) · ▸ Movement (chorus, phaser, tremolo, vibrato, Leslie, Leslie fast) · ▸ Space (echo, ping-pong, reverb, reverb type, Freeze, Freeze level). Each shows how many of its effects are on |
| **Modulation** | Mod hand, Hand leaves, Return time | ▸ Target 1 / 2 / 3 (target, starts at, curve; the row shows the target) · ▸ Cycling env (amount, target, rise, hold, fall) |
| **Output** | Volume, Volume limit, Volume wheel | ▸ Speaker & phones (speaker on/off and volume, headphones / line on/off and volume) · ▸ Tone (stereo width, equalizer, EQ low / mid / high) · ▸ MIDI (internal sound, USB-MIDI, MIDI jack, clock out, follow clock, MIDI in (keyboard), MIDI in channel, bend range, USB port) |
| **Games** | Pong, Flappy Hand, Hand duel, Ski, Rocket landing, Space Banditos, Cold Beer | ▸ Sarcastic (Tick, Do Not Touch, Form 27b) |
| **Device** | Language, WiFi, Connect phone, Forget paired phones, Software update | ▸ Light (light rings, light mode, light brightness, pitch ring colour, mod ring colour, standby glow, top LED, Philips Hue) · ▸ Display (display brightness, appearance, play view, wave in menu, click sounds, click volume, standby, personality, language, help tips) · ▸ Knobs (knob page, knob 1–4 turns / press, menu knob hold) · ▸ Sensors (pitch hand, sensor speed, sensitivity, ignore below, calibrate left / right, battery gauge) · ▸ Experimental (OSC, grandMA3) · ▸ Coming soon (vocoder, sampler, Bluetooth MIDI) · ▸ Help (tutorial, more tricks, game controller, tutorial at startup, about) · ▸ Reset (reset settings, factory reset) |

Fine settings of the effects (times, depths, mixes) are in the app.

**On the 2.8″ display** everything is wide: the sections stay as a column on the left, the right side shows the rows of
the section you are on – already while you turn through the sections, so you see what is where before you press.
A value you edit gets an amber frame and, below it, a bar for its range (numbers) or the values before and after
(lists). The bottom line always says what **TURN**, **PRESS** and **HOLD** do right now. Connect phone shows the
code on the left and the step on the right.

**Help tips** (Device → Display → Help tips, on by default; app: Display card): stay on a menu entry for about a second
and the bottom line explains it in one sentence, in the chosen language. Turning on hides it again. In the app, hover a
setting (computer) or press and hold it (phone) for the same sentence.

**Standby** (Device → Display → Standby, app: Settings, 0 = never, default 10 min): after that time without a
hand, sound or input the Turemin falls asleep. The display dims, the light rings fade out and the face sleeps.
Now and then it leaves a little poop on the screen: turn the menu knob or the **right knob** to clean up, half
a turn per poop. Once it is clean, the next turn wakes it up; so do a hand over a sensor, a press or another knob.

**Personality** (Device → Display → Personality, app: Settings; *off*, *mild*, *on*; default *off*): now and then the
Turemin says something in a speech bubble at the top of the play view, in the tutorial's language and with your
nickname. *Mild*: hello, your first hand, waking up. *On*: also after long sessions, when you hop through presets, at
full volume and when the drums start. At most one line every 45 s (mild: 90 s). **Language** (Device → Language;
app: top of Settings) sets
the language of the tutorial, the comments and the menus (section and row names, the hints at the bottom; values
such as *on*, light modes or targets, games and names like MIDI or Plaits stay English). This manual uses the English labels.

**Coming soon** (Device → Coming soon) lists features on the roadmap that are not built yet (vocoder, sampler,
Bluetooth MIDI). Choosing one says so honestly and shows a QR code to the roadmap, where you can vote for
it or help build it. Press to close.

**Wave picture:** in **Sound** and **Effects** a box under the rows shows the wave. *LIVE* while a note sounds
(after drive, filter and voice filter), *PREVIEW* without the hand for the synth waves (sine, triangle, saw,
square, organ, wavetable, theremin: oscillator, pulse width, noise, drive, filter and voice filter at A3),
*LAST NOTE* for the other instruments. So you see what Pulse width, Cutoff or Drive amount do while you turn.
Switch it off with **Device → Display → Wave in menu**.

### Press actions
The four knobs can do something when pressed (app: **Settings → Knobs**, column Press). The actions: hold,
tap tempo, mute, next / previous preset, octave up/down, arpeggio on/off, mod hand on/off, drive / echo / reverb
on/off, Leslie slow/fast, classic sound, drums on/off, drum fill, dice sound, dice pattern, loop record / overdub,
loop play / stop, loop clear, light mode: next, filter on/off, freeze.
The small BOOT button on the board: short = hold, long = next preset.

### Knobs 1–4
The four small knobs in the row under the display each change one value and have an action on press.
While you turn, the display shows the new value for a moment. A row at the bottom of the play view names
what each knob turns, left to right; the knob you turn lights up. A **green frame** around a name means that
what the knob's press switches is on (for example reverb on knob 4); a press shows *Reverb ON* / *OFF*. As delivered:

| Knob | Turn | Press |
|---|---|---|
| 1 | Drive amount | drive on/off |
| 2 | Filter cutoff | filter on/off |
| 3 | Echo mix | echo on/off |
| 4 | Reverb mix | reverb on/off |

**Knob pages.** Hold any knob for half a second to go to the next page; the page name is shown above the row
(also: **Device → Knobs → Knob page**, app Settings → Knobs). On the pages each knob has a fixed sound parameter, a short
press sets it back to the value of the loaded preset. Turning a FILTER or LFO knob switches the filter / LFO on.

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
|---|---|---|---|---|
| FX | your choice (table above) | | | |
| OSC (synth waves) | Type (instrument) | Shape (pulse width) | Noise | Unison |
| OSC (wavetable / theremin) | Type | Bank / Wave | Unison / Timbre | Position / Unison |
| OSC (instruments, organ, models) | Type | Decay / percussion / glide | Glide / click | – |
| FILTER | Type (lowpass, bandpass, highpass) | Cutoff | Resonance | Envelope amount |
| ENVELOPE | Attack | Decay | Sustain | Release |
| LFO (filter LFO) | Shape | Rate | Depth | Sync to tempo |
| CYCLE ENV | Rise | Fall | Hold | Amount |

One detent is 1 % of the range (cutoff: 1/24 octave), and the value glides there smoothly (about 90 ms), so a sound never jumps in audible steps.
Change them in the app (**Settings → Knobs**, rows Knob 1–4) or on the device (**Device → Knobs → Knob 1 turns /
Knob 1 press** …): a knob can turn anything the mod hand can control, and a press can be any button action. The big knob on the right stays the menu knob (and the volume knob when the volume wheel is off).

### Light rings
A ring of 12 lights sits around each sensor. When Turemin starts they sweep round in orange and breathe
(your hands make them brighter) until the welcome chime is over, then they show the light mode:

| Light mode | What the rings do |
|---|---|
| Hands | pitch ring in the colour of the note (low = blue, middle = green, high = red) with a bright dot at the pitch; mod ring fills up with the mod hand. Without hands a soft orange glow (standby glow) |
| Glow | each ring in its colour, brighter the closer the hand |
| Rainbow | turning rainbow; a hand turns its ring to one colour that follows the hand |
| Orbit | a comet circles each ring, faster as the hand comes closer |
| Beat | a flash on every beat (the first beat of the bar white), a dot goes round once per bar; follows tap tempo and MIDI clock |
| Level | both rings show how loud the output is (green, orange, red) |
| Lamp | steady light, each ring in its colour |
| Drums | plays along with the drums: a kick flashes both rings in their colours, snare and clap flash white, the closed hat steps a dot round, open hat and crash shimmer, toms and percussion spark |

All changes fade softly: a hand fades its ring in and out, colours blend, lights glow out slowly; a ring goes dark
as a whole, not light by light.
**Standby glow** (Device → Light; app: Settings → Display, lights & personality): the soft light without hands in Hands, Glow, Rainbow and Orbit. Off = the rings
stay dark until a hand comes (Beat, Level and Lamp keep their picture). With a low light brightness the glow is so
faint that it is hardly visible; at 40 % and more you see it. **Top LED** turns the pictures so the right light sits
at the top.
Set them under **Device → Light** (Light rings, Light mode, Light brightness, Pitch ring colour, Mod ring colour, Standby glow, Top LED). **Each ring has its own colour**: it is the glow without hands and the colour of Glow, Orbit, Beat and Lamp. Editing a colour on the device shows a **colour wheel**: turn to go round it (past pink comes red again), press when it is right; the ring shows it at once or in the app
(**Settings → Display, lights & personality**). Every tap of tap tempo flashes the rings white. A button or knob can switch to
the next mode (action **Light mode: next**).

### Battery gauge
The app shows the charge too: top right next to the connection, and in the card **Status & log**.

With a battery fitted, the play view shows a small battery with the charge in percent top left. Below 15 % it turns
red with a red **!** next to it, and the display says *Battery low* once. While the USB cable charges, the percent reads
high (the battery sits at its charging voltage). Switch it off under **Device → Sensors → Battery gauge**. Without
the battery measurement on the board nothing is shown. The command `batt` prints the voltage.

### Speaker and headphones
The built-in speaker and the headphone / line output each have their own switch and volume: **Output → Speaker &
phones** (in Alles1 mode: **Party → Speaker & phones**; app: Settings → Sensors, sound & backup). Both come after the main volume. On a self-built Turemin there is no automatic
switch-over when you plug in headphones, so turn the speaker off yourself if you only want the headphones.
This needs the speaker on its own output (setting `i2s2`, GPIO 41/42/2); with one shared output the headphone
settings act on both.
The main board does this by itself, and there plugging in headphones mutes the speaker.

### Volume wheel
The thumbwheel on the side sets the volume. Switch it on under **Output → Volume wheel** (app: Settings).
On the Turemin main board it is switched on at the first start.
It only acts when you turn it, so the app can still change the volume; the volume limit still applies.
While the wheel is on, turning the menu knob in the play view no longer changes the volume: it opens the preset
browser (first detent), and each further detent loads the next or previous preset.

## 4. The app

The app runs in any browser, nothing has to be installed. It can be added to the home screen
(share menu → "Add to Home Screen").

- **Classic** (`/`): tabs Sound, Drums, Pedals, Modulation, Remote, Settings. At the top a live view of
  both hands, the playing range on a keyboard and the presets.
- **Shortcuts** (button next to Hold / Mute / Classic): a full-screen grid of big buttons with icons for playing
  live; **Edit → Buttons** chooses how many (4, 6, 8, 9 or 12, default 8). Each
  does one thing: hold, mod hand back to base on release, freeze, the pedal board on the display, drums, reverb,
  next sound, classic sound … (lit = on). **Edit** → tap a button to choose its function from the list (about 40:
  effects on/off, whammy, ring mod, drum fill, metronome, arpeggio, looper record / play / clear, previous sound,
  all effects off, light rings, **Keep note when the hand leaves**, **Dive when the hand leaves**, second voice (duo),
  chords, backing track, sound on / MIDI only). The choice is stored on the phone.
- **Remote** (on the Play page, when the app comes from the Turemin, e.g. turemin.local): **Show the display** puts the
  Turemin's display live on the phone (about two pictures a second, stops by itself after 2 minutes) and its five encoders: the big **Menu** knob and knobs **1–4**. Drag a knob
  up or down to turn it, tap to press it; hold the Menu knob for "back".
- **Game controller** (Remote tab): pair a controller with the phone or computer over Bluetooth (Switch Pro
  Controller, Joy-Con, Xbox, PlayStation …), open the app and press a button on it. Buttons by position:
  D-pad up/down turns the menu knob, the right button presses it, the bottom one is "back"; **L / R** previous / next
  sound; **ZL** Hold; **ZR** drum fill; top button mute; left button reverb on/off; **+ / −** drums / metronome.
  **Sticks shape the sound**: left stick up opens the filter, right adds resonance; right stick up = reverb, right =
  echo. **Rumble on the beat** shakes the controller with the metronome or arpeggio (where the browser supports it).
  The Turemin itself has no classic Bluetooth, so the phone or computer is the bridge.
  The controller works on every page of the app (a 🎮 pill at the top shows it). The card shows a picture of the
  controller with every button; pressed buttons light up. **Home** shows the same picture on the Turemin's display
  (also **Device → Help → Game controller**; press or hold the menu knob to close).
  **Motion** (Chrome or Edge on a computer, Switch Pro Controller / Joy-Con): **Connect motion**, choose what **tilt**
  moves (Whammy, filter cutoff, vibrato depth, echo, reverb, pitch sweep amount) and the direction (left/right or
  forward/back). The position when you choose is the middle; ±40° covers the whole range. It needs a secure page:
  in Chrome open `chrome://flags/#unsafely-treat-insecure-origin-as-secure`, add `http://turemin.local` (or the
  Turemin's address) and restart Chrome. Phones and Safari have no WebHID.
- **New designs** (`/lab`, link "New designs" in the classic app; only in self-built firmware, not in the official updates): the same functions in other
  layouts to try out (Classic, Instrument First, Signal Flow, Flow Board, Perform & Studio, Spatial Canvas). Each one
  shows the hands on the side where their sensor is. The mod hand gauge marks where each target starts (with the distance in mm).

The app and the device always show the same state; change something in one and the other follows.

Commands that erase something or cut the Turemin off (save over or delete a preset, factory defaults, clear high
scores or your profile, forget the home WiFi, forget the Hue bridge, install an update, USB flash mode) only work from
the Turemin's own app (it asks first) or over the USB cable. Other programs in the WiFi can play and change sounds,
but not erase.

## 5. Playing notes

- **Lowest note** and **Range** set which notes the hand covers. In the app you can drag the range on the keyboard.
- **Scale**:
  - *Continuous* is the classic theremin: every pitch in between.
  - *Chromatic, Major, Minor, Pentatonic minor/major* snap to the notes of the scale.
- **Key** is the root of the scale, e.g. **A** + *Pent. minor* gives A C D E G. "Lowest note" means:
  the key is the lowest note of the range.
- **Chords** adds notes above the one you play:
  - *Triad* / *Seventh*: the chord that fits the key (in A minor: Am, C, Dm, Em, G ...).
  - *Fixed type*: always the same chord type (major, minor, 7ths, sus4, power). Without a scale
    this type is always used.
  - Not with a running arpeggio (it works with Repeat), not with the physical models, the drawbar organ and the bass.
- **Direction**: near = high (default) or near = low.
- **Hand response** (device: **Sound → Pitch curve**): *linear* gives every note the same room; *wide low notes* or
  *wide high notes* give one end of the range more room, so it is easier to hit there. A setup setting, not part of a preset.
- **Transpose** moves everything by semitones: notes, scale and key together.
- **Fine tuning** in cents, to match other instruments (0 = A at 440 Hz).
- **Glide**: how slowly the pitch moves to the next note.
- **Hold** freezes the last note until you switch it off.
- **Hand leaves**: the note stops, or with **Dive** the pitch falls first.
- **Pitch hand leaves** (device: **Sound → Notes → Pitch hand leaves**, app: Pitch card): *keep note* lets the last
  note sound on when your hand leaves the pitch sensor, until the hand comes back and plays on. *stop note* = as before.
  Unlike **Hold**, the hand still plays as soon as it is back. A setup setting (stays with every preset).
- **Pitch sweep** (device: **Sound → Pitch sweep**, app: Pitch card): the pitch runs through the whole range (lowest
  note to the top of the range) by itself, like an LFO over the keyboard.
  - **Sweep amount**: 0 = off; 100 % = the sweep plays the whole range and your hand only switches the sound on;
    in between, your hand position and the sweep mix (50 % = half each).
  - **Sweep speed** (cycles per second) or **Sweep sync** on: in tempo, **Sweep length** 4 bars ... 1/16.
  - **Sweep shape**: up-down, smooth, up, down, random (a new random note every cycle).
  - **Snap to scale** on: steps through the notes of the scale (chromatic without a scale), plucked instruments play
    every note; off: slides.
  - Mod hand targets **Sweep amount** and **Sweep speed**. Saved with the preset.

## 6. Sounds and presets

The app and the device list the instruments by family: **Theremin** (Theremin, Sine) · **Analog synth** (Saw, Square,
Triangle, IUNO, Mogg) · **Digital synth** (Wavetable, Plaits) · **Keys & strings** (E-Piano, Rouds, Guitar, Mandolin,
Sitar) · **Bells & mallets** (Bell, Marimba, Xylophone, Kalimba) · **Organ** (Organ, Drawbar organ, Jamond) · **Winds & bowed**
(Flute, Quena, Pan flute, Clarinet, Sax, Violin) · **Bass & voice** (Bass, Choir). Below the choice come the settings of that instrument.

- **Synth**: sine, triangle, saw, square, organ; **Theremin** (the classic theremin tone, with **Brightness**
  and **Waveform** like the two knobs of a classic theremin); **Wavetable** (four banks, morph position);
  **Drawbar organ** (nine drawbars, percussion, key click); **IUNO** (voice in the style of an 80s
  polysynth: saw and pulse at once, a square one octave down (**Sub**), pulse width moved by its own LFO (**PWM**),
  a 4-pole filter with resonance up to self-oscillation, a **High-pass** with bass boost / flat / 240 Hz / 720 Hz;
  cutoff, resonance and filter envelope from the Filter pedal; app only for now; factory sounds *IUNO Bass*, *IUNO Strings*).
- **Instruments** (struck, four voices ring together): guitar, bell, e-piano, marimba, bass, xylophone, **kalimba**
  (steel tines on a wooden box; the display shows a kalimba whose tine lights up and swings with the note).
- **Shepard** (digital synth row): the endless rise. Seven octaves glide up together, fading in at the bottom and out
  at the top, so it never arrives. **Rise speed** in octaves per second, negative falls forever. Factory sound
  *Endless Rise* (the mod hand sets the speed).
- **Cinematic** (factory sounds, category Cinematic): *Braam* (a huge low brass hit, the filter opens over two
  seconds, the mod hand tears it open), *Abyss* (deep drone with a breathing filter and shimmer), *Riser* (climbs
  with your hand, the mod hand opens filter and reverb), *Ostinato* (16th notes on a minor chord from the first
  moment; the mod hand is the **Tension**: dark and slow at the bottom, bright and full at the top), *Accelerando*
  (the same pulse, the mod hand drives the tempo from about 70 to 140), *Countdown* (a muted pulse that ticks louder
  and faster with the mod hand).
- **Horror** (factory sounds, category Cinematic): *Stalker* (a sequenced sub bass that creeps in eighths; the mod hand
  is the tension), *Nightmare Acid* (sixteenths up a diminished seventh with screaming resonance; the mod hand opens the
  filter), *Horror Theremin* (the classic sci-fi wail; the mod hand widens the vibrato), *Music Box* (a kalimba music
  box that plays a random minor melody by itself, warped by a wobbling tape echo; the mod hand adds echo), *Heartbeat*
  (lub-dub; the mod hand makes it race), *Whispers* (breath through the vowel filter; the mod hand shapes the words),
  *Descent* (the Shepard tone falling forever).
- **Andean winds** (synth voices, they glide and take vibrato): **Quena** (notched flute: all harmonics and breath)
  and **Pan flute** (zampoña / siku, stopped pipes: hollow, odd harmonics, more air). Factory sounds *Quena*,
  *Zampona* (both on the minor pentatonic in a big hall) and *Charango* (the mandolin model up high, its doubled
  strings beat like a charango's).
- **Physical models**: flute, clarinet, sax, violin, sitar, mandolin, Rouds (electric piano), Jamond (tonewheel organ), choir, Mogg (ladder-filter lead).
- **Envelope** (synth waves): attack, decay, sustain, release; the envelope can also open the filter.
- For the synth waves and the wavetable:
  - **Unison**: two more oscillators, slightly detuned. Makes leads and pads wide; high values sound like a "supersaw".
  - **Pulse width** (square wave only): from full and hollow (50 %) to thin and nasal.
  - **Noise**: mixes noise in, up to noise only (wind, breath; with a bandpass filter that follows the pitch it whistles).

**New sound** (device: Sound → New sound; app: *New sound* next to the presets): press, turn to an instrument,
press again. Every sound setting goes back to its default with only that instrument: no effects, no arpeggio, no
scale, no mod targets. Volume, sensors, drums and the setup stay. Use it when you want to build a sound from scratch.

**Instrument** changes only the instrument and keeps the rest of the sound: choose *Bell* after *Acid Line* and the
bell plays through the acid filter and arpeggio. That is handy for experiments but can sound odd. With
**Instrument change** set to *clean* (device: Sound; app: Sound → Instrument, "Choosing an instrument"), every new
instrument starts a clean sound instead, like *New sound*.

**Global key** (device: Sound; app: Sound → next to Key, on by default) keeps key and scale when you load another
preset or change the instrument, so every sound plays in the same key. Turn it off and each preset brings its own key
and scale again.

A **star after the preset name** ("Acid Line*") means you changed something since loading it. Save it to a slot to
keep it, or load the preset again to get the original back.

**Presets** store the sound: instrument, effects, arpeggio, scale, range and the mod hand's targets.
There are 48 slots. Not part of a preset (they stay when you change it): sensor ranges, MIDI,
buttons, drums, equalizer, volume limit.

- Load: tap a preset in the app, hold the knob in the play view and turn, **Sound → Preset** on the device,
  or a button.
- Save on the device: **Sound → Save sound**, press, turn to a slot (it starts at the loaded preset, or the first
  empty slot for a new sound), press. A slot that holds another sound asks once: press again to replace it. The sound
  keeps its name; rename it in the app.
- Save in the app: choose a slot and a name, then **Save sound here** (new designs: **Store**).
- **Icon on the display** (app, Sound): the picture shown in front of the preset name and in the menu's preset
  row. *Auto* takes the icon of the instrument; it is saved with the preset.
- **Dice: new sound** (menu, app, or a button): a random synth sound within sensible limits. Volume, range,
  scale, key, rhythm, mod hand and drums stay as they are. Load the preset again to get the old sound back.
- **Classic sound** (menu, app, or a button): back to the plain theremin sound at once, all MIDI notes off.
- **Sound packs** (turemin.com/packs, device: Sound → Sound packs shows the QR code): collections of new sounds. With
  the phone in the Turemin's WiFi or the same home WiFi, tap *Install*: the Turemin's app opens, asks, and writes each
  sound into a free preset slot (your presets stay; with too few free slots it offers the first ones). First pack:
  *Night Drive* (Lo-Fi Keys, Dream Pad, 8-Bit Hero, Didgeridoo, Tape Choir, Alien Radio).
- **Share this sound** (device: Sound → Share this sound): a QR code with the whole sound in the link
  (turemin.com/s). Scan it with a phone: the page opens the sound in the app of the Turemin the phone is connected
  to (its WiFi or the home network), the app asks before loading it and offers to save it in a free slot. Press
  the knob to close the code. Over USB: `sound share` prints the link.

The four acid presets (*Acid Line, Acid Square, Acid Squelch, Acid Rave*) use the resonant filter
with its envelope; the mod hand is the cutoff knob. *Singing Saw* and *Tannerin* are classic theremin
colours; *Supersaw Lead, PWM Strings, Reese Bass* use unison; *Wind* is filtered noise; *Chiptune* a fast
arpeggio on a thin square; *Sync Lead* a wavetable the mod hand morphs; *Crystal* is glassy and wide (octave up, highpass, shimmer
reverb, ping-pong echo); *Etherwave* is the classic theremin, the mod hand adds brightness; *Vox Theremin* sings,
the mod hand changes the vowel; *Plasma Blade* is a humming laser sword: the hand coming in ignites it, moving it
swings the hum, taking it away retracts the blade, the mod hand is the clash (the display shows the blade); *Fart* is exactly that – low, buzzy and fluttering, it falls away when the hand
leaves, the mod hand makes it wetter.

### Plaits
**Instrument → Plaits** (device: Sound → Instrument, then *Plaits engine*) brings the 24 synthesis engines of the
Mutable Instruments Plaits module (open source, MIT, by Emilie Gillet): VA filter, phase distortion, three DX7 FM banks,
wave terrain, string machine, chiptune, virtual analog, waveshaper, FM, formant, harmonic, wavetable, chords, speech,
swarm, noise, particles, string, modal, kick, snare, hi-hat. Each has three knobs, **harmonics**, **timbre** and
**morph**, whose meaning changes with the engine: put them on the mod hand (targets *Harmonics / Timbre / Morph*) or
on the knobs (page OSC: engine, harmonics, timbre, morph). **Decay** sets how long the struck engines ring (DX7, string,
modal, drums); they are struck when a note starts. Turemin's envelope, filter and effects follow as with every sound.

## 7. Effects and equalizer

**Pedal board** (device with the 2.8″ display: **hold the menu knob** in the play view, or Effects → Pedal board): all effects as stomp boxes in a row, in the
order of the signal path. Turn the menu knob to move to the next pedal, press it to switch the pedal on or off,
hold it to go back (to the play view if you opened it with a hold). Grey = off, coloured with a red LED = on. **Knobs 1–4** set the pedal's four main values
(shown in the row at the bottom); turning one switches the pedal on, pressing one switches it on or off.

**Reverb type**: *classic* (the comb reverb as before) or *plate*, the denser, smoother and slowly moving reverb
of Mutable Instruments Rings (open source). Size and damping work for both. Device: Effects → Space → Reverb type.


Signal path: instrument → octaver → drive → amp → crusher → auto-wah → filter → voice → Whammy → ring modulator →
phaser → chorus → tremolo → Leslie → Freeze → echo → reverb. Switching an effect off keeps its settings.

| Effect | Does |
|---|---|
| Octaver | adds the note one or two octaves below, or one above |
| Drive | overdrive, distortion or fuzz |
| Amp | a guitar amp: tube-like gain into a speaker cabinet. **Crunch** (one stage) or **High gain** (two), **Amp gain**, **Amp tone** (dark … bright) |
| Crusher | fewer bits and a lower sample rate: lo-fi |
| Auto-wah | a filter that opens with the level |
| Filter | resonant lowpass, bandpass or highpass; can follow the pitch; own envelope; optional LFO (free or in tempo) |
| Voice (formant) | makes the sound a sung vowel: **Voice** *Alto* (vowels a, e, i, o, u) or *Bass* (a deep male voice, vowels from dark to bright: u, o, a, e, i), **Vowel** and **Mix**. Put the mod hand on *Vowel* and it sings; the factory sound *Singing Monk* sings "oo-oh-ah" with the bass voice |
| Phaser, Chorus, Tremolo | movement; tremolo can follow the tempo. Chorus **Type** (app): *Normal*, or *IUNO I* / *IUNO II* / *I+II*, the short bucket-brigade chorus of 80s polysynths (fixed speed and depth, works on any sound) |
| Whammy | pitch shift like the famous expression pedal: **Shift** (−24 … +24 semitones at full pedal), **Pedal** (position, 0 = no shift) and **Mix** (100 % = only the shifted sound, 50 % = harmony with the original). Put the mod hand on *Whammy* and it becomes the expression pedal: dive bombs and octave jumps |
| Ring modulator | multiplies the sound with a second tone (**Carrier frequency** 20 Hz – 2 kHz): metallic, bell-like, sci-fi; **Mix**. The mod hand can play the carrier (*Ring frequency*) |
| Leslie | rotating speaker, slow / fast |
| Freeze | switched on, the sound of that moment hangs as an endless drone (two overlapping grains of the last ~0.4 s) and you play over it; switched off it fades out. **Level**. A knob press can freeze (press action *Freeze*); it goes through echo and reverb. Freeze is always off after a restart |
| Echo | digital or tape (darker, wobbling); centre or **ping-pong** (repeats alternate left and right; echo time up to 0.5 s) |
| Reverb | room; **Shimmer** adds an octave above |

More on the filter:
- **Follows the pitch**: at 100 % the cutoff moves with the note, so high notes are not duller than low ones.
- **Filter envelope** *Its own*: attack, decay and sustain only for the filter, e.g. a long note with a short "pluck" of the filter.
  *Same as volume* uses the volume envelope. How far the envelope opens the filter is set under Envelope.

**Stereo.** The headphone / line output is stereo: chorus and reverb are wide, ping-pong echo bounces between
the sides, hats and percussion of the drums sit slightly off-centre. The built-in speaker plays both sides mixed.
**Stereo width** (Output; app: next to the equalizer) narrows it, 0 % is mono.

**Equalizer** (**Output** on the device; classic app: Settings; new designs: Output): low
(below 180 Hz), mid (1 kHz), high (above 4.5 kHz), each ±12 dB. It works on everything that
comes out, including the drums. Useful to adapt to the speaker.

## 8. Rhythm: arpeggio, repeat, patterns

- **Arp** Up / Down / Up-down / Random plays a chord built on the hand's note, one note per step.
  **Chord**: Major, Minor, Major 7, Minor 7, Dominant 7, Sus4, Power, Octaves, and for dark music Diminished,
  Diminished 7, Augmented and Cluster (minor 2nd + 5th).
- **Repeat** plays the hand's own note again and again.
- **Note value**: how long a step is (1/1 to 1/32, also triplets).
- **Pattern**: up to 16 steps. In the app, choose a layer and tap the steps:
  - *Notes*: which steps play (the others are rests)
  - *Accent* (A): louder and brighter
  - *Slide* (S): the note glides in from the one before without a new attack, like a 303.
    As soon as one step has a slide, only those steps glide.
- **Start**: immediately when the hand comes, or on the beat.
- **Note length**: how much of a step the note sounds.
- **Dice: new pattern**: a random 16-step pattern with accents and slides. If no arpeggio is running it switches Repeat on.

## 9. Drums and looper

Seven synthesized drums (kick, snare, hat, open hat, clap, perc, tom), five **kits** (Analog, Tight,
Soft, **Epic**: taiko-like big drums, **Horror**: heartbeat kick, long dark hits) and fourteen **styles** (House, Techno,
Hip hop, Rock, Breakbeat, Dembow, **Epic**, **Horror**, **Halftime**, **Trap**, **Cumbia**, **Jazz**, **Blues**, **Punk**;
Jazz and Blues swing by themselves). Always 4/4, at the shared tempo.
Fills run down the toms. Drums keep running when you change the sound, unless the sound brings its own:

**Drums with this sound** (Drums tab, saved in the preset): *Leave* keeps whatever runs, *On* switches the drums on
with the sound's **style** and **kit** whenever it is loaded (and off again when the next sound has *Leave*), *Off*
switches them off. The factory sounds Ostinato, Accelerando (Epic), Countdown (Halftime, Epic kit), Stalker (Horror)
and Nightmare Acid (Techno, Tight) bring their drums.

### Play modes
| Mode | The pitch hand | Theremin sound |
|---|---|---|
| **Loop + theremin** | plays notes as always | yes |
| **Sections** | height picks the part: low Intro, then Verse, Chorus, top Ending | no |
| **Air drums** | hover low (kick), middle (snare) or high (hat), then dip quickly to hit | no |
| **Layers** | height brings the drums in: kick → snare → hats → open hat and perc → extras | no |

- A new **section** starts on the next bar line; the display shows "NEXT BAR: ...". When the hand
  leaves, the current part keeps playing. **Ending** plays one bar of fill and a last hit, then
  the drums are silent until you choose another part.
- **Air drums**: let the hand rest for a moment, then move it down quickly by a few centimetres.
  A faster move is a louder hit. No pattern runs in this mode.
- **Snap hits to beat**: hits from air drums and the app's pads wait for the next sixteenth note.

### Controls
- **Density**: how much of the groove plays (see Layers).
- **Swing**: off-beat notes come later, up to a triplet feel.
- **Tone**: from dark to open. **Drum volume**: level of the drums alone.
- **Humanize**: every hit a little louder or softer, so the drums sound played, not repeated.
- **Pump**: the sound ducks on every kick and swells back (sidechain, like in house music); the drums stay.
- **Your own pattern** (app, Drums tab): a grid with one row per drum (kick, snare, clap, hat, open hat, perc, tom) and
  16 steps. Tap steps to switch them; the style becomes **Custom**. *Start from the current style* copies the style
  you hear into the grid. Command `drum copy` does the same.
- **Drum reverb**: how much of the drums goes into the reverb (snare, clap, hats, toms; the kick stays dry). Works
  with a dry sound too.
- **Fill**: a roll up to the next bar line (menu, app, or a button).
- **Pads** (app): tap each drum.

### The mod hand and the drums
**Drums → Mod hand** decides what the other hand does while the drums are on. It holds for every
sound preset.

| Setting | The mod hand |
|---|---|
| **Auto** | Sections: density · Air drums: tone · Layers: fill · Loop: the preset's own targets |
| Preset targets | never taken over by the drums |
| Density, Swing, Tone | controls that value; it stays when the hand leaves |
| Fill, Stutter | on while the hand is in the upper half |
| Density + fill | density, and a fill at the very top |

For more than one drum control at once, or your own zones, use the drum targets under Modulation.

### Looper
Records what you play and repeats it, so you can play on top of yourself.

1. Choose the **Loop length**: 1, 2, 4 or 8 bars.
2. **Record**. The display shows LOOP WAIT; recording starts on the next bar line (REC, red line) and stops
   by itself after the chosen number of bars. Then the loop plays (LOOP, green line).
3. Play on top, with the same or another sound: the loop keeps the sound it was recorded with.
4. **Overdub** adds what you play to the loop until you press it again. **Stop / Play** mutes the loop
   without losing its place. **Clear** forgets it. Pressing Record while it waits or records cancels.

Good to know:
- Both hands are busy, so put **Loop: record / overdub** on a knob press (app: Settings → Knobs).
- Switch the metronome or the drums on to hear where the bar starts.
- Recorded: the instrument with its effects, in stereo. Not recorded: drums and metronome, they keep running.
- At most 20 seconds; if the chosen length is longer at the current tempo, fewer bars are recorded.
- Change the tempo afterwards and the loop no longer fits: faster cuts its end off, slower leaves a gap.
- The loop is kept in memory only. It is gone after a restart.

## 10. The modulation hand

Up to three **targets** at once. Each has:
- **Min / Max**: the part of the target's range the hand covers (min above max turns it around)
- **Starts at**: the hand position where this target begins. Below it the target is left alone,
  so one hand can do different things at different heights.
- **Response** (device: **1 / 2 / 3 curve**): how the value follows the hand.
  - *Linear*: evenly.
  - *Slow start*: very little at first, most of the change at the end. Half way is only about 12 %.
    Good for volume, which then swells in naturally.
  - *Fast start*: most of the change at first, fine control at the end.

Targets: volume, drive, filter cutoff, resonance, reverb mix, echo mix, vibrato, octaver, tempo,
Hue brightness, glide, instrument decay, wavetable position, Leslie speed, filter LFO rate and
depth, drum density, drum swing, drum tone, drum fill, drum stutter, pulse width, noise, theremin
brightness, vowel, Plaits harmonics / timbre / morph, **chord**, **tension** (filter, volume, tempo and drum density at
once: low = calm, high = the sound as set), **rise speed** (Shepard), **ring frequency**, **Whammy** (the pitch-shift pedal). Or no target and only a MIDI CC.

The factory sound *Singing Monk* shows a monk on the display: mouth closed while silent, open while he sings, its
shape following the vowel (u small and round … a wide open … i wide and flat).

**Chord** builds the chord with the mod hand: low = single note, then fifth, triad, seventh chord, and at the top
seventh + ninth. With a scale the chords come from the key (on A in C major: A, A+E, Am, Am7, Am9); without a scale
from the chord type. Works on the synth instruments (IUNO, saw, wavetable …) and the struck instruments.

### Duo: two voices, one per hand

**Left hand** (Modulation tab, top): *Modulates* (everything above) or *Plays a 2nd voice*. Then the left hand plays its
own note on the same scale, key and range as the pitch hand (over the left sensor's range), and the targets above rest.
- **2nd voice**: Sine, Triangle, Saw, Square, Organ, Theremin, Quena, Pan flute.
- **Octave against the right hand**: −2 … +1 (−1: the left hand plays bass).
- **2nd voice level**, **2nd voice release** (how long it sounds after the hand leaves).
Both voices go through the same effects. The display shows a chip **LEFT** with its note. Both sensors now measure
equally often, so the pitch hand reacts a little slower (about 15 instead of 21 readings a second). Not yet over MIDI.

**Hand leaves**:
- *back to base*: values return to where they were, over the **Return time**.
- *keep value*: values stay. The bar on the display stays too. When the hand comes back it is
  shown as an orange dot and nothing changes until it reaches the old position ("MOVE TO PICK UP"),
  so nothing jumps.

### Cycling envelope
An envelope that runs by itself, over and over: it **rises**, stays at the top for the **hold** time, **falls**, and
starts again (and from the top with every new note). **Amount** 0 = off. It moves the **cutoff** (up to 4 octaves,
switches the filter on), the **pitch** (up to one octave) or the **volume** (pulses). Device: **Modulation → Cycling env → Cycling env,
Cycle target, Cycle rise / fall / hold**; app: Settings, mod hand card; knobs: page CYCLE ENV. Saved with the preset.

### Pong (two hands)
Each hand moves the paddle on its side: hand higher = paddle up. The ball is served once both hands are over the
sensors; the first to 11 wins. While Pong runs, Turemin makes no sound of its own, only the Pong blips.
- **On the display:** **Games → Pong (two hands)**. Knob press = serve / new game, hold = back. The light rings show
  each player's points and flash on a hit.
- **On a computer (full screen):** open **http://turemin.local/pong** (or the board's address + /pong) in the same WiFi.
  Space = serve / new game, F = full screen, S = Turemin sound on/off. Locally the page also works in Chrome over USB.

**All games on a computer:** **http://turemin.local/games** shows a menu: 1 Pong, 2 Flappy Hand, 3 Hand duel
(Esc = back to the menu). **The Turemin becomes the second screen:** its display lists the games, turn the menu knob
to choose, press to start the game on the big screen; while one runs it shows the game and both hands, press = the
game's button, hold = back to the list (hold on the list: show the sound again). In Pong and the duel Turemin is quiet (S switches it on), in Flappy Hand it plays.

### Flappy Hand
**Games → Flappy Hand.** Your pitch hand flies the bird, the Turemin face •U•: hand higher = bird up. Hold the hand over the sensor for a
moment to start; fly through the gaps, one point each, they come faster and get narrower. Turemin keeps playing
while you fly, so the bird sings the note of its height. Without a hand the bird sinks. After a crash: take the hand
away and back (or press the knob). The best score is kept. Hold the knob to leave.

### Hand duel
**Games → Hand duel.** Two players, one hand each, held **high** over the sensors. Then wait ... when the rings turn
green and the tone sounds, pull your hand **down** to the sensor: the first one down wins the round, the display
shows the reaction time. Moving before green gives the point to the other player. First to 5 wins. Knob press = new
game, hold = back. Reaction times are accurate to about 70 ms (the sensors measure about 15 times a second each).

### Ski (beware the yeti)
**Games → Ski.** The pitch hand steers (hand higher = to the right, middle = straight on), the other hand is the speed:
closer to its sensor = crouch = faster, no hand = slow. Trees and rocks throw you over, between the flags of a gate you
get 20 m extra, a ramp makes you jump over everything. After 2000 m the yeti comes down the slope behind you, and it
always gets you in the end: how far do you get? While skiing Turemin plays the snow, louder and brighter the faster
you go, and a heartbeat when the yeti is near. The best distance is kept.

### Rocket landing
**Games → Rocket landing.** The pitch hand is the thrust: closer to the sensor = more thrust, and Turemin plays it, so
you hear the engine. The other hand turns the rocket (higher = to the right). Land on the green pad slowly and upright
(the speed turns green when it is safe). Every level the pad gets smaller and the wind stronger; three rockets.
Points: 100 × level + fuel left. The best score is kept.

On a computer both games are in the menu of **http://turemin.local/games** (4 and 5).

### Game sounds
Every game switches Turemin to its own **signature sound** and gives it back when you leave (nothing is saved while
a game runs): Pong Marimba (every hit a note, higher at the top of the paddle), Chip Bird (Flappy Hand, always in key),
Western (the duel's twang), Alpine Bells (gates and every 500 m in Ski), Rocket Engine (the thrust), Bandito Bass (the
march of Space Banditos), Saloon Keys (Cold Beer). On a computer the page does the same; S mutes Turemin.

### Space Banditos
**Games → Space Banditos.** After the arcade classic Space Invaders: your ship (the Turemin face) moves left and right
with the pitch hand (higher = right). To fire, lower the other hand towards its sensor; keep it low and it fires again
as soon as the shot is gone (one shot at a time, like the original). The banditos march sideways and one step down at
every edge, faster the fewer are left, and so does the bass march. Hide behind the four bunkers (they crumble), hit the
sombrero UFO for 50 – 300 extra points. Three ships; every cleared wave starts lower and faster. The best score is
kept. On a computer: **turemin.local/games**, game 6.

### Cold Beer
**Games → Cold Beer.** After the arcade game Ice Cold Beer: a bar lies across the screen and each hand lifts one end
(hand higher = that end higher). The ball, the Turemin face, rolls along the bar whichever way it slopes. Carry it up
past the holes and drop it into the **blinking, numbered hole**; any other hole swallows the ball. Then lower both hands
so the bar comes down and picks up the next ball. Ten holes, each higher than the last; three balls. Every hole is worth
100 × its number plus the bonus that counts down while you play. The light rings show how high each end is. Knob
press after the end = new game, hold = back. Sound: Saloon Keys, and the ball rumbles while it rolls. On a computer: **turemin.local/games**, game 7 (Space = again after the end).

### Alles1 mode (party, archived)
Archived since firmware 1.16: it is no longer in the menu, but still built in and can be switched on with the command
`alles1 on` (USB or app console). A separate mode for the party *Alles1 – der multidimensionale Trip*. Nothing of it shows in the normal Turemin, and
nothing of the normal Turemin is changed by it: `alles1 on` keeps your current sound aside and switches
over; **Party → Leave Alles1** (press twice) brings your sound back. Your presets are never touched.
- The menu has only three parts: **Portal** (Portal, Sound, Volume), **Games** (the party games first, the others
  under ▸ Classics), **Party** (Scanner, Attract screen, Max volume, ▸ Display & light: display brightness, light
  brightness, standby glow; Connect phone, Leave Alles1).
- **Portals**: Check-in, Ecstatic Dance, Upper Class Disco, Matriarchat, Anarchy, Alles ist eins. Each changes the
  display and light-ring colours, dresses the Turemin face (police cap, feathers, sunglasses, crown, sombrero, halo)
  and has four sounds of its own (Portal → Sound).
- **Attract screen**: when nobody has played for 45 s the costumed face asks "PLAY ME", and the portal's sound comes
  back (whatever the last guest turned is undone).
- **Party games** (Games, and at turemin.local/games, which then lists only these in the portal's colours):
  - **Portal Runner**: fly through the rings, the pitch hand is your height, the other hand close to its sensor = boost
    (double points). Every 8 rings the next dimension; three lives.
  - **Check-in (Form 27b)**, **Space Banditos**, **Cold Beer**, **Tick**, **Do Not Touch**, **Flappy Hand**, **Hand duel**.
  - **Police vs Banditos**: two players, left hand the police, right hand the banditos. Both ships fire by themselves,
    dodge with your hand; first to 5.
  - **Disco Floor**: on every beat a row of the floor lights up, be there with the pitch hand (low / middle / high).
  - **Diva Mode**: the Turemin sings a phrase, you play it back (the notes snap to a pentatonic scale); longer every
    round, three tries.
  - **Portal Scanner** (check-in, German texts): the guest holds a hand still over either sensor (two guests: one hand
    over each sensor = pair scan with "Reise-Kompatibilität"). A gauge at each screen edge shows the hand's height: the
    scan starts only when the marker is green (inside the readable zone, roughly 8–26 cm). Only the scanned hand is
    drawn (both for a pair), under a scan line with made-up readings; the light ring of each scanned hand fills up like
    a loading bar; then about 70 % **green** ("ZUGANG GEWÄHRT", group and dimension) and
    30 % **red** ("ZUGANG VERWEIGERT" / "DOWNGRADE", waiting time), each with a random line, on a full green or red screen with the logo. For the controller: knob 1 =
    the next one green, knob 2 = the next one red (a small dot in the corner shows it), knob 3 = today's count,
    knob 4 or menu knob press = next guest.
  - **Scanner: boarding** (Party → Scanner = "boarding", for the entrance): nobody is turned away. Two guests, one hand
    each: one gets **FIRST CLASS** (gold), the other **ECONOMY** (blue), each on their half of the screen with a line and a
    seat; the light rings show the same colours. The controller decides with the knobs: knob 1 = the left guest gets
    First, knob 2 = the right one, knob 3 = chance again (and today's count), knob 4 = next guest; a gold dot in the
    corner shows the side. A single guest gets one class for the whole screen. "classic" = green / red as before.
  - The **Portal Scanner** also runs in the browser (turemin.local/games, first in the Alles1 list) for a big screen:
    same zone, texts and controller knobs; on the keyboard G / R = next one green / red (boarding: ← / → = that side gets
    First, Z = chance), T = today's count, B = boarding on/off, Space = next guest. The page follows the Turemin's mode.
  - **Mandala**: no winner. Slow, smooth hands make the mandala grow; 90 s, then your harmony in %.
- The Turemin's display is the second screen as usual; in Alles1 mode it lists the party games.
- **Locked for guests:** while Alles1 is on, phones and browsers in the Turemin WiFi can only play (games, highscores),
  not change sounds or settings; that is done on the Turemin itself (menu) or over USB.
- Over USB: `alles1 on|off|idle`, `set portal 0-5`, `set a1sound 0-3`.

### Highscores
Every game except Pong keeps its **ten best** on the Turemin (the browser games use the same tables). A good enough
result asks for your **three letters**: turn the menu knob for the letter, press for the next one (knobs 1–3 turn their
letter directly, knob 4 = done); in the browser type them or use the Turemin's knob. Then the **Hall of Fame** shows
until you press. Hand duel counts your fastest reaction (ms), Do Not Touch and Form 27b the seconds you needed (lower
is better), Ski the metres. Before an event: `hs clear all` over USB empties all tables.

### Three sarcastic games: Tick, Do Not Touch, Form 27b
In the spirit of Undertale: the characters talk in a box at the bottom (it types itself, with a blip per letter), and
they have opinions about you. The menu knob or **Space** (computer) shows the whole line / goes on; while these games run
the **four knobs** are the game's buttons. On a computer: **turemin.local/games**, games 8, 9 and 0.
- **Tick (the metronome)** – Games → Sarcastic → Tick. Tick clicks; **hold the mod hand high and bring it down to its sensor on every
  click** (like hitting a drum), the green arrow shows when. Eight practice clicks first, then it counts. The pitch hand moves your
  red heart in the box: dodge the notes Tick throws (five hearts). Tick gets faster, its pendulum lies for a while
  (trust the click), and it comments on how late you are. Win by keeping time until Tick is at 0 %, or, when it asks,
  by **doing nothing**: no hands for six clicks.
- **Do Not Touch** – Games → Sarcastic → Do Not Touch. The Turemin does not want to be played. Coming close annoys it (and it plays
  wrong notes on purpose). **Knobs 1–4: Compliment, Apologise, Bribe, Ignore** (or turn the menu knob and press). Find
  out what works when, until it trusts you and plays a song by itself. Watch out for its updates.
- **Form 27b** – Games → Sarcastic → Form 27b. A clerk. Read what the clerk says (nothing happens until you had time to), then put the
  pitch hand over its sensor: the queue starts and you stay in it while the hand is there (take it away for a second and
  you get a new number; the queue waits until the hand is back), pick three letters of your name with the hand height (confirm: other hand low, a knob or the
  menu knob), enter your age, and get the stamp by holding **both hands perfectly still**.
Game sounds: Wood Tick, Sulky Theremin, Office Beep.

## 11. Tempo, metronome, MIDI clock

One tempo for arpeggio, drums, metronome, tempo-synced tremolo and filter LFO.
- **Global tempo** (device: Sound → Arp & tempo and Drums+Loop; app: Tempo & metronome; on by default): the tempo
  stays when you load another preset or change the instrument. Off = each preset brings its own tempo.
- Set it as a number, or tap it (app or button).
- **Metronome**: click, wood block or beep; beats per bar; accent on the first beat.
- **MIDI clock out**: sends clock, start and stop to USB and the MIDI jack.
- **Follow clock**: takes tempo and beat position from a clock arriving over USB-MIDI.

### Playing the Turemin from a keyboard (MIDI in)

A MIDI keyboard (e.g. Arturia MiniLab 3) can play the Turemin's sound, with or without a computer.
- **Without a computer:** set **Output → MIDI → USB port** to **keyboard** and restart the Turemin. The USB-C port then
  works like a computer's. The Turemin cannot power the keyboard, so use a **USB-C hub with its own power input (PD)**:
  power supply → hub's power input, Turemin → the hub's cable, keyboard → a USB port of the hub. The display says
  "<keyboard> connected". In this mode the Turemin is no USB-MIDI device for a computer (the MIDI jack still sends),
  and the software update check may fail for lack of memory: switch back to **computer** for updates over the app.
- **Through a computer:** keyboard and Turemin on the Mac, in your DAW route the keyboard's track to the MIDI output
  "Turemin" (Ableton: MIDI To → Turemin).
**Output → MIDI → MIDI in (keyboard)** (on by default, app: MIDI card):
- **Keys** play the current sound, one note at a time; the last key pressed wins. Legato glides like the hand, a
  detached key strikes anew. While a key is down the keyboard plays, not the pitch hand. The chip **KEYS** shows it.
- **Pitch bend**: **Bend range** in semitones (default 2).
- **Mod wheel** (CC 1) works like the mod hand: the same targets, zones and curves (Modulation menu).
- **Sustain pedal** (CC 64) keeps the last note.
- **Pads on channel 10** play the drum sounds (General MIDI notes: 36 kick, 38 snare, 42 hat, 46 open hat, 39 clap, toms),
  also with the drums switched off.
- **MIDI in channel**: all channels (default) or one; channel 10 is always the pads.
Velocity does not change the sound yet. With USB-MIDI on, the Turemin also sends the notes it plays back out: do not
route that output back to the Turemin.

### Backing track: bass, chords and drums to play along with
**Drums+Loop → Backing track** (also under Sound; app: Drums tab, card "Backing track"). **Backing on** starts bass and
chords in your key and tempo together with the drums (switched on if they were off; off again when the backing stops),
and you play the melody with your hand. The scale is set to the pentatonic that fits the progression (major or minor),
so every note sounds right; change it afterwards if you like.
- **Progression**: Pop (I–V–vi–IV), 50s (I–vi–IV–V), Jazz (ii–V–I), Blues (12 bars), Andalusian (i–♭VII–♭VI–V),
  Epic (i–♭VI–♭III–♭VII), Reggae (I–IV–V–IV), Minor (i–iv–♭VII–♭III) and **Surprise**: a progression that keeps
  changing, built from the chords of the key (and a few borrowed ones) the way songs like to move. **Surprise me**
  starts a new one right away (game controller: the Capture button).
- **Chord sound**: pad (long chords), stabs (in the rhythm of the drum style), arpeggio, or off (bass only).
- **Chord length**: half a bar, one bar or two bars per chord (blues: always one).
- **Backing bass** on/off, **Backing volume** (the drums keep their own volume).
- **Style** sets the drums and the rhythm of bass and stabs (rock/punk eighths, jazz/blues walking bass, cumbia, bossa
  ...). **Key** and **Tempo** are the same as everywhere.
- **Follow chords**: the pitch hand snaps to the notes of the chord that plays: hard to play a wrong note.
- The play view shows the chord now and the next one ("Am > F"). In a jam every Turemin with the same progression is on
  the same chord.

### Jam: playing together

Several Turemins in the same WiFi play in time and in the same key. Each one still plays its own sound through its
own speaker; what they share is the tempo, the beat and the harmony.
1. All Turemins in the same network: your home WiFi, or the others join the WiFi of one Turemin.
2. On one: **Sound → Jam → Jam → lead** (also under Drums+Loop → Jam; app: Tempo → Jam → Lead).
3. On the others: **Jam → join**.
4. To leave the jam: **Jam → off**.

The joining Turemins take over the leader's tempo, beat position, beats per bar, key, scale and transpose. Their
arpeggio, drums, metronome and looper then run on the same beat. The chip **JAM 3** shows how many Turemins are
playing together, **JAM ?** means joined but no leader heard yet. If the leader goes away, the others carry on at
the last tempo. A MIDI clock (Follow clock) wins over the jam.
Change the tempo (**Jam → Tempo**), the key or the scale on any Turemin in the jam: it goes to the leader and all of
them follow. If two Turemins start leading at the same time, one of them joins the other by itself.

**Session guide**: when a jam starts (menu, app or the *nearby* card), the display asks step by step: **Your role**
(*Free*: nothing changes; *Lead*: single notes, a guitar gets drive; *Chords*: chords from the scale; *Bass*; *Voice*:
choir; *Drums*: this Turemin plays the drums), then on the leading Turemin **Music style** (Rock, Punk, Blues, Jazz,
Cumbia, House, Hip hop, Techno, Dembow, Breakbeat, Halftime, Trap: sets the drum style, tempo, key and scale, or
*Keep as it is*), **Tempo**, **Key**, **Scale**, then **Instrument** (a suggestion for the role) and **Auto jam**.
Turn to change, press for the next step, hold to go back (on the first step: skip). The music style travels with the
jam. As soon as a Turemin with the role *Drums* is in the jam, the others (except *Free*) switch their drums off.
**Jam → Session setup** opens the guide any time, **Jam → Guided start** switches it off, **Jam → Role** sets the role.

**Auto jam** (**Jam → Auto jam**, app: Tempo → Auto jam): *answer* (call and answer, below), *play along* and *swap*.
*Play along*: every Turemin plays its role all the time over a chord progression that fits the style (blues: 12
bars, jazz: ii–V–I, rock, punk, cumbia and the rest their own); *Bass* plays bass lines, *Chords* plays chord
rhythms (cumbia off-beats, jazz Charleston, punk eighths …), *Lead*, *Voice* and *Free* play new tunes, *Drums* the
beat. *Swap*: like *answer*, with a new instrument on every own turn; your instrument comes back when you switch it
off. While auto jam runs, the drums switch between verse and chorus, change their density and often play a fill in
the last half bar of a turn.

*Answer*: call and answer. The Turemins take turns: one
plays a short phrase by itself, the next one answers it, then the next. An answer takes up the phrase it heard: the
same rhythm mirrored, the same a step higher or lower, an echo of its end, or a new tune on its rhythm, sometimes a
contrast with its own rhythm. Every phrase stays in the key and scale and ends on the root. **Phrase length** sets
the bars per turn (1–4, default 2). Switch auto jam on for every Turemin that should take part (the jam itself on
lead or join). Alone (no jam, or the only one with auto jam) it is *me, then you*: it plays a phrase, then the next
phrase is yours; play something with the pitch hand and it answers you. A hand over the sensor always wins: while
you play, the Turemin does not, and what you play becomes the phrase the next one answers. The chip shows
**AUTO PLAYS**, **AUTO LISTENS** or **YOUR TURN**. Auto jam is off after a restart.

**Find Turemins** (Sound → Jam → Find Turemins, app next to Jam, on by default): a Turemin notices others.
When another one is in the same WiFi, the display says *"I sense another Turemin nearby…"* with its name: press
the knob to jam (you follow if it already leads a jam, otherwise you lead), turn to say not now. When you start
leading this way, the other Turemin shows *"Turemin-XXXX invites you to jam!"*: press to follow, turn for not now.
A jam always starts off after a restart. Without a home
network it also looks for the WiFi of other Turemins every few minutes (only while no phone is connected and
nothing plays) and offers to join it; that works when both Turemins have the same WiFi password, otherwise it
says the WiFi is locked.

## 12. MIDI, OSC, Hue

- **USB-MIDI**: connect the second USB port to a computer; the device is called "Turemin".
  Notes (also from arpeggio and hold), pitch bend in continuous mode, the hands as CC.
  Chords and drums are not sent.
- **MIDI jack**: the same on a 3.5 mm TRS jack, **Type B** (works on its own, also with USB-MIDI off) (like Arturia and Novation): a plain stereo jack
  cable goes straight into a MicroFreak. For a synth with a 5-pin DIN socket use a Type B adapter (e.g. the one
  that comes with Arturia synths); Type A adapters do not work.
- **Checking the cable**: the command `midi test` (USB cable or app console) plays C4 E4 G4 C5 on the MIDI
  channel, over USB-MIDI and the jack, without playing the sensors.
- **Internal sound** off = MIDI only.
- **OSC**: hand positions, note and beat over WiFi, e.g. to Resolume (app: Settings → Experimental features → OSC).
- **grandMA3** (app: Settings → Experimental features → grandMA3 (OSC); on the device: Device → Experimental → grandMA3). The hands move two
  executor faders on an MA3 console or MA3 onPC over the network:
  - **Left sensor (SL)** → the fader set as "Fader for SL" (default 201), **right sensor (SR)** → "Fader for SR"
    (default 202). Hand higher = fader up, 0–100 %. A hand that leaves keeps its fader where it was.
  - **Key while playing** (optional): that executor's key is pressed while the pitch hand is there and released
    when it leaves, e.g. for a flash or a temp cue.
  - Enter the **console IP** (the console or the onPC computer), the **port** and the **prefix** exactly as on
    the console, and the **page** of the executors (0 = whatever page the console shows).
  - On the console: Menu → In & Out → OSC → **Enable Input**; a line with the same port and prefix,
    **Receive = Yes**. Put e.g. a dimmer master on executor 201 and a color sequence on 202.
  - **Test** sets both faders to 50 % once, to check that the messages arrive.
  - If the console ignores the values, switch **Values** to *Whole numbers*.
  - The board and the console must be in the same network (the home network, or the console joins the
    Turemin WiFi).
- **Philips Hue** (app: Settings → Philips Hue; device: Device → Light → Philips Hue). Once: **Find bridge**, press the button on the bridge,
  **Pair**. Then choose a **room**, a zone or **All lights**, and switch **Lights** to *Follow the music*.
  What the hands do:

  | Mode | Lights |
  |---|---|
  | Note color | every note has its color; full brightness while you play |
  | Color | the pitch hand's height turns the color wheel |
  | Brightness | the pitch hand's height is the brightness (near = bright), in a fixed color |
  | Both | the pitch hand sets color and brightness |
  | Two hands | left sensor (SL) = color, right sensor (SR) = brightness, higher hand = brighter; a hand that leaves keeps its value |

  With a room, every lamp gets its own command (about 10 per second in all, so many lamps react slower).
  **All lights** sends one command for all lamps, at most once per second.

## 13. Setup: calibration, sensors, volume limit

- **Calibrate left / right** (Device → Sensors): move the hand slowly from the closest to the farthest point for
  four seconds. This sets the playing range of that sensor.
- **Pitch hand** (Device → Sensors): which sensor plays the notes.
- **Sensor speed** *fast*: less delay, slightly more jitter.
- **Sensitivity** *low / mid / high* (default mid): high uses the sensor's long-range mode and reaches further
  (a little more jitter, more sensitive to bright daylight); low ignores weak echoes, steadier but shorter reach.
- **Ignore below (mm)**: readings closer than this count as "no hand" (default 30). Raise it if a sensor shows a hand although none is there, e.g. because of a cover window.
- **Volume limit** (Output): the volume can never go above this, whatever the encoder, the app or the mod hand does.
- **Display brightness** (Device → Display); the display can be switched off in the app.
- **Appearance**: *dark* (black background) or *light*. One setting for the display and the app
  (device: **Device → Display → Appearance**; classic app: Settings → Display, lights & personality; new designs: Device → Display & board).
- **Play view** and **Wave in menu**: the moving pictures on the display (see section 3), same places.

### Report a problem
App: **Settings → Report a problem**. Write in a few words what happened (and details if you like), press **Collect the
report**: the Turemin adds its version, memory, the settings that differ from the defaults, its log since the start and
the last lines before a crash or restart. The whole text is shown; nothing leaves the device before you press **Send to the
Turemin team** (needs internet: your home WiFi, not the Turemin's own). Without internet: **Copy** or **Save as file**.
Your home WiFi name is replaced by `<home-wifi>`.

## 14. Software updates

The board looks for a new version when it joins the home WiFi. An orange dot shows that there is one.

**What's new:** after an update the Turemin shows once what is new when it has started (turn = scroll, press = close).
New menu entries carry a small **orange dot** (also on their submenu and section) until you have pressed them once.
- On the device: **Device → Software update**, read what is new, press to install.
- In the app: **Settings → TureminOS**.

The sound is muted during the update. If a new version does not start properly, the board goes
back to the previous one by itself. Updates need the home network (internet), not the Turemin WiFi.

## 15. If something is wrong

| What you notice | What to do |
|---|---|
| No sound | Check **Volume**, **Volume limit**, MUTE and **Internal sound**. In a drum solo mode the theremin is silent by design. |
| Sound stutters, or **CPU 9x%** on the display / a bar in the app | Too much runs at once (amber from 85 %, red from 95 %). Switch something off: the drums, an effect (Shimmer, Voice, Phaser, Wah, Crusher), unison or the equalizer. |
| Pitch jumps or the hand is not seen | Calibrate the sensor. Bright sunlight and shiny surfaces above the sensors disturb them. |
| Speaker chops and crackles, headphones are clean | The speaker amp shares its signal lines with the line-out. Give it its own output: wires to GPIO 41 / 42 / 2 and the setting `i2s2 1` (restart). |
| The mod hand does nothing | If no target is set, the play view says **LEFT HAND: NO EFFECT SET**; press the menu knob and it opens **Modulation → Target 1**, turn to choose. Otherwise: **Modulation → Mod hand** on? With drums on, check **Drums → Mod hand**. |
| An orange dot instead of the mod bar moving | Keep mode: move the hand to the old position to pick the value up. |
| Phone cannot join the Turemin WiFi, or the app does not load | Update to v1.7.7 or later (earlier versions had two faults here). Then: forget the network on the phone and join again with the QR code. If the board was set up for a home network that is out of reach, it now leaves the Turemin WiFi alone after 30 s. |
| Phone does not find the app | Scan the QR codes under **Device → Connect phone**, or open `http://192.168.4.1` in the Turemin WiFi. |
| Everything sounds wrong | **Classic sound** brings back the plain theremin. |
| Volume changes by itself, small dropouts | Plug the second USB cable into a computer or remove it; a loose cable picks up noise. |
