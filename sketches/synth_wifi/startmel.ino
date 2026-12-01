// Own start melody (welcome 3): a short tune that lives only on this device (NVS "startmel"), not in the firmware.
// Sent over USB or WiFi in pieces (a command line holds 112 characters):
//   startmel clear <bpm>                      start a new melody
//   startmel add <step>:<len>:<n1>[,<n2>,<n3>] ...   hits (16th steps from the start, length in 16ths, MIDI notes)
//   startmel save                             store it (then "set welcome 3")
//   startmel play                             play it now
//   startmel                                  status: STARTMEL <n> hits <bpm> bpm
// Played on the guitar voice, the last hit rings out (audio.ino). tools: a MIDI file -> commands, see CLAUDE.md.
#include <Preferences.h>

void startMelLoad() {
  Preferences p;
  p.begin("startmel", true);
  startMelBpm = p.getFloat("bpm", 120);
  size_t len = p.getBytesLength("ev");
  startMelN = 0;
  if (len && len % sizeof(StartEv) == 0 && len <= sizeof(startMel)) {
    p.getBytes("ev", startMel, len);
    startMelN = len / sizeof(StartEv);
  }
  p.end();
}

static void startMelStatus() {
  emitf("STARTMEL %d hits %.1f bpm%s", startMelN, startMelBpm, (int)params[P_WELCOME] == 3 ? " (start sound)" : "");
}

void handleStartMelCommand(char *rest) {
  char *sub = rest ? strtok(rest, " \t") : nullptr;
  if (!sub) {
    startMelStatus();
    return;
  }
  if (!strcmp(sub, "clear")) {
    char *b = strtok(nullptr, " \t");
    startMelN = 0;
    startMelBpm = b ? constrain((float)atof(b), 30.0f, 300.0f) : 120;
  } else if (!strcmp(sub, "add")) {
    char *tok;
    while ((tok = strtok(nullptr, " \t")) && startMelN < START_EV_MAX) {
      int st = 0, len = 1;
      char notes[24] = "";
      if (sscanf(tok, "%d:%d:%23s", &st, &len, notes) != 3) continue;
      StartEv e = {(uint16_t)constrain(st, 0, 4000), (uint8_t)constrain(len, 1, 255), {0, 0, 0}};
      char *save, *n = strtok_r(notes, ",", &save);
      for (int k = 0; k < 3 && n; k++, n = strtok_r(nullptr, ",", &save)) e.n[k] = (uint8_t)constrain(atoi(n), 0, 127);
      startMel[startMelN++] = e;
    }
  } else if (!strcmp(sub, "save")) {
    Preferences p;
    p.begin("startmel", false);
    p.putFloat("bpm", startMelBpm);
    if (startMelN) p.putBytes("ev", startMel, startMelN * sizeof(StartEv));
    else p.remove("ev");
    p.end();
    emit("OK startmel saved");
  } else if (!strcmp(sub, "play")) {
    startMelReq = true;
  } else {
    emit("ERR usage: startmel [clear <bpm>|add <step>:<len>:<notes> ...|save|play]");
    return;
  }
  startMelStatus();
}
