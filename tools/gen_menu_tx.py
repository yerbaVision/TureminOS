#!/usr/bin/env python3
"""Menu labels in German and Spanish (#22) -> sketches/synth_wifi/menu_tx.h (sorted, binary search in lang.ino menuTx).
Every label of encoder.ino (MenuItem rows, SECTION names) must be here or in KEEP; the script stops otherwise.
Keep the German / Spanish short: the 2.8" section column has ~66 px, a row ~150 px next to its value.
    python3 tools/gen_menu_tx.py"""
import re, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parent.parent
SK = ROOT / "sketches" / "synth_wifi"
KEEP = {  # names, games and the archived Alles1 party menu stay as they are
    "Amp", "Bluetooth MIDI", "Check-in (Form 27b)", "Cold Beer", "Disco Floor", "Diva Mode", "Do Not Touch", "Flappy Hand",
    "Form 27b", "Jam", "Leave Alles1", "Leslie", "MIDI", "Mandala", "OSC", "Philips Hue", "Plaits", "Police vs Banditos",
    "Portal", "Portal Runner", "Portal Scanner", "Rocket landing", "Space Banditos", "Ski (beware the yeti)", "USB-MIDI",
    "grandMA3 (OSC)", "Drums", "Drums+Loop", "Tick (the metronome)", "Hand duel", "Pong (two hands)", "Party", "Scanner",
    "Attract screen", "EQ low", "EQ mid", "EQ high",
}
T = {  # English: (Deutsch, Español)
    "Game controller": ("Game-Controller", "Mando de juego"),
    "Backing track": ("Begleitung", "Acompañamiento"), "Backing on": ("Begleitung an", "Acompañ. activo"),
    "Progression": ("Akkordfolge", "Progresión"), "Surprise me": ("Überrasch mich", "Sorpréndeme"),
    "Chord sound": ("Akkord-Klang", "Sonido acordes"), "Chord length": ("Akkord-Länge", "Duración acorde"),
    "Backing bass": ("Begleit-Bass", "Bajo acompañ."), "Backing volume": ("Begleit-Lautst.", "Volumen acompañ."),
    "Follow chords": ("Akkorden folgen", "Seguir acordes"),
    "Pitch hand leaves": ("Tonhand weg", "Mano tono sale"), "Pitch sweep": ("Tonhöhen-Sweep", "Barrido de tono"),
    "Sweep amount": ("Sweep-Anteil", "Barrido cantidad"), "Sweep speed": ("Sweep-Tempo", "Barrido velocidad"),
    "Sweep shape": ("Sweep-Form", "Barrido forma"), "Sweep sync": ("Sweep im Takt", "Barrido al tempo"),
    "Sweep length": ("Sweep-Länge", "Barrido duración"), "Snap to scale": ("Auf Skala rasten", "Ajustar a escala"),
    "1 curve": ("1 Kurve", "1 curva"), "1 starts at": ("1 ab", "1 desde"), "2 curve": ("2 Kurve", "2 curva"),
    "2 starts at": ("2 ab", "2 desde"), "3 curve": ("3 Kurve", "3 curva"), "3 starts at": ("3 ab", "3 desde"),
    "< Back": ("< Zurück", "< Atrás"), "About": ("Über", "Acerca de"), "All effects off": ("Alle Effekte aus", "Efectos apagados"),
    "Amp gain": ("Amp Gain", "Amp ganancia"), "Amp high gain": ("Amp High Gain", "Amp alta gan."), "Amp tone": ("Amp Ton", "Amp tono"),
    "Appearance": ("Aussehen", "Aspecto"), "Arp & tempo": ("Arp & Tempo", "Arp y tempo"), "Arpeggio": ("Arpeggio", "Arpegio"),
    "Auto-wah": ("Auto-Wah", "Auto-wah"), "Battery gauge": ("Akku-Anzeige", "Batería"), "Calibrate left": ("Links kalibrieren", "Calibrar izq."),
    "Calibrate right": ("Rechts kalibrieren", "Calibrar der."), "Chords": ("Akkorde", "Acordes"), "Chorus": ("Chorus", "Chorus"),
    "Classic sound": ("Klassischer Klang", "Sonido clásico"), "Classics": ("Klassiker", "Clásicos"), "Click sounds": ("Klickgeräusche", "Clics"),
    "Click volume": ("Klick-Lautstärke", "Volumen clic"), "Coming soon": ("Demnächst", "Próximamente"), "Connect phone": ("Handy verbinden", "Conectar móvil"),
    "Crusher": ("Crusher", "Crusher"), "Cutoff": ("Cutoff", "Corte"), "Cycle fall": ("Zyklus fällt", "Ciclo baja"), "Cycle hold": ("Zyklus hält", "Ciclo mantiene"),
    "Cycle rise": ("Zyklus steigt", "Ciclo sube"), "Cycle target": ("Zyklus-Ziel", "Ciclo destino"), "Cycling env": ("Zyklus-Hüllk.", "Envolv. cíclica"),
    "Density": ("Dichte", "Densidad"), "Device": ("Gerät", "Equipo"), "Dice pattern": ("Würfel-Muster", "Dado patrón"), "Dice sound": ("Würfel-Klang", "Dado sonido"),
    "Display": ("Display", "Pantalla"), "Display & light": ("Display & Licht", "Pantalla y luz"), "Display brightness": ("Display-Helligkeit", "Brillo pantalla"),
    "Drive": ("Drive", "Saturación"), "Drive amount": ("Drive-Stärke", "Cantidad"),
    "Drum reverb": ("Drum-Hall", "Reverb batería"), "Drum volume": ("Drum-Lautstärke", "Volumen batería"), "Echo": ("Echo", "Eco"),
    "Echo ping-pong": ("Echo Ping-Pong", "Eco ping-pong"), "Effects": ("Effekte", "Efectos"), "Equalizer": ("Equalizer", "Ecualizador"),
    "Experimental": ("Experimentell", "Experimental"), "Feel": ("Feeling", "Sensación"), "Fill now": ("Fill jetzt", "Fill ahora"), "Filter": ("Filter", "Filtro"),
    "Filter LFO": ("Filter-LFO", "LFO filtro"), "Filter type": ("Filtertyp", "Tipo filtro"), "Find Turemins": ("Turemins finden", "Buscar Turemins"),
    "Fine tune (cent)": ("Feinstimmung (Cent)", "Afinación (cent)"), "Follow clock": ("Clock folgen", "Seguir reloj"), "Games": ("Spiele", "Juegos"),
    "Glide": ("Gleiten", "Glide"), "Hand leaves": ("Hand geht weg", "Al quitar mano"), "Headphones / line": ("Kopfhörer / Line", "Auriculares / línea"),
    "Headphones volume": ("Kopfhörer-Lautst.", "Volumen auric."), "Help": ("Hilfe", "Ayuda"), "Humanize": ("Menschlich", "Humanizar"),
    "Ignore below (mm)": ("Ignorieren unter (mm)", "Ignorar bajo (mm)"), "Instrument": ("Instrument", "Instrumento"),
    "Instrument change": ("Instrumentwechsel", "Cambio instrumento"), "Internal sound": ("Interner Klang", "Sonido interno"), "Key": ("Tonart", "Tonalidad"),
    "Kit": ("Kit", "Kit"), "Knob 1 press": ("Knopf 1 drücken", "Botón 1 pulsar"), "Knob 1 turns": ("Knopf 1 drehen", "Botón 1 girar"),
    "Knob 2 press": ("Knopf 2 drücken", "Botón 2 pulsar"), "Knob 2 turns": ("Knopf 2 drehen", "Botón 2 girar"),
    "Knob 3 press": ("Knopf 3 drücken", "Botón 3 pulsar"), "Knob 3 turns": ("Knopf 3 drehen", "Botón 3 girar"),
    "Knob 4 press": ("Knopf 4 drücken", "Botón 4 pulsar"), "Menu knob hold": ("Menüknopf halten", "Botón menú mantener"), "MIDI in (keyboard)": ("MIDI-Eingang (Keyboard)", "Entrada MIDI (teclado)"), "MIDI in channel": ("MIDI-Eingang Kanal", "Canal entrada MIDI"), "Bend range": ("Pitch-Bend-Bereich", "Rango pitch bend"), "USB port": ("USB-Anschluss", "Puerto USB"), "More tricks (tour 2)": ("Mehr Tricks (Tour 2)", "Más trucos (tour 2)"), "Knob 4 turns": ("Knopf 4 drehen", "Botón 4 girar"), "Knob page": ("Knopf-Seite", "Página botones"),
    "Knobs": ("Knöpfe", "Botones"), "Leslie fast": ("Leslie schnell", "Leslie rápido"), "Light": ("Licht", "Luz"), "Light brightness": ("Licht-Helligkeit", "Brillo luz"),
    "Pitch ring colour": ("Farbe Tonhöhen-Ring", "Color anillo tono"), "Mod ring colour": ("Farbe Mod-Ring", "Color anillo mod"), "Light mode": ("Lichtmodus", "Modo luz"), "Light rings": ("Lichtringe", "Anillos de luz"),
    "Loop length": ("Loop-Länge", "Duración loop"), "Loop volume": ("Loop-Lautstärke", "Volumen loop"), "Loop: clear": ("Loop: löschen", "Loop: borrar"),
    "Loop: play / stop": ("Loop: Play / Stop", "Loop: play / stop"), "Loop: record / overdub": ("Loop: Aufnahme / Overdub", "Loop: grabar / overdub"),
    "Looper": ("Looper", "Looper"), "Lowest note": ("Tiefster Ton", "Nota más grave"), "MIDI clock out": ("MIDI-Clock raus", "Salida reloj MIDI"),
    "MIDI jack": ("MIDI-Buchse", "Conector MIDI"), "Max volume": ("Max. Lautstärke", "Volumen máx."), "Metronome": ("Metronom", "Metrónomo"), "Global key": ("Tonart fix", "Tono fijo"), "Global tempo": ("Tempo fix", "Tempo fijo"), "Help tips": ("Hilfe-Tipps", "Consejos"),
    "Mod hand": ("Mod-Hand", "Mano mod"), "Modulation": ("Modulation", "Modulación"), "Movement": ("Bewegung", "Movimiento"), "New sound": ("Neuer Klang", "Sonido nuevo"), "Save sound": ("Klang speichern", "Guardar sonido"), "Forget paired phones": ("Gekoppelte Handys vergessen", "Olvidar móviles"), "Reset": ("Zurücksetzen", "Restablecer"), "Reset settings": ("Einstellungen zurücksetzen", "Restablecer ajustes"), "Factory reset": ("Werkszustand", "Estado de fábrica"),
    "Noise": ("Rauschen", "Ruido"), "Notes": ("Töne", "Notas"), "Octaver": ("Oktaver", "Octavador"), "Output": ("Ausgang", "Salida"),
    "Pedal board": ("Pedalboard", "Pedalera"), "Personality": ("Persönlichkeit", "Personalidad"), "Language": ("Sprache", "Idioma"), "Phaser": ("Phaser", "Phaser"),
    "Pitch curve": ("Tonkurve", "Curva tono"), "Pitch hand": ("Tonhand", "Mano tono"), "Plaits decay": ("Plaits Abklingen", "Plaits decaimiento"),
    "Plaits engine": ("Plaits Engine", "Plaits motor"), "Plaits harmonics": ("Plaits Harmonics", "Plaits armónicos"), "Plaits morph": ("Plaits Morph", "Plaits morph"),
    "Plaits timbre": ("Plaits Timbre", "Plaits timbre"), "Play mode": ("Spielmodus", "Modo de juego"), "Play view": ("Spielansicht", "Vista de juego"),
    "Preset": ("Preset", "Preset"), "Pulse width": ("Pulsbreite", "Ancho pulso"), "Pump": ("Pumpen", "Bombeo"), "Range": ("Bereich", "Rango"),
    "Resonance": ("Resonanz", "Resonancia"), "Return time": ("Rückkehrzeit", "Tiempo retorno"), "Reverb": ("Hall", "Reverb"), "Reverb type": ("Hall-Typ", "Tipo reverb"),
    "Sampler": ("Sampler", "Sampler"), "Sarcastic": ("Sarkastisch", "Sarcásticos"), "Scale": ("Tonleiter", "Escala"), "Section": ("Teil", "Sección"),
    "Sensor speed": ("Sensor-Tempo", "Velocidad sensor"), "Sensitivity": ("Empfindlichkeit", "Sensibilidad"), "WiFi": ("WLAN", "WiFi"),
    "Whammy": ("Whammy", "Whammy"), "Whammy shift": ("Whammy-Intervall", "Intervalo whammy"),
    "Ring modulator": ("Ringmodulator", "Modulador en anillo"), "Ring frequency": ("Ring-Frequenz", "Frecuencia anillo"),
    "Freeze": ("Einfrieren", "Congelar"), "Freeze level": ("Einfrieren Pegel", "Nivel congelado"), "Sensors": ("Sensoren", "Sensores"), "Share this sound": ("Klang teilen", "Compartir sonido"),
    "Snap hits to beat": ("Schläge einrasten", "Ajustar al pulso"), "Software update": ("Software-Update", "Actualización"), "Sound": ("Klang", "Sonido"),
    "Sound packs": ("Klang-Pakete", "Paquetes de sonido"), "Space": ("Raum", "Espacio"), "Speaker": ("Lautsprecher", "Altavoz"),
    "Speaker & phones": ("Lautsprecher & Kopfh.", "Altavoz y auric."), "Speaker volume": ("Lautsprecher-Lautst.", "Volumen altavoz"),
    "Standby": ("Standby", "Reposo"), "Standby glow": ("Standby-Glühen", "Brillo en reposo"), "Stereo width": ("Stereobreite", "Ancho estéreo"),
    "Style": ("Stil", "Estilo"), "Surprise": ("Überraschung", "Sorpresa"), "Swing": ("Swing", "Swing"), "Synth": ("Synth", "Synth"),
    "Target 1": ("Ziel 1", "Destino 1"), "Target 2": ("Ziel 2", "Destino 2"), "Target 3": ("Ziel 3", "Destino 3"), "Tempo": ("Tempo", "Tempo"),
    "Tone": ("Klangfarbe", "Tono"), "Top LED": ("Obere LED", "LED superior"), "Transpose": ("Transponieren", "Transponer"), "Tremolo": ("Tremolo", "Trémolo"),
    "Tutorial": ("Tutorial", "Tutorial"), "Tutorial on next start": ("Tutorial beim nächsten Start", "Tutorial al próximo inicio"), "Unison": ("Unisono", "Unísono"),
    "Vibrato": ("Vibrato", "Vibrato"), "Vocoder (microphone)": ("Vocoder (Mikrofon)", "Vocoder (micrófono)"), "Voice (formant)": ("Stimme (Formant)", "Voz (formante)"),
    "Volume": ("Lautstärke", "Volumen"), "Volume limit": ("Lautstärke-Grenze", "Límite volumen"), "Volume wheel": ("Lautstärke-Rad", "Rueda volumen"),
    "Wave in menu": ("Welle im Menü", "Onda en menú"),
    # outside MenuItem rows; the wheel hints (TURN / PRESS / HOLD stay: they are the knob's own words)
    "section": ("Bereich", "sección"), "open": ("öffnen", "abrir"), "close": ("schließen", "cerrar"), "back": ("zurück", "atrás"),
    "move": ("wählen", "mover"), "switch": ("schalten", "cambiar"), "edit": ("ändern", "editar"), "change": ("ändern", "cambiar"),
    "done": ("fertig", "listo"), "install": ("installieren", "instalar"), "cancel": ("abbrechen", "cancelar"),
    "next step": ("nächster Schritt", "siguiente"), "not now": ("nicht jetzt", "ahora no"), "join": ("beitreten", "unirse"), "Auto jam": ("Auto-Jam", "Jam automático"), "Start sound": ("Startklang", "Sonido inicio"),
    "Session setup": ("Session einrichten", "Configurar sesión"), "Role": ("Rolle", "Rol"),
    "Guided start": ("Geführter Start", "Inicio guiado"),
    "Phrase length": ("Phrasenlänge", "Long. de frase"), "answer": ("antworten", "responder"),
    "jam": ("jammen", "tocar juntos"), "ok": ("ok", "ok"), "pedal": ("Pedal", "pedal"), "on": ("an", "encender"), "off": ("aus", "apagar"),
    "Menu": ("Menü", "Menú"), "Close menu": ("Menü schließen", "Cerrar menú"), "Close": ("Schließen", "Cerrar"),
}
src = (SK / "encoder.ino").read_text()
labels = set(re.findall(r'\{"([^"]+)", M_[A-Z_]+,', src)) | set(re.findall(r'SECTION\("([^"]+)"', src))
missing = sorted(l for l in labels if l not in T and l not in KEEP)
if missing:
    sys.exit("missing translations: " + ", ".join(missing))
def c(s): return '"' + s.replace('"', '\\"') + '"'
rows = sorted(T.items(), key=lambda kv: kv[0].encode())
out = ["// Generated by tools/gen_menu_tx.py: menu labels English -> Deutsch / Español (#22), sorted by strcmp for menuTx()",
       "#pragma once", "#include \"lang_texts.h\"", "const L3 MENU_TX[] = {"]
out += [f"  {{{c(k)}, {c(d)}, {c(e)}}}," for k, (d, e) in rows]
out += ["};", f"const int MENU_TX_COUNT = {len(rows)};", ""]
(SK / "menu_tx.h").write_text("\n".join(out))
print(f"{len(rows)} labels, {len(KEEP)} kept English -> menu_tx.h")
