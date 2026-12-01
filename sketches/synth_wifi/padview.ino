// Game controller view (2026-11-22): a picture of the controller with what each button does. The controller itself
// is paired with the phone / computer; the app (ui/index.html, Remote > Game controller) sends what is pressed:
//   padview [on|off|toggle]   show / hide the page (the app: the Home button; menu: Device > Help > Game controller)
//   padhit <n>                button n (standard gamepad numbering) was pressed: it lights up for a moment
//   padgyro <text>            a short line about the motion control ("Tilt: Whammy"), "-" = none
// The labels must match PAD_PRESS / PAD_LABELS in the app.
static char padGyroLine[32] = "";

void padViewCommand(char *rest) {
  char *cmd = rest ? strtok(rest, " \t") : nullptr;
  if (!cmd || !strcmp(cmd, "toggle")) padViewOpen = !padViewOpen;
  else if (!strcmp(cmd, "on")) padViewOpen = true;
  else if (!strcmp(cmd, "off")) padViewOpen = false;
  if (padViewOpen) menuOpen = false;
}

void padHitCommand(char *arg) {
  int n = arg ? atoi(arg) : -1;
  if (n >= 0 && n < 18) padHitAt[n] = millis() | 1;
}

void padGyroCommand(char *rest) {
  if (!rest || !strcmp(rest, "-")) padGyroLine[0] = 0;
  else strlcpy(padGyroLine, rest, sizeof(padGyroLine));
}

bool padHitRecent() {
  uint32_t now = millis();
  for (int i = 0; i < 18; i++)
    if (padHitAt[i] && now - padHitAt[i] < 350) return true;
  return false;
}

static bool padLit(int i) { return padHitAt[i] && millis() - padHitAt[i] < 350; }

// one legend line: lit while its button was just pressed
static void padLegend(int x, int y, const char *key, const char *txt, bool lit) {
  frame.setFont(&fonts::Font2);
  frame.setTextDatum(textdatum_t::middle_left);
  frame.setTextColor(lit ? 0xFC40 : C_ACCENT);
  frame.drawString(key, x, y);
  frame.setTextColor(lit ? 0xFC40 : C_TEXT);
  frame.drawString(txt, x + 44, y);
}

void drawPadView() {
  const int W = frame.width();
  frame.fillScreen(C_BG);
  frame.setFont(&fonts::FreeSansBold9pt7b);
  frame.setTextDatum(textdatum_t::middle_left);
  frame.setTextColor(C_ACCENT);
  frame.drawString("Game controller", 10, 13);
  frame.drawFastHLine(8, 25, W - 16, C_LINE);
  const int cx = W / 2, cy = 84;
  uint16_t body = C_PANEL, edge = C_MUTED;
  // body: a wide rounded top, two grips
  frame.fillRoundRect(cx - 62, cy - 34, 124, 50, 20, body);
  frame.fillCircle(cx - 50, cy + 14, 22, body);
  frame.fillCircle(cx + 50, cy + 14, 22, body);
  frame.drawRoundRect(cx - 62, cy - 34, 124, 50, 20, edge);
  // shoulder buttons L/R (4/5) and triggers ZL/ZR (6/7)
  frame.fillRoundRect(cx - 58, cy - 44, 34, 8, 3, padLit(6) ? 0xFC40 : edge);
  frame.fillRoundRect(cx + 24, cy - 44, 34, 8, 3, padLit(7) ? 0xFC40 : edge);
  frame.fillRoundRect(cx - 58, cy - 36, 34, 4, 2, padLit(4) ? 0xFC40 : C_TEXT);
  frame.fillRoundRect(cx + 24, cy - 36, 34, 4, 2, padLit(5) ? 0xFC40 : C_TEXT);
  // left stick (10) up left, D-pad (12-15) below, right stick (11) below right, ABXY up right
  int lsx = cx - 40, lsy = cy - 14, dpx = cx - 22, dpy = cy + 8, rsx = cx + 22, rsy = cy + 8, abx = cx + 40, aby = cy - 14;
  frame.fillCircle(lsx, lsy, 9, C_BG); frame.drawCircle(lsx, lsy, 9, edge);
  frame.fillCircle(rsx, rsy, 9, C_BG); frame.drawCircle(rsx, rsy, 9, edge);
  bool dl = padLit(12) || padLit(13) || padLit(14) || padLit(15);
  frame.fillRect(dpx - 8, dpy - 3, 16, 6, dl ? 0xFC40 : C_TEXT);
  frame.fillRect(dpx - 3, dpy - 8, 6, 16, dl ? 0xFC40 : C_TEXT);
  const int AB[4][3] = {{0, 0, 7}, {1, 7, 0}, {2, -7, 0}, {3, 0, -7}};  // button, dx, dy: B bottom, A right, Y left, X top
  for (auto &b : AB) frame.fillCircle(abx + b[1], aby + b[2], 3, padLit(b[0]) ? 0xFC40 : C_TEXT);
  frame.fillRect(cx - 14, cy - 22, 6, 2, padLit(8) ? 0xFC40 : C_TEXT);                 // minus
  frame.fillRect(cx + 8, cy - 22, 6, 2, padLit(9) ? 0xFC40 : C_TEXT);                  // plus
  frame.fillRect(cx + 10, cy - 24, 2, 6, padLit(9) ? 0xFC40 : C_TEXT);
  frame.drawCircle(cx + 7, cy - 6, 3, padLit(16) ? 0xFC40 : C_TEXT);                    // home
  // legend in two columns (same texts as the app)
  const int Y0 = 140, DY = 15, LX = 12, RX = 166;
  padLegend(LX, Y0, "ZL", "Hold", padLit(6));
  padLegend(LX, Y0 + DY, "L", "prev. sound", padLit(4));
  padLegend(LX, Y0 + 2 * DY, "-", "metronome", padLit(8));
  padLegend(LX, Y0 + 3 * DY, "stick", "filter / reso", padLit(10));
  padLegend(LX, Y0 + 4 * DY, "D-pad", "menu knob", dl);
  padLegend(RX, Y0, "ZR", "drum fill", padLit(7));
  padLegend(RX, Y0 + DY, "R", "next sound", padLit(5));
  padLegend(RX, Y0 + 2 * DY, "+", "drums", padLit(9));
  padLegend(RX, Y0 + 3 * DY, "A / B", "press / back", padLit(1) || padLit(0));
  padLegend(RX, Y0 + 4 * DY, "X / Y", "mute / reverb", padLit(3) || padLit(2));
  padLegend(RX, Y0 + 5 * DY, "stick", "reverb / echo", padLit(11));
  padLegend(LX, Y0 + 5 * DY, "Capt.", "surprise chords", padLit(17));
  frame.setFont(&fonts::Font0);
  frame.setTextDatum(textdatum_t::middle_right);
  frame.setTextColor(C_MUTED);
  frame.drawString("Home = this page", W - 10, 13);
  if (padGyroLine[0]) {  // motion: instead of the Home hint at the top right
    frame.fillRect(W - 120, 4, 112, 18, C_BG);
    frame.setFont(&fonts::Font0);
    frame.setTextDatum(textdatum_t::middle_right);
    frame.setTextColor(C_AMBER);
    frame.drawString(padGyroLine, W - 10, 13);
  }
  drawWheelHints("", "close", "close");
}
