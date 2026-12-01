// Range calibration by gesture: for 4 s the hand moves slowly from the closest to the farthest
// playing position above sensor 1 (pitch) or sensor 2 (modulation). The nearest and farthest
// valid readings become near/far (s2near/s2far), with a little margin.
// Commands: calib 1 | calib 2 | calib cancel  (also: encoder menu, app)
// Status lines: "CAL <sensor> <seconds left> <nearest mm> <farthest mm>" twice a second,
//   then "CAL done <sensor> <near> <far>" or "CAL error <sensor> <reason>".
volatile int calSensor = -1;  // 0 / 1 while calibrating
volatile uint16_t calMin = 0xFFFF, calMax = 0, calCount = 0;
uint32_t calStart = 0;
const uint32_t CAL_MS = 4000;

// Sensor task: every reading of the sensor being calibrated
void calibFeed(int sensor, uint16_t mm, uint8_t status) {
  if (sensor != calSensor || mm == NO_RANGE || mm < MIN_MM || mm > 1300 || status == 4) return;
  if (mm < calMin) calMin = mm;
  if (mm > calMax) calMax = mm;
  calCount = calCount + 1;
}

void calibStart(int sensor) {
  if (sensor < 0 || sensor > 1 || !sensorOk[sensor]) {
    emitf("CAL error %d sensor not ready", sensor + 1);
    return;
  }
  calMin = 0xFFFF;
  calMax = 0;
  calCount = 0;
  calStart = millis();
  calSensor = sensor;
  emitf("CAL %d %d - -", sensor + 1, (int)(CAL_MS / 1000));
}

void calibCancel() {
  if (calSensor < 0) return;
  emitf("CAL error %d cancelled", calSensor + 1);
  calSensor = -1;
}

// loop(): progress lines, then the result
void calibTick() {
  static uint32_t lastMsg = 0;
  int s = calSensor;
  if (s < 0) return;
  uint32_t el = millis() - calStart;
  if (el < CAL_MS) {
    if (millis() - lastMsg >= 500) {
      lastMsg = millis();
      if (calCount) emitf("CAL %d %d %u %u", s + 1, (int)((CAL_MS - el + 999) / 1000), calMin, calMax);
      else emitf("CAL %d %d - -", s + 1, (int)((CAL_MS - el + 999) / 1000));
    }
    return;
  }
  calSensor = -1;
  if (calCount < 5 || calMax < calMin + 60) {
    emitf("CAL error %d hand not seen over a big enough range (%u readings) - try again", s + 1, calCount);
    return;
  }
  int pNear = s == 0 ? P_NEAR : P_S2NEAR, pFar = s == 0 ? P_FAR : P_S2FAR;
  setParam(pNear, (float)calMin - 10);  // margin: the very ends are hard to hold
  // a hand reaches ~400-500 mm; anything farther was the ceiling or a shelf seen once (s2far ended at 1200 mm, 2026-11-15)
  setParam(pFar, fminf((float)calMax + 20, 600.0f));
  printParam(pNear);
  printParam(pFar);
  markDirty();
  emitf("CAL done %d %d %d", s + 1, (int)params[pNear], (int)params[pFar]);
}

// Seconds left of a running calibration (display), -1 = none
int calibSecondsLeft() {
  if (calSensor < 0) return -1;
  uint32_t el = millis() - calStart;
  return el >= CAL_MS ? 0 : (int)((CAL_MS - el + 999) / 1000);
}

void handleCalibCommand(const char *arg) {
  if (arg && !strcmp(arg, "cancel")) calibCancel();
  else if (arg && (!strcmp(arg, "1") || !strcmp(arg, "2"))) calibStart(atoi(arg) - 1);
  else emit("ERR usage: calib 1|2|cancel");
}
