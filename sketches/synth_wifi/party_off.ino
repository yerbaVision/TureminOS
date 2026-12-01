// Public TureminOS: the Alles1 party mode and its party games are not part of this build (see alles1.h).
// The functions the rest of the firmware calls do nothing; alles1On() is always false.
volatile bool a1Attract = false;

bool alles1On() { return false; }
int portalIdx() { return 0; }
const char *portalSoundName(int portal, int s) { return "-"; }
void alles1Announce() {}
void alles1Enter() {}
void alles1ExitPress() {}
void alles1Tick() {}
void alles1Command(const char *a) { emit("ERR the party mode is not part of this build"); }
void drawAlles1Attract() {}

static void partyNone() { gameId = GAME_NONE; }
void runnerStart() { partyNone(); }
void runnerPress() {}
void drawRunner() {}
void runnerLights(float (*px)[3]) {}
void policeStart() { partyNone(); }
void policePress() {}
void drawPolice() {}
void policeLights(float (*px)[3]) {}
void discoStart() { partyNone(); }
void discoPress() {}
void drawDisco() {}
void discoLights(float (*px)[3]) {}
void divaStart() { partyNone(); }
void divaPress() {}
void drawDiva() {}
void divaLights(float (*px)[3]) {}
void mandalaStart() { partyNone(); }
void mandalaPress() {}
void drawMandala() {}
void mandalaLights(float (*px)[3]) {}
void scannerStart() { partyNone(); }
void scannerPress() {}
void scannerKnob(int k) {}
void scannerTest(int hands) {}
void drawScanner() {}
void scannerLights(float (*px)[3]) {}
