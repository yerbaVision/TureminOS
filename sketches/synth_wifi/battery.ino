// Battery gauge: B+ of the TP4056 -> 100k -> GPIO 1 -> 100k -> GND (optional 100 nF at GPIO 1), so the ADC sees half
// the cell voltage (max. 2.1 V, the ADC reads up to ~3.1 V). ADC1, so it works while WiFi runs. Read every second,
// 16 samples, then smoothed (~10 s); percent from a LiPo discharge curve under light load.
// Without the divider the pin reads near 0 or noise: only 2.9-4.5 V counts as a battery, otherwise battPct = -1.
// While USB charges, the cell sits at the charge voltage (~4.1-4.2 V): the percent then reads high, that is expected.
const int BATT_PIN = 1;

// cell voltage (mV) -> percent, 5 % steps from 0 to 100
static const uint16_t BATT_CURVE[21] = {3270, 3610, 3690, 3710, 3730, 3750, 3770, 3790, 3800, 3820, 3840,
                                        3850, 3870, 3910, 3950, 3980, 4020, 4080, 4110, 4150, 4200};

int battPercentOf(int mv) {
  if (mv <= BATT_CURVE[0]) return 0;
  if (mv >= BATT_CURVE[20]) return 100;
  for (int i = 1; i <= 20; i++)
    if (mv < BATT_CURVE[i]) return (i - 1) * 5 + 5 * (mv - BATT_CURVE[i - 1]) / (BATT_CURVE[i] - BATT_CURVE[i - 1]);
  return 100;
}

void batteryTick() {
  static uint32_t last = 0;
  static float smooth = 0;
  static bool warned = false;
  uint32_t now = millis();
  if (now - last < 1000) return;
  last = now;
  if (params[P_BATT] < 0.5f) {
    battPct = -1;
    smooth = 0;
    return;
  }
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(BATT_PIN);
  float mv = sum / 16.0f * 2.0f;  // the divider halves
  // Main board V2 without a battery: the charger probes for a cell, so the pin jumps between its charge voltage
  // (~4.1-4.2 V, read as "94 %") and almost 0. A real cell never drops below 2.9 V: one such reading within the
  // last 60 s means there is no battery.
  static uint32_t badAt = 0;
  if (mv < 2900 || mv > 4500) {   // no divider, or nothing sensible on the pin
    badAt = now ? now : 1;
    battPct = -1;
    smooth = 0;
    return;
  }
  if (badAt && now - badAt < 60000) {
    battPct = -1;
    smooth = 0;
    return;
  }
  smooth = smooth < 1 ? mv : smooth + (mv - smooth) * 0.1f;
  battMv = (int)smooth;
  battPct = battPercentOf(battMv);
  // Charging? Neither board brings the charger's status pin to a GPIO, so it is read from the voltage: plugging in
  // lifts the cell at once (charge current x internal resistance) and it keeps rising, unplugging drops it, playing on
  // the battery lets it sink. History every 10 s (2 min): +15 mV over a minute = charging, -10 mV over 30 s = not.
  static float hist[12];
  static int histN = 0;
  static uint32_t histAt = 0;
  if (now - histAt >= 10000) {
    histAt = now;
    for (int i = 11; i > 0; i--) hist[i] = hist[i - 1];
    hist[0] = smooth;
    if (histN < 12) histN++;
    bool was = battCharging;
    if (histN > 6 && smooth - hist[6] >= 15) battCharging = true;
    if (histN > 3 && smooth - hist[3] <= -10) battCharging = false;
    if (battCharging != was) emitf("BATT %.2f V %d %%%s", battMv / 1000.0f, (int)battPct, battCharging ? " charging" : "");
  }
  static int sentPct = -1;
  static uint32_t sentAt = 0;
  if (battPct != sentPct || now - sentAt > 60000) {  // for the apps (header, Status & log)
    sentPct = battPct;
    sentAt = now;
    emitf("BATT %.2f V %d %%%s", battMv / 1000.0f, (int)battPct, battCharging ? " charging" : "");
  }
  if (battPct < BATT_LOW && !warned) {
    warned = true;
    menuToast("Battery low");
    emitf("BATT low %d %%", (int)battPct);
  } else if (battPct > BATT_LOW + 5) warned = false;
}

// "batt" command and the stats line
void batteryStatus() {
  if (battPct < 0) emitf("BATT none (raw %d mV at GPIO %d)", (int)analogReadMilliVolts(BATT_PIN), BATT_PIN);
  else emitf("BATT %.2f V %d %%%s", battMv / 1000.0f, (int)battPct, battCharging ? " charging" : "");
}
