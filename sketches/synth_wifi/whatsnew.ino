// What's new (#84, 2026-11-22): after an update the Turemin shows what is new (whatsnew.h, generated from CHANGELOG.md
// by tools/gen_whatsnew.py), and new menu entries (NEW_MENU) carry a small orange dot until they are used once.
// NVS "whatsnew": "shown" = CRCs of every entry already shown (blob, up to 64), so after an update only the entries it
// has not shown yet come up (none new = no page); used entries = one key "u<hash>" per label, so a used entry
// keeps no dot when NEW_MENU changes with a release. A brand-new device (firstBoot) gets the tutorial instead: no page, no dots.
// Devices from before this list (only the old "id") take everything as shown once.
//   whatsnew          show all entries again     whatsnew reset    dots back + every entry new again
#include <Preferences.h>

static bool wnPending = false;
static char (*wnLines)[44] = nullptr;  // wrapped text (PSRAM), built on the first draw
static int wnLineCount = -1;
static char *wnText = nullptr;          // the entries to show, one per line (PSRAM)

static void wnBuild(bool onlyNew, const bool *isNew) {
  if (!wnText) wnText = (char *)heap_caps_malloc(6000, MALLOC_CAP_SPIRAM);
  if (!wnText) return;
  int len = 0;
  wnText[0] = 0;
  for (int i = 0; i < WHATSNEW_N; i++) {
    if (onlyNew && !isNew[i]) continue;
    len += snprintf(wnText + len, 6000 - len, "%s\n", WHATSNEW_ENTRIES[i]);
    if (len >= 5990) break;
  }
  wnLineCount = -1;  // wrap again
}

// NVS key of a menu label: "u" + FNV-1a hash (keys are at most 15 characters)
String newMenuKey(const char *label) {
  uint32_t h = 2166136261u;
  for (const char *c = label; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
  char k[12];
  snprintf(k, sizeof(k), "u%08lx", (unsigned long)h);
  return String(k);
}

void whatsNewSetup() {  // after presetsSetup (firstBoot is known)
  Preferences p;
  p.begin("whatsnew", false);
  uint32_t shown[64];
  int ns = 0;
  size_t bl = p.getBytesLength("shown");
  if (bl && bl % 4 == 0 && bl <= sizeof(shown)) {
    p.getBytes("shown", shown, bl);
    ns = bl / 4;
  }
  bool legacy = !bl && p.isKey("id");  // shown the old whole-text page before: everything counts as shown
  bool isNew[64];
  int newCount = 0;
  for (int i = 0; i < WHATSNEW_N; i++) {
    isNew[i] = !firstBoot && !legacy;
    for (int k = 0; k < ns && isNew[i]; k++)
      if (shown[k] == WHATSNEW_CRC[i]) isNew[i] = false;
    newCount += isNew[i];
  }
  if (newCount || !bl) {  // remember the current entries (older ones drop out of the list with the changelog)
    p.putBytes("shown", WHATSNEW_CRC, WHATSNEW_N * 4);
    if (legacy) p.remove("id");
  }
  if (newCount) {
    wnBuild(true, isNew);
    wnPending = true;
  }
  // Used menu entries are stored by name (key "u<hash>" per label, 2026-11-25): a dot stays gone when NEW_MENU changes.
  // Before, a bit mask over the list positions was reset with every new list, so used entries showed their dot again.
  if (!p.isKey("u2")) {  // once: take over the old bit mask (only valid for the same list) / a new device has seen all
    uint32_t old = p.getUInt("mid", 0) == NEW_MENU_ID ? (uint32_t)p.getInt("seen", 0) : 0;
    for (int i = 0; i < NEW_MENU_N; i++)
      if (firstBoot || ((old >> i) & 1u)) p.putInt(newMenuKey(NEW_MENU[i]).c_str(), 1);
    p.putInt("u2", 1);
  }
  newSeenMask = 0;
  for (int i = 0; i < NEW_MENU_N; i++)
    if (p.isKey(newMenuKey(NEW_MENU[i]).c_str())) newSeenMask |= 1u << i;
  p.end();
  emitf("WHATSNEW %d new of %d entries", newCount, WHATSNEW_N);
}

// loop(): open the page once the start is over (logo, tutorial, nothing else on the screen)
void whatsNewTick() {
  if (!wnPending) return;
  if (millis() < 9000 || !bootLogoShown || tutStep >= 0 || otaActive || menuOpen || gameId || qrPage >= 0 ||
      jamSetupOn() || nearbyPromptOn() || standbyOn || calSensor >= 0)
    return;
  wnPending = false;
  whatsNewScroll = 0;
  whatsNewOpen = true;
  emitf("WHATSNEW %s", WHATSNEW_TITLE);
}

void whatsNewTurn(int dir) { whatsNewScroll = max(0, whatsNewScroll + dir); }
void whatsNewClose() { whatsNewOpen = false; }

static int newMenuIndex(const char *label) {
  for (int i = 0; i < NEW_MENU_N; i++)
    if (!strcmp(NEW_MENU[i], label)) return i;
  return -1;
}

// A row is new while it is in NEW_MENU and not used yet; a submenu row while one of its rows is
bool menuItemNew(const MenuItem &m) {
  if (m.type == M_SUB) {
    const MenuSection &s = SUBMENUS[m.param];
    for (int k = 1; k < s.count; k++)
      if (menuItemNew(s.items[k])) return true;
    return false;
  }
  int i = newMenuIndex(m.label);
  return i >= 0 && !((newSeenMask >> i) & 1u);
}

bool menuRowNew(int i) { return menuItemNew(curItem(i)); }
bool sectionRowNew(int sec, int i) { return menuItemNew(sectionItem(sec, i)); }
bool sectionHasNew(int sec) {
  for (int i = 1; i < sectionRows(sec); i++)
    if (sectionRowNew(sec, i)) return true;
  return false;
}

void menuMarkUsed(const MenuItem &m) {  // the row was pressed: its dot goes away (stored when it is quiet)
  int i = newMenuIndex(m.label);
  if (i < 0 || ((newSeenMask >> i) & 1u)) return;
  newSeenMask |= 1u << i;
  nvsIntLater("whatsnew", newMenuKey(m.label).c_str(), 1);
}

void drawNewDot(int x, int y) { frame.fillCircle(x, y, 3, 0xFC40); }  // orange

void drawWhatsNew() {
  if (!wnLines) wnLines = (char(*)[44])heap_caps_malloc(90 * 44, MALLOC_CAP_SPIRAM);
  if (!wnLines) { whatsNewOpen = false; return; }
  const int W = frame.width(), H = frame.height(), TOP = 34, ROW = 19;
  if (!wnText) wnBuild(false, nullptr);
  if (!wnText) { whatsNewOpen = false; return; }
  if (wnLineCount < 0) wnLineCount = wrapNotes(wnText, wnLines, 90, 236);  // a line holds 43 characters (wrapNotes)
  frame.fillScreen(C_BG);
  frame.setFont(&fonts::FreeSansBold9pt7b);
  frame.setTextDatum(textdatum_t::middle_left);
  frame.setTextColor(0xFC40);
  frame.drawString("What's new", 10, 14);
  frame.setFont(&fonts::Font0);
  frame.setTextDatum(textdatum_t::middle_right);
  frame.setTextColor(C_MUTED);
  char ver[48];
  snprintf(ver, sizeof(ver), "%s  %s", FW_VERSION, strcmp(WHATSNEW_TITLE, "Unreleased") ? WHATSNEW_TITLE : "");
  frame.drawString(ver, W - 10, 14);
  frame.drawFastHLine(8, 26, W - 16, C_LINE);
  const int SHOW = (H - 30 - TOP) / ROW;
  int n = wnLineCount, first = min(whatsNewScroll, max(0, n - SHOW));
  if (whatsNewScroll > first) whatsNewScroll = first;
  frame.setFont(&fonts::Font2);
  frame.setTextDatum(textdatum_t::top_left);
  for (int i = 0; i < SHOW && first + i < n; i++) {
    const char *l = wnLines[first + i];
    frame.setTextColor(l[0] == '-' ? C_TEXT : C_MUTED);
    frame.drawString(l, 12, TOP + i * ROW);
  }
  if (n > SHOW) {
    int h = SHOW * ROW, th = max(14, h * SHOW / n), ty = TOP + (h - th) * first / max(1, n - SHOW);
    frame.fillRoundRect(W - 8, TOP, 3, h, 1, C_PANEL);
    frame.fillRoundRect(W - 8, ty, 3, th, 1, C_MUTED);
  }
  drawWheelHints(n > SHOW ? "scroll" : "", "close", "close");
}

void handleWhatsNewCommand(char *rest) {
  char *a = rest ? strtok(rest, " \t") : nullptr;
  if (a && !strcmp(a, "reset")) {  // dots back, every entry new again (shown at the next start)
    newSeenMask = 0;
    Preferences p;
    p.begin("whatsnew", false);
    p.clear();
    p.putInt("u2", 1);  // no used entries (not the one-time migration again)
    p.end();
    emit("WHATSNEW reset: dots back, all entries new at the next start");
    return;
  }
  wnBuild(false, nullptr);  // all entries
  whatsNewScroll = 0;
  whatsNewOpen = true;
  emitf("WHATSNEW %s, %d entries, %d new menu entries, %d used", WHATSNEW_TITLE, WHATSNEW_N, NEW_MENU_N,
        __builtin_popcount(newSeenMask & ((1u << NEW_MENU_N) - 1)));
}
