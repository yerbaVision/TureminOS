// Looper: commands and status. The loop itself (record, overdub, playback in time with the transport)
// runs in the audio task in synth_wifi.ino.
//   loop rec     empty: record the next "looplen" bars, starting on the next bar line, then play them
//                waiting to record or recording: cancel.   playing: overdub on / off
//   loop stop    mute / unmute the loop (it keeps running in time)
//   loop clear   forget the loop
//   loop         status: "LOOP <state> <bars> <muted 0|1>", also sent whenever it changes
// What is recorded: the instrument with its effects, in stereo. Not the drums and the metronome,
// they keep running live. The loop lives in memory only and is gone after a restart.

const char *const LOOP_STATES[5] = {"empty", "armed", "rec", "play", "dub"};

void loopStatus() {
  emitf("LOOP %s %d %d", LOOP_STATES[constrain((int)loopState, 0, 4)], (int)loopBars, loopMuted ? 1 : 0);
}

// Called from loop(): tell the apps when the state changed (the audio task must not print)
void looperTick() {
  static int lastState = -1;
  static bool lastMuted = false;
  if (loopState == lastState && loopMuted == lastMuted) return;
  lastState = loopState;
  lastMuted = loopMuted;
  loopStatus();
}

void loopRequest(int cmd) {  // 1 record / overdub, 2 play / stop, 3 clear
  if (!loopBuf) {
    emit("ERR looper has no memory");
    return;
  }
  loopCmd = cmd;
}

void handleLoopCommand(const char *what) {
  if (!what) loopStatus();
  else if (!strcmp(what, "rec")) loopRequest(1);
  else if (!strcmp(what, "stop")) loopRequest(2);
  else if (!strcmp(what, "clear")) loopRequest(3);
  else emit("ERR usage: loop rec | stop | clear");
}
