// Which hardware is this? The main board V2.x has the knob chip TCA9555 at 0x20 on the main I2C bus; the breadboard and
// perfboard Turemins (DevKit) have nothing there. Checked by the chip's power-on registers (polarity 0x04/0x05 = 0x00,
// configuration 0x06/0x07 = 0xFF; knobs.ino only reads the ports) so a stray device at 0x20 is not taken for it.
// Runs right after loadSaved(), before the display, I2S and anything that writes GPIO 48.
//
// On V2 the pins mean something else than on the DevKit:
// - GPIO 48 enables the sensors' regulator (DevKit: RGB LED) -> senspwr on, every start
// - the speaker amp has its own I2S on GPIO 41/42/2 -> i2s2 on, every start
// - GPIO 16 is the headphone detect (low without headphones) and must not get the button pull-up: through R25 it would
//   lift HP_MUTE to ~2 V and mute the speaker. V2 has no buttons -> buttons off (buttons.ino)
// - first start on a V2 board only: 2.8" display and volume wheel on (changeable afterwards, NVS "board"/"v2init")
// - pitch hand on the right (J8, swapsens 1), set once per board, also on boards set up before this rule
//   (NVS "board"/"v2right"); Device > Sensors > Pitch hand can change it afterwards and it stays changed

const uint8_t BOARD_V2_TCA = 0x20;

bool detectBoardV2() {
  Wire.begin(SDA_PIN, SCL_PIN, 100000);
  uint8_t reg[4];
  bool ok = true;
  for (int i = 0; i < 4 && ok; i++) {
    Wire.beginTransmission(BOARD_V2_TCA);
    Wire.write(0x04 + i);
    ok = Wire.endTransmission(false) == 0 && Wire.requestFrom(BOARD_V2_TCA, (uint8_t)1) == 1;
    if (ok) reg[i] = Wire.read();
  }
  Wire.end();  // initBus() starts the bus properly later
  return ok && reg[0] == 0x00 && reg[1] == 0x00 && reg[2] == 0xFF && reg[3] == 0xFF;
}

// What "defaults" and the first start give a V2 board
void boardDefaults() {
  if (!boardV2) return;
  params[P_DISP28] = 1;
  params[P_VOLWHEEL] = 1;
  params[P_SWAPSENS] = 1;
}

void detectBoard() {
  boardV2 = detectBoardV2();
  if (!boardV2) {
    Serial.println("Board: DevKit (breadboard/perfboard)");
    return;
  }
  params[P_SENSPWR] = 1;
  params[P_I2S2] = 1;
  Preferences p;
  p.begin("board", false);
  bool first = !p.getBool("v2init", false);
  bool pitchRight = !p.getBool("v2right", false);
  if (first) boardDefaults();
  else if (pitchRight) params[P_SWAPSENS] = 1;
  if (first || pitchRight) {
    storeParams();  // before the flags: a power cut now must not lose the V2 defaults
    p.putBool("v2init", true);
    p.putBool("v2right", true);
  }
  p.end();
  Serial.printf("Board: main board V2 (TCA9555 at 0x%02X)%s\n", BOARD_V2_TCA, first ? ", first start: V2 defaults set" : "");
}
