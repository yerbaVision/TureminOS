# Changelog

What is new in each firmware release. The section of a version is shown in the app
(Settings → TureminOS → What's new) before installing, and becomes the GitHub release text.
This text is public: no personal details. Keep lines short (the board sends them line by line).

## v1.17.4
- App on the iPhone: typing in text fields works again (e.g. the WiFi password).
- TureminOS is open source (GPL-3.0): the code of the firmware and the app is on github.com/yerbaVision/TureminOS.

## v1.17.3
- App: the live picture of the display (Remote) runs only after "Show the display", for 2 minutes: less load on the Turemin.
- App shortcuts: "Keep note when the hand leaves", "Dive when the hand leaves", duo, chords, backing track and more effects.
- App on the iPhone: the keyboard no longer pops up by itself (text fields wait for your finger).
- Board V2: a computer or USB-C charger plugged in while the Turemin runs is recognised and charges (within a few seconds).

## v1.17.2
- Three instruments have new names (same sound): Rhodes is now "Rouds", Hammond is "Jamond", Moog is "Mogg".
- Tutorial: "Tutorial on next start" (was "at startup") shows it once on the next start; it never started before.
- Tutorial: hands and knobs only make sound once their lesson comes; the knobs lesson says what to do step by step.
- Tutorial: in the drums lesson the other hand opens a filter; the phone page shows the address and how to keep the app.
- App on phones: the sensor cards, the remote and the tab bar fit the screen again.

## v1.17.1
- Device > Reset: "Reset settings" (sounds and WiFi stay) or "Factory reset" (erases everything, the Turemin starts like
  new). Both ask for a second press. In the app: Settings, Defaults / Factory reset.
- Tutorial: the "Your phone" step also shows the WiFi name and password as text (to join by hand), the last step shows a
  QR code to the user guide (turemin.com/guide). Device > Connect phone shows the password too.
- Pairing in the home WiFi: a phone there first sees the app as "view only". Tap Pair, type the 4-digit code from the
  Turemin's display, and it can change everything (it stays paired). In the Turemin's own WiFi nothing changes.
  Device > Forget paired phones removes all paired phones.
- The display picture in the app (Remote) only shows on paired phones.
- App: new "Games" tab: play the hand games in the browser of your phone or computer.
- Problem reports: very long logs are shortened before sending.
- The Turemin's software has a name: TureminOS. The app (Settings → TureminOS), the About page and turemin.com/flash use it.
- Sound > Save sound: store the sound right on the Turemin. Press, turn to a slot (the loaded preset comes first, then
  empty slots), press. A slot with another sound asks once ("Press again to replace"). The name stays; rename it in the app.
- Presets are guarded: the Turemin also keeps the list of its presets in a crash-safe memory. If a crash ever damages
  the file system and presets go missing, they are searched in the flash and put back into their slots at the next start.
- Fixed: in USB keyboard mode a crash while saving a preset (e.g. installing a sound pack) could make presets disappear.
- Problem reports include a summary of the last crash, so it can be traced.
- Fixed: the orange "new" dots of menu entries you had already used came back after an update.
- Updates are signed: the Turemin only installs a new version from the internet when it carries the Turemin release
  signature, so nobody else can push firmware onto it.

## v1.17.0
- Main board: the right sensor is the pitch hand, from the first start and after a reset to defaults. You can still
  change it: Device > Sensors > Pitch hand.
- Help tips: stay on a menu entry for a second and the bottom line explains it (English, Deutsch, Español).
  In the app: hover a setting or press and hold it. Switch: Device > Display > Help tips.
- Global tempo and Global key (on by default): tempo, key and scale stay when you load a preset or change the
  instrument. Switch them off to let every preset bring its own (Sound > Key, Arp & tempo, Drums+Loop; app: Tempo, Key).
- Device > Display > Language: change the language any time (English, Deutsch, Español).
- Tutorial: press knob 1 (the left small knob) to go back one page.
- Tutorial: a small map of the knobs at the bottom shows which knob to press or turn.
- Tutorial: a new step shows the menu, its sections and what you find in them.
- MIDI in: a keyboard (e.g. over a computer) plays the Turemin: keys, pitch bend, mod wheel as the mod hand, sustain,
  pads on channel 10 play the drums. Output > MIDI > MIDI in (keyboard), channel, bend range.
- USB port: keyboard (after a restart): a USB-MIDI keyboard plays the Turemin without a computer, through a USB-C hub
  with its own power supply.
- Holding the big knob in the play view opens the pedal board. Choose another action: Device > Knobs > Menu knob hold
  (the same list as the knobs, plus "Pedal board" and "Preset browser").
- Jam has its own menu: Sound > Jam and Drums+Loop > Jam (jam on or off, tempo, Find Turemins). Jam > off leaves.
- Jam: change tempo, key or scale on any Turemin in the jam, and all of them follow.
- Jam: if two Turemins start leading at the same time, one of them joins the other on its own.
- Auto jam (Sound > Jam > Auto jam): Turemins take turns playing short phrases by themselves and answer each other.
  Alone it plays a phrase, then it is your turn, and it answers what you played. Phrase length: 1 to 4 bars.
- Light mode "Drums": the rings play along with every drum hit (kick, snare, hats, crash, toms).
- New drum styles: Cumbia, Jazz (swung ride), Blues (shuffle) and Punk.
- Jam session guide: starting a jam asks step by step for your role (free, lead, chords, bass, voice, drums), and
  on the leading Turemin for the music style, tempo, key and scale, then instrument and auto jam. Jam > Session setup
  opens it any time, Jam > Guided start switches it off. The music style travels with the jam.
- Auto jam "Play along": every Turemin plays its role all the time; bass lines and chord rhythms follow the style
  over a shared chord progression (blues: 12 bars). "Swap": answers with a new instrument every turn.
- While auto jam runs, the drums change between verse and chorus, vary their density and play fills before a turn.
- One drummer: when a Turemin with the role Drums is in the jam, the others (except Free) switch their drums off.
- Device > Display > Start sound: none, chime, the new hero fanfare (a power-chord riff) or own: a short melody that
  is sent to the device and stored there (command startmel).
- Low battery: a red "!" next to the battery at the top instead of the BATTERY chip.
- Language is now also directly under Device > Language, and at the top of the app's Settings.
- New app layout: a clean dashboard. Sections Play, Sound, Drums, Effects, Modulation, Settings (on the phone at the
  bottom), and the topics of each section on the left: tap one to jump to it. Play is the start page: both hands,
  playing range, presets, the remote and the game controller.
- Report a problem (app: Settings): describe it in a sentence, the Turemin adds its version, memory, changed settings
  and its log (also the last lines before a crash). You see the whole text first, then send it, copy it or save it.
- WiFi icon at the top right of the play view: green with 1 to 3 bars = home WiFi, grey = only the Turemin's own
  WiFi (a blue dot: a phone is connected to it), struck through = WiFi off.
- Drums, backing track, metronome and clicks keep their volume when you change the sound (before, a loud preset
  turned them down too).
- Only the 2.8" display is supported: the setting "Display type" is gone. Fixed: after a reset of the settings the
  display could stay white.
- Fixed: the update check could fail while you played ("connection refused"), and the free memory got very low.
- Fixed: on devices with a battery, the line under the sound name (instrument, scale, tempo) ran off the right edge.
- What's new: after an update, the Turemin shows what is new once it has started. New menu entries carry a small
  orange dot until you have used them once.
- Pitch hand leaves (Sound > Notes): "keep note" lets the last note sound on when your hand leaves, until it comes back.
- Pitch sweep (Sound > Pitch sweep): the pitch runs up and down through the whole range by itself, in the steps of
  the scale or sliding. Amount (100 % = the whole range, the hand only plays), speed or in tempo, shape (up-down,
  smooth, up, down, random). The mod hand can control amount and speed.
- Game controller: Device > Help > Game controller (or the Home button on the controller) shows what every button
  does, pressed buttons light up. The app shows the same picture and the controller works on every page of the app.
- Backing track (Drums+Loop > Backing track, also under Sound): bass and chords play a chord progression in your key and
  tempo, with the drums, and you play the melody on top. Progressions: Pop, 50s, Jazz ii-V-I, Blues, Andalusian, Epic,
  Reggae, Minor and Surprise (a new progression all the time, "Surprise me"). Chord sound pad, stabs or arpeggio, chord
  length, bass on/off, volume. "Follow chords": your hand snaps to the notes of the chord. The scale is set to fit.
- Game controller motion (Chrome on a computer): tilting the controller moves an effect (Whammy, filter, vibrato,
  echo, reverb, pitch sweep).

## v1.16.2
- Fixed: the app stayed on its start logo in v1.16.0 and v1.16.1 (an error in the new colour slider).
- App: Shortcuts, a full-screen grid of big buttons with icons for live playing (4, 6, 8, 9 or 12); choose what each
  one does (hold, freeze, pedal board, drums, effects, next sound, looper ...).
- Tutorial: it asks for your favourite music. There is a right answer.
- Tutorial: the volume step uses the volume wheel (with an arrow to it), new steps for the four knobs (with an
  arpeggio playing) and for connecting the phone (QR code), sound icons, scanner sounds, texts stay longer to read,
  and at the end the logo says welcome.
- "More tricks" (Device → Help): a second tour for hold, freeze, whammy, the looper, the pedal board and the games.

## v1.16.1
- More free memory for WiFi: the app, WiFi and the update check stay responsive under load (on some devices the
  update check failed for lack of memory).

## v1.16.0
- New pedals: Whammy (pitch shift up to two octaves, the mod hand is the expression pedal), ring modulator
  (metallic sci-fi tones, the mod hand can play the carrier) and Freeze (hold the sound of this moment as a drone,
  also as a knob press action).
- WiFi off: Device → WiFi switches the radio off completely (stays off after a restart).
- Each light ring has its own colour (pitch ring, mod ring): a colour wheel on the device, a colour slider in the app.
- Jam invitation: when another Turemin starts a jam, yours asks "Turemin-XXXX invites you to jam!". A jam no longer
  survives a restart.
- When the mod hand drives nothing, the display says "Left hand: no effect set"; a press of the menu knob opens Target 1.
- With a picture of the sound, the mod hand's targets sit beside the left gauge instead of on the picture.
- Sensor sensitivity low / mid / high (Device → Sensors, app Settings): high reaches further.
- Default playing range of both hands 30-400 mm; calibrating a hand never sets the far end beyond 600 mm.
- Knobs 1-4: finer steps (1 % per detent) that glide to the new value, no audible steps when turning.
- Main board V2: knobs 1-4 turn the right way (clockwise = more) and no longer skip detents while a sensor is unplugged.
- With the volume wheel on, turning the menu knob in the play view browses the presets.
- More free memory for WiFi: the update check only runs when needed (fewer web/WiFi hangs).
- Display backlight dimmed without flicker. Battery gauge hidden when no battery is fitted.
- The Turemin's comments (personality) are off by default (Device → Display → Personality).
- Command "sensdiag": signal and ambient light of both sensors, to spot a weak or broken sensor.

## v1.15.0
- New instrument "IUNO": saw and pulse at once, a sub square, pulse width modulation, a 4-pole filter
  and a high-pass. Factory sounds "IUNO Bass" and "IUNO Strings".
- Chorus type "IUNO I / II / I+II": the short bucket-brigade chorus of 80s polysynths, for any sound.
- Presets are safer: the file system of a set-up Turemin is never formatted on its own any more.
- Command "preset factory" brings back missing factory presets.
- Cleaner sound: most presets were distorted by the output limiter (scratchy tone). New gain staging: reverb level
  reduced, filter resonance compensated, and a smooth master compressor instead of constant limiting.
- Command "version": firmware, board and chip in one line (for the Turemin Tool in the browser).
- Sounds have a category (Theremin, Lead, Bass, Pads & strings, Keys, Bells & mallets, Organ, Voice, Rhythm & arp,
  FX & fun). Browsing presets on the device goes by category, the app groups them.
- Fixed: the IUNO instrument could not be chosen (it fell back to the xylophone).
- App tab "Remote": the Turemin's display live on the phone and its five encoders (menu knob and knobs 1-4) to turn
  and press by dragging and tapping.
- Fixed: after a restart a preset's name could show over a different sound.
- App: the settings of the three push buttons are gone (no Turemin has them any more); Settings → Knobs.
- Singing monk: note and tuner sit beside him.
- The singing monk: with the bass voice of the vowel filter (factory sound "Singing Monk") a monk sings on the
  display, mouth closed when silent, open while singing, shaped by the vowel.
- Battery: a red lightning bolt in the app and on the display while it charges (read from the battery voltage).
- Mod hand target "Chord": the hand builds the chord, from single note over fifth, triad and seventh up to
  seventh + ninth (from the key when a scale is set).
- Cinematic sounds: Braam, Abyss, Riser, Ostinato, Accelerando, Countdown and Endless Rise, in the new category
  "Cinematic". Ostinato and Countdown start their sequence right away; the mod hand builds the tension.
- New pedal "Amp": a tube-like gain stage with a speaker cabinet, Crunch or High gain, Gain and Tone (Effects → Drive).
- Click sounds in the menu (turn, press, back, end of the list), switchable; not while changing a sound's value.
- The knob row is always shown at the bottom of the play view (2.8" display).
- OSC, Philips Hue and grandMA3 moved to "Experimental" (Device → Experimental; app: Settings → Experimental features).
- The Alles1 party mode is archived (no longer in the menu; command "alles1 on" still works).
- Share a sound: Sound → Share this sound shows a QR code with the whole sound. Scanned with a phone, it opens in
  the app of a Turemin, which asks before loading it and offers to save it.
- Tutorial v2: the Turemin first gets to know you (language, nickname, generation, job, a "verify that you are
  human" hand scan) and comments on everything; bossa nova elevator music plays during the tour.
- Languages: the tutorial in English, Deutsch and Español (setting "lang"); the menus stay English for now.
- Each Turemin has its own WiFi name, "Turemin-" plus four characters (several in one room no longer clash).
- Find Turemins: "I sense another Turemin nearby..." when another one is in the same WiFi; press to jam. Without a
  home network it looks for the other's WiFi and offers to join it.
- Pedal board (Effects → Pedal board, 2.8" display): the effects as stomp boxes. The menu knob picks a pedal and
  switches it, knobs 1-4 set its four main values.
- Sound packs: turemin.com/packs, "Install" puts a pack's sounds into free presets through the app (Sound → Sound packs
  shows the QR code). First pack: Night Drive (six sounds).
- The menus in Deutsch and Español too (Language in the app): sections, rows and the hints at the bottom.
- Personality (Device → Display, off / mild / on): the Turemin comments now and then in a speech bubble, with your
  nickname, in English, Deutsch or Español.
- New sound "Plasma Blade": a humming laser sword that ignites, swings with the hand and retracts, with its own picture.
- Fixed: the Turemin could fall asleep (standby) while a note was playing.
- Security: the remote control connection and the screen picture only answer when the Turemin is addressed by its own
  name or address (protects against websites that try to reach devices in the home network).
- More free memory for the network (smaller web server task).
- Standby (Device → Display → Standby, default 10 min): the Turemin falls asleep, dims the display and turns off the
  rings. It leaves poops on the screen now and then; half a turn of a knob cleans one up. A hand or a press wakes it.
- Device → Coming soon: features on the roadmap (vocoder, sound packs, sampler, Bluetooth MIDI) say honestly that
  they do not exist yet, with a QR code to the roadmap.
- Drums: a tom (fills run down the toms), kits Epic (taiko-like) and Horror, styles Epic, Horror, Halftime and Trap.
- Drums can come with a sound: "Drums with this sound" (Leave / On with its style and kit / Off), saved in the preset.
  Ostinato, Accelerando, Countdown, Stalker and Nightmare Acid bring their drums.
- Drum reverb: the drums (without the kick) into the reverb, also for dry sounds.
- Drums: Humanize (every hit a little different), Pump (the sound ducks on the kick), style Custom with a 16-step grid
  per drum in the app ("Start from the current style").
- Horror sounds: Stalker (a creeping sequenced bass), Nightmare Acid (acid up a diminished seventh), Horror Theremin,
  Music Box (plays a warped minor melody by itself), Heartbeat (races with the mod hand), Whispers, Descent (falls forever).
- Arpeggiator chords: Diminished, Diminished 7, Augmented, Cluster (minor 2nd + 5th).
- Fixed: the Turemin restarted when the menu was opened (since there are 48 preset slots).
- New instrument "Shepard": an endless rise (or fall), with its own speed (Rise speed).
- Mod hand targets "Tension" (filter, volume, tempo and drum density together, low = calm, high = full) and
  "Rise speed" (Shepard).
- 48 preset slots (was 32).
- Every instrument and many sounds have a picture in the play view that moves with what you play (bars, tines,
  keys and strings light up, the bow strokes, the Leslie turns …); the background visual is left out then.
- New instrument "Kalimba": steel tines on a wooden box, with a kalimba on the display whose tine lights up and
  swings with each note. Factory sound "Kalimba".
- New instruments from the Andes: "Quena" (notched flute, all harmonics and breath) and "Pan flute" (stopped pipes,
  hollow and airy). Factory sounds "Quena", "Zampona" and "Charango" (the mandolin up high).
- Duo: the left hand can play a second voice instead of modulating (Modulation → Left hand → Plays a 2nd voice),
  on the same scale, with its own instrument, octave, level and release. Both sensors then measure equally often.
- App: game controllers. Pair a controller (Switch Pro Controller, Joy-Con, Xbox, PlayStation …) with the phone or
  computer and it drives the Turemin through the app: menu, sounds, hold, mute, effects, drum fill, sticks for
  filter, resonance, reverb and echo, rumble on the beat (Remote tab).
- Commands "preset next" and "preset prev".
- Instruments are listed by family (Theremin, Analog synth, Digital synth, Keys & strings, Bells & mallets, Organ,
  Winds & bowed, Bass & voice) in the app and when turning through them on the device.
- "USB flash mode" (app: Firmware; command "bootloader"): restarts into the chip loader on the USB port, for flashing
  without pressing BOOT.
- App settings in a clearer order: sound and backup, display and lights, MIDI, WiFi, knobs; Hue, OSC and grandMA3 last.
- New designs: the hands always appear on the side of their sensor, the mod hand shows where each target starts.
- Philips Hue is a normal setting again (app: Settings; device: Device → Light), no longer under Experimental.
- Fixed: after a restart the device could show a preset's name over a different sound. The name is now stored with
  the sound; a changed sound shows "Name*".
- Lighter on the processor: the sound engine needs about a third less time per block (e.g. 920 → 615 µs with
  echo and reverb), more room for heavy sounds and effects.
- App: speaker and headphone levels, standby glow, top LED, sound category and sensor channels can now be set in the app too.
- Safer in shared WiFi: erasing commands (delete presets, defaults, forget WiFi, updates …) only from the Turemin app or USB.
- Smaller firmware (more room for new features): the start logo is stored compressed, the design lab is left out.

## v1.14.1
- The firmware recognises the Turemin main board and sets itself up for it (sensor power, speaker output,
  no buttons, 2.8" display and volume wheel on the first start). Breadboard Turemins work as before.

## v1.14.0
- "New sound" (device: Sound → New sound, app: New sound): pick an instrument and start from a clean sound.
- A changed preset shows a star after its name ("Acid Line*"), so you know it is no longer the stored sound.
- Setting "Instrument change": "keep" changes only the instrument (as before), "clean" starts a clean sound with it.
- New instrument "Xylophone" and a factory sound of the same name: short, bright bars with a mallet click.
- Voice (formant) effect: new "Bass" voice for a deep male singing voice (vowels u, o, a, e, i). New factory sound "Singing Monk".
- Jam: several Turemins in the same WiFi play together. One leads, the others join and follow its tempo, beat, key and
  scale (device: Sound → Arp & tempo → Jam; app: Tempo). The chip "JAM 3" shows how many play together.

## v1.13.0
- A newly chosen sound is stored right away (1.5 s after switching), so it is still there after switching off.
- Gentler start: the light rings fade in after a few seconds and the sensors start a little later, so a weak supply is not overloaded at power-up.
- Setting "senspwr" for the main board: hung distance sensors are restarted by switching their power.
- Setting "Ignore below (mm)": both sensors ignore anything closer, e.g. the echo of a cover window.
- Settings "muxch1"/"muxch2": the sensors can use other multiplexer channels.
- Light rings: a dim ring now fades out as a whole instead of LED by LED; steadier colours at low brightness
- Light rings: "Standby glow" on/off (the soft light without hands), "Top LED" now also on the device
- Battery gauge: percent in the play view, warning below 15 % (needs the battery measurement on GPIO 1)
- App: battery in the header and a new "Status & log" card (battery, firmware, running time, last restart, WiFi,
  audio load, sensors, knobs, memory, live log), refreshed every 5 s
- Speaker and headphones / line-out each on/off with their own volume (Output → Speaker & phones)
- New factory sound "Fart"
- Volume wheel steadier: no more volume pop-up from a resting wheel
- No hiss from the speaker before the welcome chime; "stats" tells why the board last restarted
- Speaker amp can get its own audio output (setting i2s2, GPIO 41/42/2): no more choppy speaker next to the line-out
- Menu reorganised: submenus (arrow rows), a new Games section, Device split into Light, Display, Knobs,
  Sensors and Help; Calibrate left / right; nothing was removed
- Portal Scanner for the check-in (Alles1 mode, Games): a hand, or two guests' hands, is "scanned" with a
  drawn hand and a scan line; then green (welcome, boarding pass) or red (denied, downgrade), with random lines in German
- Scanner: a gauge at each edge shows the hand's height, the scan starts only inside the readable zone; one hand
  is shown on its side, a pair scan shows both; the light rings fill up like a loading bar
- Scanner results: full green or red screen with the Turemin logo and bold text
- Portal Scanner in the browser (turemin.local/games, first in the Alles1 list): same rules and texts, for a big screen
- Scanner boarding mode (Party → Scanner): a pair gets First Class and Economy, split screen; a knob decides who, or chance
- Light rings: no more flicker while settings are being saved
- Games with both hands: stray readings of a sensor without a hand no longer count as a hand (three matching readings needed)
- Scanner: thumbs point up; the standby light no longer switches off and on
- Form 27b: time to read every line; the queue starts when your hand is there, leaving costs a new number once

## v1.12.0
- The light rings fade softly: hands fade in and out, colours blend, every light glows on like embers
- Cleaner sound: the output now has 24-bit resolution with dither (was 16 bit), quiet tails no longer grainy
- Alles1 mode (Device -> Alles1 mode): a separate party mode with its own menu (Portal, Games, Party), six portals
  with their own colours, light rings, costume for the face and four sounds each, and an attract screen
- No more short dropouts when settings, presets or highscores are saved: they wait until nothing plays
- Fixed: restarts with Plaits sounds together with the display visuals or the plate reverb
- Fixed: Diva Mode played notes the hand could not reach
- Alles1 mode: phones in the Turemin WiFi can only play (games), not change settings; your own sound is kept
  however Alles1 is switched on (menu, app or command)
- Alles1 party games (only in Alles1 mode, on the device and at turemin.local/games): Portal Runner, Space Police
  vs Banditos (two players), Disco Floor, Diva Mode, Mandala; the browser shows the party's games in the portal's colours
- Highscores: the ten best of every game (not Pong), three letters arcade style with the knobs or the keyboard;
  the same tables on the device and in the browser
- Three new games with a sarcastic sense of humour (Device -> Tick, Do Not Touch, Form 27b; also at turemin.local/games):
  Tick, an easily offended metronome; Do Not Touch, a Turemin that does not want to be played; Form 27b, a clerk
- During these games the four knobs are the game's buttons
- Tick explains itself: a practice round of eight clicks and a big arrow on every click
- Second screen: while the games run in a browser, the display lists them; the menu knob chooses and starts
  a game on the big screen, press = the game's button, hold = back to the list
- New game Cold Beer: each hand lifts one end of a bar, roll the ball into the lit hole (Device -> Cold Beer, and game 7 at turemin.local/games)
- Echo, reverb and shimmer run on the second processor core: heavy sounds (Crystal) have room again
- Less CPU load: the equalizer is skipped while all three bands are at 0 dB
- No more short dropouts when the preset list is read (app connect, startup chime, menu)
- Plate reverb (Effects -> Reverb type): the smooth, dense reverb of Mutable Instruments Rings
- New instrument Plaits: the 24 synthesis engines of Mutable Instruments' Plaits (virtual analog, DX7 FM,
  chords, speech, strings, modal, drums ...), with harmonics / timbre / morph for the hands and knobs
- Pong for two hands: on the display (Device -> Pong) or full screen on a computer
  (open turemin.local/pong); the light rings show the score
- All three games full screen on a computer: open turemin.local/games
- Flappy Hand: the pitch hand flies the Turemin face through gaps and plays meanwhile; best score kept
- Hand duel: both hands high, pull down first on green; moving early loses the round
- Ski: steer with the pitch hand, speed with the other; gates, ramps ... and the yeti after 2000 m
- Rocket landing: the pitch hand is the thrust (you hear it), the other hand turns; land softly
- Space Banditos: your ship is the Turemin face, banditos in sombreros march down; pitch hand moves,
  the other hand low fires; bunkers, a sombrero UFO, the bass march that speeds up
- Every game has its own Turemin sound (Pong Marimba, Chip Bird, Western, Alpine Bells, Rocket Engine,
  Bandito Bass); game events play notes on it; your own sound comes back when you leave
- The Turemin face •U• in every game: watermark, signs on the slope, the flag on the pad, the duel's referee

## v1.11.0
- Light rings around the two sensors (2 x 12 LEDs): orange at start, then they follow your hands
- Seven light modes (Device -> Light mode, app Settings): Hands, Glow, Rainbow, Orbit,
  Beat (in time with the tempo), Level (output meter), Lamp
- Light brightness and colour; every tap of tap tempo flashes the rings
- New button / knob action "Light mode: next"
- Volume thumbwheel (Output -> Volume wheel): sets the volume when you turn it
- The play view shows what knobs 1-4 turn in a row at the bottom; the one you turn lights up
- One effect per knob as delivered: turn = amount, press = on/off
  (1 drive, 2 filter cutoff, 3 echo, 4 reverb); new action "Filter on/off"
- Knob pages like on a synth panel: hold any knob for the next page
  FX (free), OSC (type, shape, timbre ...), FILTER (type, cutoff, resonance, envelope),
  ENVELOPE (attack, decay, sustain, release), LFO (shape, rate, depth, sync), CYCLE ENV
- On the pages a short press sets the value back to the preset's value
- Cycling envelope: rises, holds and falls over and over and moves cutoff, pitch or volume
  (Modulation -> Cycling env, app Settings)
- A green frame around a knob's name: what its press switches is on (e.g. reverb); a press says ON / OFF
- Fixed: knobs sometimes jumped or moved the value of the neighbouring knob
- Hand bars on the display have smooth round ends
- 2.8 inch display: no more flicker, smoother animation

## v1.10.0
- Four knobs under the display (Adafruit quad encoder board on I2C):
  turn = cutoff, resonance, echo mix, reverb mix; press = drive, arpeggio, echo, reverb on/off
- Choose what each knob turns and presses in the app (Settings -> Buttons)
  or on the device (Device -> Knob 1 turns / Knob 1 press ...)
- The display shows the new value while you turn
- Support for a 2.8 inch display (Device -> Display type, after a restart):
  every page uses the wide screen
- Fixed: Turemin could restart over and over in the home WiFi while the display was busy
- 2.8 inch menu made for the knob: sections on the left, their rows on the right
  (shown already while choosing), a range bar while editing, hints for turn / press / hold

## v1.9.3
- The MIDI jack works on its own: it also sends when USB-MIDI is switched off
- The MIDI jack is wired as TRS Type B (like Arturia and Novation)

## v1.9.2
- New command "midi test": a short scale out of USB-MIDI and the MIDI jack, to check a cable

## v1.9.1
- Particles have the colour of the board LED (low blue, middle green, high red)
- Calmer tuning bar: the needle follows smoothly, rests green in the centre within 10 cents,
  and the note only changes clearly past the middle between two notes

## v1.9.0
- Display: a moving background in the play view, Device -> Play view:
  Wave, Particles (sparks from your hands, bursts on new notes and beats), Spectrum or Stereo
- Display menu: a wave picture under Sound and Effects, live while you play,
  a preview of the synth waves without the hand (Device -> Wave in menu)
- Menu: new rows Pulse width, Noise (Sound) and Drive amount, Cutoff, Resonance (Effects)
- The visuals slow down by themselves when the processor is busy

## v1.8.1
- Processor warning: when too much runs at once, the display shows "CPU 92%" (amber from 85 %,
  red from 95 %) and the app a bar at the top, before the sound drops out
- Internal: the firmware is split into smaller files (no change in sound or use)

## v1.8.0
- New instrument "Theremin": the classic theremin tone with two knobs like a classic theremin,
  Brightness (overtones) and Waveform (round to nasal)
- New effect "Voice (formant)": turns the sound into a sung vowel a - e - i - o - u.
  With the mod hand on "Vowel" the theremin sings
- Mod hand targets: theremin brightness, vowel
- Two new presets: Etherwave, Vox Theremin

## v1.7.7
- Fixed: phones could not join the Turemin WiFi while the board could not find its home network.
  It now looks for the home network for 30 s, then only every 5 minutes, and only when no phone
  is connected to the Turemin WiFi
- WiFi status shows when the home network was not found

## v1.7.6
- Presets straight from the play screen: hold the knob, then turn to go through the presets
  (each one plays at once). Press, or wait 5 s, to close

## v1.7.5
- Every sound has an icon on the display: in front of the preset name on the play screen and in the
  preset row of the menu. Factory sounds come with their own; your own presets get the icon of their
  instrument, or choose one in the app (Sound > Icon on the display)

## v1.7.4
- grandMA3 remote over OSC: the left and right hand move two executor faders on the console
  (higher hand = fader up), optional key while you play. Settings: console IP, port, prefix, page,
  fader numbers. Menu > Output > grandMA3 (OSC)

## v1.7.3
- Philips Hue: new mode "Two hands" - the left sensor sets the color, the right sensor the brightness
  (higher hand = brighter). A hand that leaves keeps its value.
- Philips Hue: "All lights" as an option next to the rooms and zones

## v1.7.2
- Fixed: phones could not join the Turemin WiFi and the app did not load (since v1.6.0 the
  board ran out of memory for the network)
- WiFi setup: "Search for networks" lists the networks in range, pick one instead of typing its name
- Tutorial: slower. Every step stays long enough to read, tasks take a little longer, longer pause between steps

## v1.7.1
- Tutorial on the display: a short guided tour (pitch hand, mod hand, volume, sounds, scale, drums).
  Each step waits until you have tried it. A new device shows it once by itself;
  start it any time under Device > Tutorial or from the app. It changes nothing for good.

## v1.7.0
- Looper: record 1, 2, 4 or 8 bars of what you play and let them repeat, then play on top.
  Overdub adds more layers. In time with the drums and the arpeggio. Up to 20 seconds.
- Stereo on the headphone / line output: chorus, reverb and drums are stereo,
  new ping-pong echo, stereo width setting (0 = mono)
- New preset: Crystal
- Menu "Drums" is now "Drums+Loop"

## v1.6.1
- Response curve for the hands. Mod hand, per target: linear, slow start (little at first,
  most at the end) or fast start. Pitch hand: linear, or more room for the low or the high notes.

## v1.6.0
- Fuller synth sound: Unison (detuned oscillators), pulse width for the square wave, noise
- Filter: lowpass, bandpass or highpass; it can follow the pitch; optional own filter envelope
- Fine tuning (cents) and transpose
- Dice: a random new sound, or a random pattern with accents and slides
- Eight new presets: Singing Saw, Tannerin, Supersaw Lead, PWM Strings, Reese Bass, Wind,
  Chiptune, Sync Lead. 32 preset slots (was 16).
- Mod hand targets: pulse width, noise
- Much lower processor load for the sound: full patches with drums no longer stutter

## v1.5.2
- Darker look: black background on the display and in the app
- New light mode. Switch between dark and light: Device > Appearance, or Settings in the app.
  The display and the app change together.

## v1.5.1
- Drums: "Mod hand" setting. While the drums are on, the mod hand can control density, swing,
  tone, fill or stutter for every sound preset. Auto picks what fits the play mode.

## v1.5.0
- Drums: six drum sounds, three kits, six styles (House, Techno, Hip hop, Rock, Breakbeat, Dembow)
- Loop mode: the drums run and you play the theremin on top
- Solo modes for the pitch hand: sections (intro / verse / chorus / ending by hand height),
  air drums (a quick dip of the hand is a hit), layers (hand height brings the drums in)
- Density, swing, tone, fill and stutter; the mod hand can control them (new mod targets)
- Drum pads and a fill button in the app; buttons can switch the drums or play a fill
- Equalizer for the output: low, mid, high
- Menu on the device: new section Drums, equalizer under Output

## v1.4.0
- Key: choose the root of the scale (e.g. A + Minor pentatonic), independent of the lowest note
- Chords: every note can play the triad or seventh chord that fits the key, or a fixed chord type
- Pattern editor: accent and slide per step, like a 303 (Acid Line and Acid Square use them)
- Accented steps send a higher MIDI velocity
- Smoother sound with heavy patches: the sensors no longer take time from the audio

## v1.3.0
- Four acid sounds as new presets: Acid Line, Acid Square, Acid Squelch, Acid Rave
  (resonant filter with envelope, slide, patterns; the mod hand turns the cutoff)
- They are added to free preset slots; your own presets stay untouched

## v1.2.0
- Mod hand "keep value": the bar stays where the hand left; coming back, the hand is a dot
  and nothing changes until it reaches that position (pick up, no jump)
- All mod targets are shown on the display; a target that starts higher shows "from 40%"
- Menu > Modulation: set where each target starts, and the return time
- Zone marks on the mod bar are numbered like the targets

## v1.1.0
- Display menu in five sections like the app: Sound, Effects, Modulation, Output, Device
- Icons, on/off switches, a back row and a scroll bar in every section; the menu closes after 30 s
- All 12 effects can be switched on the device, plus "All effects off"
- Software update on the device: Menu > Device > Software update, with what is new
- Play screen shows the note large; tuning bar in free pitch; less clutter
- Tempo and status only appear when they matter; "MIDI ONLY" when the internal sound is off
- The orange update dot only appears for a newer version

## v1.0.0
- First release over WiFi: the board looks for updates and shows what is new before installing
- Start screen with the Turemin logo; the eyes blink with the startup chime
- Opens the app by itself when a phone joins the Turemin WiFi
- Add the app to the home screen (icon, full screen on iPhone)
- 16 preset slots (was 8)
- "Classic" button: back to the classic theremin sound, all notes off
- Calibrate each sensor by moving the hand from closest to farthest (SL / SR)
- Volume limit to protect ears and speaker
- Faster sensors: about 25 % more readings per second; optional fast mode
- Mod hand gauge shows the hand height like the pitch hand
- MIDI clock: send tempo to Ableton or a synth, or follow Ableton's tempo
- Security: only the app served by the board can control it; safer handling of bad values
