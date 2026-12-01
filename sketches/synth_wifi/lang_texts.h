// Texts in three languages (#11): English, Deutsch, Español. `lang` (setup) picks the column, tx() in lang.ino.
// UTF-8 here; the display fonts are ASCII, drawTx (lang.ino) draws ä ö ü á é í ó ú ñ with marks over the letter.
// First the tutorial and its personality (#10); the menus stay English for now.
#pragma once

struct L3 { const char *en, *de, *es; };

// ---- tutorial: the steps (tutorial.ino enum order) ----
const L3 TX_TUT_TITLE[] = {
  {"Language", "Sprache", "Idioma"},
  {"Your name", "Dein Name", "Tu nombre"},
  {"Generation", "Generation", "Generación"},
  {"Your job", "Dein Beruf", "Tu trabajo"},
  {"Favourite music", "Lieblingsmusik", "Música favorita"},
  {"Are you human?", "Bist du ein Mensch?", "¿Eres humano?"},
  {"Welcome", "Willkommen", "Bienvenido"},
  {"The pitch hand", "Die Tonhand", "La mano del tono"},
  {"High and low", "Hoch und tief", "Agudo y grave"},
  {"The other hand", "Die andere Hand", "La otra mano"},
  {"Volume", "Lautstärke", "Volumen"},
  {"The four knobs", "Die vier Knöpfe", "Los cuatro botones"},
  {"Sounds", "Klänge", "Sonidos"},
  {"Always in tune", "Immer richtig", "Siempre afinado"},
  {"Drums", "Drums", "Batería"},
  {"The menu", "Das Menü", "El menú"},
  {"Your phone", "Dein Handy", "Tu móvil"},
  {"That's it!", "Fertig!", "¡Listo!"},
  // tour 2 "More tricks"
  {"Hold", "Halten", "Mantener"},
  {"Freeze", "Einfrieren", "Congelar"},
  {"Whammy", "Whammy", "Whammy"},
  {"Looper", "Looper", "Looper"},
  {"Pedal board", "Pedal-Board", "Pedalera"},
  {"Games", "Spiele", "Juegos"},
  {"Have fun!", "Viel Spaß!", "¡A disfrutar!"},
};
// %s: the nickname (steps 2, 3) or the sensor's side (4, 6, 8)
const L3 TX_TUT_TEXT[] = {
  {"Turn the knob, press to choose.", "Turn the knob, press to choose.", "Turn the knob, press to choose."},
  {"Hi! What should I call you? Turn for a letter, press to add it.",
   "Hallo! Wie soll ich dich nennen? Drehen für einen Buchstaben, drücken zum Übernehmen.",
   "¡Hola! ¿Cómo te llamo? Gira para elegir una letra, pulsa para añadirla."},
  {"%s, which generation are you? Be honest, I can tell anyway.",
   "%s, welche Generation bist du? Sei ehrlich, ich merke es sowieso.",
   "%s, ¿de qué generación eres? Sé sincero, igual lo noto."},
  {"And what do you do for a living, %s?", "Und was machst du beruflich, %s?", "¿Y a qué te dedicas, %s?"},
  {"One more, %s: what music do you like?", "Noch eins, %s: Welche Musik magst du?", "Una más, %s: ¿qué música te gusta?"},
  {"Verify that you are human: hold a hand over the %s sensor.",
   "Bestätige, dass du ein Mensch bist: Hand über den %s Sensor.",
   "Demuestra que eres humano: pon una mano sobre el sensor %s."},
  {"Turemin is played with your hands in the air. This short tour shows you how.",
   "Turemin spielt man mit den Händen in der Luft. Diese kurze Tour zeigt dir, wie.",
   "El Turemin se toca con las manos en el aire. Este breve recorrido te enseña cómo."},
  {"Hold a hand over the %s sensor, about a hand's length above it.",
   "Halte eine Hand über den %s Sensor, etwa eine Handlänge darüber.",
   "Pon una mano sobre el sensor %s, a un palmo de altura."},
  {"Move the hand up and down. Its height is the pitch.", "Bewege die Hand hoch und runter. Die Höhe ist die Tonhöhe.",
   "Sube y baja la mano. La altura es el tono."},
  {"Keep playing and hold your other hand over the %s sensor. It changes the sound. What it changes: Menu > Modulation > Target.",
   "Spiel weiter und halte die andere Hand über den %s Sensor. Sie verändert den Klang. Was sie verändert: Menü > Modulation > Target.",
   "Sigue tocando y pon la otra mano sobre el sensor %s. Cambia el sonido. Qué cambia: Menú > Modulation > Target."},
  {"Turn the knob: louder and quieter.", "Dreh den Knopf: lauter und leiser.", "Gira el botón: más alto y más bajo."},
  {"Turn a knob below the display: more or less of an effect. Press it: on/off. Hold one for a moment: the next page.",
   "Dreh einen Knopf unter dem Display: mehr oder weniger Effekt. Drücken: an/aus. Einen kurz halten: nächste Seite.",
   "Gira un botón bajo la pantalla: más o menos efecto. Púlsalo: on/off. Mantén uno un momento: siguiente página."},
  {"Turn the knob for another sound. Try a few and play them.", "Dreh den Knopf für einen anderen Klang. Probier ein paar aus.",
   "Gira el botón para otro sonido. Prueba unos cuantos."},
  {"With a scale every note fits. Play a little melody.", "Mit einer Tonleiter passt jeder Ton. Spiel eine kleine Melodie.",
   "Con una escala cada nota encaja. Toca una pequeña melodía."},
  {"Press the knob to start the drums, then play along.", "Drück den Knopf für die Drums und spiel mit.",
   "Pulsa el botón para la batería y toca encima."},
  {"Press the big knob while playing: the menu opens. Its sections:",
   "Beim Spielen den großen Knopf drücken: das Menü öffnet sich. Seine Bereiche:",
   "Pulsa el botón grande mientras tocas: se abre el menú. Sus secciones:"},
  {"Scan it: your phone joins the Turemin WiFi, the app with every setting opens.",
   "Scannen: dein Handy kommt ins Turemin-WLAN, die App mit allen Einstellungen öffnet sich.",
   "Escanéalo: tu móvil entra en el WiFi del Turemin y se abre la app con todo."},
  {"The big knob while playing: press = menu, turn = next sound, hold = pedal board. In the menu, hold = back. This tour again: Device > Help.",
   "Großer Knopf beim Spielen: drücken = Menü, drehen = nächster Klang, halten = Pedalboard. Im Menü: halten = zurück. Diese Tour nochmal: Device > Help.",
   "Botón grande al tocar: pulsar = menú, girar = otro sonido, mantener = pedalera. En el menú, mantener = atrás. Otra vez: Device > Help."},
  // tour 2
  {"Play a note and press the knob: it stays when your hand leaves. Press again to let it go.",
   "Spiel einen Ton und drück den Knopf: Er bleibt, wenn die Hand weggeht. Nochmal drücken lässt ihn los.",
   "Toca una nota y pulsa el botón: se queda cuando quitas la mano. Pulsa otra vez para soltarla."},
  {"Play and press the knob: this moment freezes into a drone. Play over it, press again to melt it.",
   "Spiel und drück den Knopf: Der Moment friert als Klangfläche ein. Spiel darüber, nochmal drücken taut ihn auf.",
   "Toca y pulsa el botón: el momento se congela en un drone. Toca encima; pulsa otra vez para descongelarlo."},
  {"Play, and move your other hand up and down: it bends the pitch like a whammy pedal.",
   "Spiel und bewege die andere Hand hoch und runter: Sie verbiegt die Tonhöhe wie ein Whammy-Pedal.",
   "Toca y mueve la otra mano arriba y abajo: dobla el tono como un pedal whammy."},
  {"Press the knob and play: two bars are recorded. Then they repeat and you play on top.",
   "Drück den Knopf und spiel: zwei Takte werden aufgenommen. Dann wiederholen sie sich und du spielst darüber.",
   "Pulsa el botón y toca: se graban dos compases. Luego se repiten y tocas encima."},
  {"Hold the big knob while playing: all effects as stomp boxes. Turn = next pedal, press = on/off, the four knobs set it.",
   "Beim Spielen den großen Knopf halten: alle Effekte als Pedale. Drehen = nächstes Pedal, Drücken = an/aus, die vier Knöpfe stellen es ein.",
   "Mantén el botón grande al tocar: todos los efectos como pedales. Girar = siguiente, pulsar = on/off, los cuatro botones lo ajustan."},
  {"Menu > Games: Pong, Flappy Hand, Ski and more, played with your hands. The app has even more.",
   "Menü > Games: Pong, Flappy Hand, Ski und mehr, gespielt mit den Händen. In der App gibt es noch mehr.",
   "Menú > Games: Pong, Flappy Hand, Ski y más, con tus manos. En la app hay aún más."},
  {"Those were the tricks. This tour again: Device > Help > More tricks.",
   "Das waren die Tricks. Diese Tour nochmal: Device > Help > More tricks.",
   "Esos eran los trucos. Otra vez: Device > Help > More tricks."},
};
// volume wheel (board V2): the text of the volume step and the label of its arrow
const L3 TX_VOL_WHEEL = {"Turn the wheel on the left side: louder and quieter.", "Dreh das Rad an der linken Seite: lauter und leiser.",
                         "Gira la rueda del lado izquierdo: más alto y más bajo."};
const L3 TX_WHEEL_LABEL = {"VOLUME", "LAUTSTÄRKE", "VOLUMEN"};
const L3 TX_KNOB_PAGE = {"Page", "Seite", "Página"};
const L3 TX_SIDE_RIGHT = {"right", "rechten", "derecho"}, TX_SIDE_LEFT = {"left", "linken", "izquierdo"};

// ---- the personality ----
const char *const LANG_NAMES[4] = {"English", "Deutsch", "Español", "Glorbish"};  // the 4th does not exist
const char *const TX_NOT_REAL = "Sorry, that's not a real language. You should know it.";
const L3 TX_STRANGER = {"Stranger", "Fremdling", "Forastero"};
const L3 TX_GEN[6] = {
  {"Before 1946", "Vor 1946", "Antes de 1946"}, {"Boomer", "Boomer", "Boomer"}, {"Gen X", "Gen X", "Generación X"},
  {"Millennial", "Millennial", "Millennial"}, {"Gen Z", "Gen Z", "Generación Z"}, {"Gen Alpha", "Gen Alpha", "Generación Alfa"},
};
const L3 TX_GEN_REPLY[6] = {
  {"Older than the theremin itself? Respect. Lev Termen says hello.", "Älter als das Theremin? Respekt. Lew Termen lässt grüßen.",
   "¿Más antiguo que el theremin? Respeto. Lev Termen te saluda."},
  {"A Boomer. Don't worry, there is no app you have to download.", "Ein Boomer. Keine Sorge, du musst keine App herunterladen.",
   "Un boomer. Tranquilo, no hace falta descargar ninguna app."},
  {"Gen X. You'll pretend not to care, then play it all night.", "Gen X. Du tust gleichgültig und spielst dann die ganze Nacht.",
   "Generación X. Fingirás que no te importa y tocarás toda la noche."},
  {"A Millennial. Yes, you can post it. Avocado not included.", "Millennial. Ja, du darfst es posten. Avocado nicht inklusive.",
   "Millennial. Sí, puedes subirlo. Aguacate no incluido."},
  {"Gen Z. This is not a filter. It's real. Touch grass. Or air.", "Gen Z. Das ist kein Filter. Das ist echt. Fass Luft an.",
   "Generación Z. Esto no es un filtro. Es real. Toca el aire."},
  {"Gen Alpha? Shouldn't you be in bed? Fine. A grown-up holds the cable.",
   "Gen Alpha? Musst du nicht ins Bett? Na gut. Ein Erwachsener hält das Kabel.",
   "¿Generación Alfa? ¿No deberías estar en la cama? Vale. Un adulto sujeta el cable."},
};
const L3 TX_JOB_GROUP[2] = {{"SERIOUS", "ERNSTHAFT", "SERIO"}, {"STARVING ARTS", "BROTLOSE KUNST", "NO DA DE COMER"}};
const int JOB_SERIOUS = 5;  // the first five are serious
const L3 TX_JOB[9] = {
  {"Lawyer", "Anwält:in", "Abogado/a"}, {"Doctor", "Ärzt:in", "Médico/a"}, {"Architect", "Architekt:in", "Arquitecto/a"},
  {"Engineer", "Ingenieur:in", "Ingeniero/a"}, {"Teacher", "Lehrer:in", "Profesor/a"}, {"Artist", "Künstler:in", "Artista"},
  {"Filmmaker", "Filmemacher:in", "Cineasta"}, {"Musician", "Musiker:in", "Músico/a"}, {"Homeless", "Obdachlos", "Sin techo"},
};
const L3 TX_JOB_REPLY[4] = {
  {"A real job! Your parents are proud. Of what comes next, less so.",
   "Ein richtiger Beruf! Deine Eltern sind stolz. Auf das hier gleich eher nicht.",
   "¡Un trabajo de verdad! Tus padres están orgullosos. De esto, no tanto."},
  {"An artist. So the Turemin is a work tool. Tax-deductible. Nice.", "Kunst! Dann ist der Turemin ein Arbeitsgerät. Absetzbar. Schön.",
   "Artista. Entonces el Turemin es una herramienta de trabajo. Deducible."},
  {"A musician. Then you know nobody pays for music. Welcome home.",
   "Musik. Dann weißt du ja: Musik bezahlt keiner. Willkommen daheim.",
   "Músico. Entonces ya sabes que nadie paga la música. Bienvenido a casa."},
  {"Then this Turemin is your home now. Make yourself comfortable.", "Dann ist der Turemin jetzt dein Zuhause. Mach es dir gemütlich.",
   "Entonces el Turemin es tu casa ahora. Ponte cómodo."},
};
const L3 TX_SCAN[6] = {
  {"Scanning fingerprints...", "Scanne Fingerabdrücke...", "Escaneando huellas..."},
  {"Reading open debts...", "Lese offene Schulden...", "Leyendo deudas pendientes..."},
  {"Checking last used drugs...", "Prüfe zuletzt genommene Drogen...", "Revisando las últimas drogas..."},
  {"Copying all passwords...", "Kopiere alle Passwörter...", "Copiando todas las contraseñas..."},
  {"Uploading browser history...", "Lade den Browserverlauf hoch...", "Subiendo tu historial..."},
  {"Just kidding. Nothing leaves this box.", "Spaß. Nichts verlässt dieses Gerät.", "Es broma. Nada sale de esta caja."},
};
const L3 TX_SCAN_RESULT = {"Result: probably human.", "Ergebnis: vermutlich Mensch.", "Resultado: probablemente humano."};
const L3 TX_ROBOT = {"Skipped? Typical robot. Welcome anyway.", "Übersprungen? Typisch Roboter. Trotzdem willkommen.",
                     "¿Saltado? Típico de un robot. Bienvenido igualmente."};
// after a step is done, instead of "Nice!" (%s = nickname); SOUNDS has one per job group
const L3 TX_SASS_HAND = {"There it is: a hand. Very promising, %s.", "Da ist sie: eine Hand. Vielversprechend, %s.",
                         "Ahí está: una mano. Prometedor, %s."};
const L3 TX_SASS_PITCH = {"%s, a natural. Who knew.", "%s, ein Naturtalent. Wer hätte das gedacht.",
                          "%s, un talento natural. Quién lo diría."};
const L3 TX_SASS_MOD = {"Two hands. Now you're just showing off.", "Zwei Hände. Jetzt gibst du an.", "Dos manos. Ahora solo presumes."};
const L3 TX_SASS_KNOBS = {"Four knobs, %s. Most people need ten minutes for that.", "Vier Knöpfe, %s. Andere brauchen zehn Minuten dafür.",
                          "Cuatro botones, %s. Otros necesitan diez minutos."};
const L3 TX_SASS_VOL = {"Louder is not better, %s. But it is louder.", "Lauter ist nicht besser, %s. Aber lauter.",
                        "Más alto no es mejor, %s. Pero es más alto."};
const L3 TX_SASS_SOUNDS[2] = {
  {"Careful. This could become your real job.", "Vorsicht. Das könnte dein echter Beruf werden.", "Cuidado. Esto podría ser tu verdadero trabajo."},
  {"Your next album, obviously.", "Klar: dein nächstes Album.", "Tu próximo disco, obviamente."},
};
const L3 TX_SASS_SCALE = {"Wrong notes are impossible now. You're welcome.", "Falsche Töne gehen jetzt nicht mehr. Bitte sehr.",
                          "Ya no hay notas falsas. De nada."};
const L3 TX_SASS_DRUMS = {"A band of one. Cheaper, too.", "Eine Band aus einer Person. Billiger auch.", "Una banda de una persona. Y más barata."};
const L3 TX_NICE = {"Nice!", "Super!", "¡Bien!"};

// ---- footers and small labels ----
const L3 TX_F_START = {"press: start   hold: exit", "Drücken: Start   Halten: Ende", "pulsar: empezar   mantener: salir"};
// favourite music: there is only one right answer (a gimmick: "Electro" is not accepted, the 4th time it chooses itself)
const L3 TX_MUSIC[2] = {{"Rock", "Rock", "Rock"}, {"Electro / Techno", "Electro / Techno", "Electro / Techno"}};
const L3 TX_MUSIC_ROCK = {"Rock. Correct answer. We will get along.", "Rock. Richtige Antwort. Wir verstehen uns.",
                          "Rock. Respuesta correcta. Nos vamos a llevar bien."};
const L3 TX_MUSIC_NO[3] = {
  {"I don't like that answer. Try again.", "Die Antwort gefällt mir nicht. Versuch es nochmal.", "No me gusta esa respuesta. Inténtalo otra vez."},
  {"I am still not convinced. Try again.", "Ich bin immer noch nicht überzeugt. Nochmal.", "Sigo sin estar convencido. Otra vez."},
  {"Please choose the right answer. Last try.", "Bitte wähle die richtige Antwort. Letzter Versuch.",
   "Por favor, elige la respuesta correcta. Último intento."},
};
const L3 TX_MUSIC_FIX = {"Don't worry. I'll select the right answer for you.", "Keine Sorge. Ich wähle die richtige Antwort für dich.",
                         "No te preocupes. Elijo la respuesta correcta por ti."};
const L3 TX_F_TRY = {"press: try it   hold: exit", "Drücken: ausprobieren   Halten: Ende", "pulsar: probar   mantener: salir"};
const L3 TX_WELCOME_END = {"Welcome, %s. Now have fun!", "Willkommen, %s. Jetzt viel Spaß!", "Bienvenido, %s. ¡Ahora a disfrutar!"};
const L3 TX_F_MENU = {"turn: look around   press: next", "Drehen: umsehen   Drücken: weiter", "girar: mirar   pulsar: siguiente"};
// The menu step: what is in each section (order of SECTIONS_NORMAL)
const L3 TX_MENU_SEC[7] = {
  {"Instrument, scale and key, chords, arpeggio, glide, notes.", "Instrument, Tonleiter und Tonart, Akkorde, Arpeggio, Glide, Noten.",
   "Instrumento, escala y tonalidad, acordes, arpegio, glide, notas."},
  {"Drum grooves and kits, the looper.", "Drum-Grooves und Kits, der Looper.", "Ritmos y kits de batería, el looper."},
  {"Pedal board, drive, filter, echo, reverb, octaver.", "Pedalboard, Verzerrung, Filter, Echo, Hall, Octaver.",
   "Pedalera, distorsión, filtro, eco, reverb, octavador."},
  {"What your other hand changes: up to three targets.", "Was deine andere Hand verändert: bis zu drei Ziele.",
   "Qué cambia tu otra mano: hasta tres destinos."},
  {"Volume, speaker and headphones, tone, MIDI.", "Lautstärke, Lautsprecher und Kopfhörer, Klangregelung, MIDI.",
   "Volumen, altavoz y auriculares, tono, MIDI."},
  {"Pong, Flappy Hand, Ski and more, played with your hands.", "Pong, Flappy Hand, Ski und mehr, mit den Händen gespielt.",
   "Pong, Flappy Hand, Ski y más, con tus manos."},
  {"WiFi, light, display, knobs, sensors, help and this tour.", "WLAN, Licht, Display, Knöpfe, Sensoren, Hilfe und diese Tour.",
   "WiFi, luz, pantalla, botones, sensores, ayuda y este tour."},
};
const L3 TX_F_NEXT = {"press: next   hold: exit", "Drücken: weiter   Halten: Ende", "pulsar: siguiente   mantener: salir"};
const L3 TX_F_FINISH = {"press: finish", "Drücken: fertig", "pulsar: terminar"};
const L3 TX_F_SOUND = {"turn: sound   press: next", "Drehen: Klang   Drücken: weiter", "girar: sonido   pulsar: siguiente"};
const L3 TX_F_DRUMS = {"press: drums   hold: exit", "Drücken: Drums   Halten: Ende", "pulsar: batería   mantener: salir"};
const L3 TX_F_STUCK = {"stuck? press to skip this step", "Hängst du? Drücken überspringt", "¿Atascado? Pulsa para saltar"};
const L3 TX_F_SKIP = {"press: skip   hold: exit", "Drücken: überspringen   Halten: Ende", "pulsar: saltar   mantener: salir"};
const L3 TX_F_CHOOSE = {"turn: choose   press: ok", "Drehen: wählen   Drücken: ok", "girar: elegir   pulsar: ok"};
const L3 TX_F_NICK = {"turn: letter   press: add   OK: done", "Drehen, drücken: Name   OK: fertig",  // <= 36 chars: the knob map
                      "girar, pulsar: nombre   OK: listo"};                                        // takes the left of the footer
const L3 TX_F_HUMAN = {"press: I am a robot", "Drücken: ich bin ein Roboter", "pulsar: soy un robot"};
const L3 TX_DRUMS_ON = {"DRUMS ON - PLAY ALONG", "DRUMS AN - SPIEL MIT", "BATERÍA - TOCA ENCIMA"};
const L3 TX_PRESS_KNOB = {"PRESS THE BIG KNOB", "GROSSEN KNOPF DRÜCKEN", "PULSA EL BOTÓN GRANDE"};
const L3 TX_BACK = {"back", "zurück", "atrás"};
// The knobs lesson, step by step (2026-11-27: "what do I need to do so the green bar completes?"); %d = detents so far
const L3 TX_KNOBS_TURN = {"Turn the knobs below the display: more or less of an effect. Press one: on/off. %d of 8 turns.",
                          "Dreh die Knöpfe unter dem Display: mehr oder weniger Effekt. Drücken: an/aus. %d von 8 Rasten.",
                          "Gira los botones bajo la pantalla: más o menos efecto. Pulsar: on/off. %d de 8 pasos."};
const L3 TX_KNOBS_HOLD = {"Good! Now hold one of the four knobs down for a second: the next page of effects appears.",
                          "Gut! Jetzt einen der vier Knöpfe eine Sekunde gedrückt halten: die nächste Effekt-Seite erscheint.",
                          "¡Bien! Ahora mantén pulsado uno de los cuatro botones un segundo: aparece la siguiente página."};
// The drums lesson: the other hand opens a filter
const L3 TX_DRUMS_FILT_L = {"LEFT HAND: FILTER", "LINKE HAND: FILTER", "MANO IZQUIERDA: FILTRO"};
const L3 TX_DRUMS_FILT_R = {"RIGHT HAND: FILTER", "RECHTE HAND: FILTER", "MANO DERECHA: FILTRO"};
// The phone page: join by hand, the address if the app does not open by itself, and keeping it as an app
const L3 TX_PH_WIFI = {"WiFi", "WLAN", "WiFi"};
const L3 TX_PH_PASS = {"Password", "Passwort", "Clave"};
const L3 TX_PH_APP = {"No app? Open in the browser:", "Keine App? Im Browser öffnen:", "¿Sin app? Abre en el navegador:"};
const L3 TX_PH_OR = {"or", "oder", "o"};
const L3 TX_PH_KEEP = {"Keep it as an app:", "Als App speichern:", "Guárdala como app:"};
const L3 TX_PH_IOS = {"iPhone: Share > Home Screen", "iPhone: Teilen > Home-Bildschirm", "iPhone: Compartir > Inicio"};
const L3 TX_PH_ANDROID = {"Android: menu > Install app", "Android: Menü > App installieren", "Android: menú > Instalar app"};

// ---- personality everywhere (#18, persona.ino): a few lines per moment, %s = nickname ----
const L3 TX_P_HELLO[3] = {
  {"Hi %s. Ready when you are.", "Hallo %s. Bereit, wenn du es bist.", "Hola %s. Listo cuando tú lo estés."},
  {"Back again, %s? I knew it.", "Schon wieder da, %s? Wusste ich es doch.", "¿Otra vez aquí, %s? Lo sabía."},
  {"Good to see your hands, %s.", "Schön, deine Hände zu sehen, %s.", "Qué bien ver tus manos, %s."},
};
const L3 TX_P_FIRST[2] = {
  {"There you are.", "Da bist du ja.", "Ahí estás."},
  {"Ah, a hand. Let's go.", "Ah, eine Hand. Los geht's.", "Ah, una mano. Vamos."},
};
const L3 TX_P_WAKE[3] = {
  {"I was dreaming of sine waves.", "Ich habe von Sinuswellen geträumt.", "Soñaba con ondas sinusoidales."},
  {"Five more minutes...", "Noch fünf Minuten...", "Cinco minutos más..."},
  {"Awake. Mostly.", "Wach. Größtenteils.", "Despierto. Casi."},
};
const L3 TX_P_LONG[3] = {
  {"Ten minutes, %s. Your neighbours love you.", "Zehn Minuten, %s. Deine Nachbarn lieben dich.", "Diez minutos, %s. Tus vecinos te adoran."},
  {"Still going? Respect.", "Immer noch? Respekt.", "¿Sigues? Respeto."},
  {"Drink some water, %s. I'll wait.", "Trink mal Wasser, %s. Ich warte.", "Bebe agua, %s. Te espero."},
};
const L3 TX_P_HOP[3] = {
  {"Can't decide, %s?", "Kannst du dich nicht entscheiden, %s?", "¿No te decides, %s?"},
  {"They are all good. Pick one.", "Die sind alle gut. Nimm einen.", "Todos son buenos. Elige uno."},
  {"Sound shopping again?", "Wieder Klang-Shopping?", "¿Otra vez de compras de sonidos?"},
};
const L3 TX_P_LOUD[2] = {
  {"Maximum. Bold choice.", "Maximum. Mutig.", "Máximo. Valiente."},
  {"Louder than this I cannot. Sorry.", "Lauter kann ich nicht. Sorry.", "Más alto no puedo. Lo siento."},
};
const L3 TX_P_DRUMS[2] = {
  {"Ooh, a beat.", "Oh, ein Beat.", "Oh, un ritmo."},
  {"Now we are a band.", "Jetzt sind wir eine Band.", "Ahora somos una banda."},
};
const L3 TX_PERSONA_NAMES[3] = {{"off", "aus", "no"}, {"mild", "mild", "suave"}, {"on", "an", "sí"}};
