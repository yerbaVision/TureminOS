// Languages (#11): `lang` 0 English, 1 Deutsch, 2 Español (setup). tx() picks the text from an L3 (lang_texts.h).
// The display fonts are ASCII only: drawTx() writes the base letter and draws the mark over it (two dots for
// ä ö ü, a short stroke for á é í ó ú, a wave for ñ); ß -> ss, ¡ -> i (looks the same), ¿ is left out.

const char *tx(const L3 &t) {
  int l = (int)params[P_LANG];
  return l == 1 ? t.de : l == 2 ? t.es : t.en;
}

// A menu label in the chosen language (MENU_TX is sorted: binary search); names and games stay English
const char *menuTx(const char *en) {
  int l = (int)params[P_LANG];
  if (!l || !en) return en;
  int lo = 0, hi = MENU_TX_COUNT - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2, c = strcmp(en, MENU_TX[mid].en);
    if (!c) return l == 1 ? MENU_TX[mid].de : MENU_TX[mid].es;
    if (c < 0) hi = mid - 1;
    else lo = mid + 1;
  }
  return en;
}

enum { MK_DOTS = 1, MK_ACUTE, MK_TILDE };

// UTF-8 -> ASCII for the font; pos/mark: where to draw which mark (up to 24)
static int txAscii(const char *in, char *out, int outLen, uint8_t *pos, uint8_t *mark, int &n) {
  int o = 0;
  n = 0;
  for (const unsigned char *p = (const unsigned char *)in; *p && o < outLen - 3; p++) {
    if (*p == 0xC2 && p[1]) {  // ¡ ¿ ·
      unsigned char c = *++p;
      if (c == 0xA1) out[o++] = 'i';
      else if (c == 0xB7) out[o++] = '-';
      continue;  // ¿ and the rest: left out
    }
    if (*p == 0xC3 && p[1]) {
      unsigned char c = *++p;
      if (c == 0x9F) { out[o++] = 's'; out[o++] = 's'; continue; }
      char base = 0;
      int m = 0;
      switch (c) {
        case 0xA4: base = 'a'; m = MK_DOTS; break;
        case 0xB6: base = 'o'; m = MK_DOTS; break;
        case 0xBC: base = 'u'; m = MK_DOTS; break;
        case 0x84: base = 'A'; m = MK_DOTS; break;
        case 0x96: base = 'O'; m = MK_DOTS; break;
        case 0x9C: base = 'U'; m = MK_DOTS; break;
        case 0xA1: base = 'a'; m = MK_ACUTE; break;
        case 0xA9: base = 'e'; m = MK_ACUTE; break;
        case 0xAD: base = 'i'; m = MK_ACUTE; break;
        case 0xB3: base = 'o'; m = MK_ACUTE; break;
        case 0xBA: base = 'u'; m = MK_ACUTE; break;
        case 0x81: base = 'A'; m = MK_ACUTE; break;
        case 0x89: base = 'E'; m = MK_ACUTE; break;
        case 0x8D: base = 'I'; m = MK_ACUTE; break;
        case 0x93: base = 'O'; m = MK_ACUTE; break;
        case 0x9A: base = 'U'; m = MK_ACUTE; break;
        case 0xB1: base = 'n'; m = MK_TILDE; break;
        case 0x91: base = 'N'; m = MK_TILDE; break;
      }
      if (!base) { out[o++] = '?'; continue; }
      if (n < 24) { pos[n] = o; mark[n] = m; n++; }
      out[o++] = base;
      continue;
    }
    if (*p >= 0x80) continue;  // other UTF-8: skip
    out[o++] = *p;
  }
  out[o] = 0;
  return o;
}

int txWidth(const char *text) {
  char buf[200];
  uint8_t pos[24], mark[24];
  int n;
  txAscii(text, buf, sizeof(buf), pos, mark, n);
  return frame.textWidth(buf);
}

// Draws text at (x, y) = top left, or top centre with center
void drawTx(const char *text, int x, int y, bool center, uint16_t col) {
  char buf[200];
  uint8_t pos[24], mark[24];
  int n;
  txAscii(text, buf, sizeof(buf), pos, mark, n);
  frame.setTextColor(col);
  frame.setTextDatum(textdatum_t::top_left);
  int w = frame.textWidth(buf), fh = frame.fontHeight();
  int x0 = center ? x - w / 2 : x;
  frame.drawString(buf, x0, y);
  for (int i = 0; i < n; i++) {
    char pre[200];
    memcpy(pre, buf, pos[i]);
    pre[pos[i]] = 0;
    char one[2] = {buf[pos[i]], 0};
    int cx = x0 + frame.textWidth(pre) + frame.textWidth(one) / 2;
    bool upper = one[0] >= 'A' && one[0] <= 'Z';
    // just above the letter. Font0 (8 px) has no room: single pixels; Font2 (16 px) has 2 rows above its capitals;
    // the big fonts get room cleared above the capital (as in drawDE)
    bool tiny = fh <= 10, small = fh <= 16;
    int r = tiny ? 0 : max(1, fh / 14), gap = tiny ? 1 : max(2, fh / 7);
    int my = upper ? (tiny ? y - 1 : small ? y + 1 : y - fh / 8) : (tiny ? y : y + fh / 5);
    if (upper && !small) frame.fillRect(cx - gap - r - 1, y - 2, 2 * (gap + r) + 3, max(3, fh / 6), C_BG);
    if (mark[i] == MK_DOTS) {
      frame.fillCircle(cx - gap, my, r, col);
      frame.fillCircle(cx + gap, my, r, col);
    } else if (mark[i] == MK_ACUTE) {
      if (one[0] == 'i') frame.fillRect(cx - r - 1, my - r - 1, 2 * r + 3, 2 * r + 3, C_BG);  // í: the stroke instead of the dot
      int len = max(3, fh / 5);
      frame.drawWideLine(cx - len / 3, my + r, cx + len * 2 / 3, my - len + r, max(1.2f, fh / 12.0f), col);
    } else if (mark[i] == MK_TILDE) {
      int wv = max(4, fh / 3);
      for (int k = 0; k <= wv; k++) {
        float t = (float)k / wv;
        int yy = my + (int)roundf(-sinf(t * 2 * PI_F) * max(1, fh / 14));
        frame.fillRect(cx - wv / 2 + k, yy, 1, max(1, fh / 12), col);
      }
    }
  }
}

// Like drawString with middle_left datum (menu rows, headers)
void drawTxMid(const char *text, int x, int cy, uint16_t col) {
  drawTx(text, x, cy - frame.fontHeight() / 2, false, col);
}

// Word wrap into width w; returns the y below the text
int drawWrapTx(const char *text, int x, int y, int w, bool center, uint16_t col, int lineH) {
  char line[200] = "", trial[200];
  const char *p = text;
  while (*p) {
    const char *sp = strchr(p, ' ');
    int wl = sp ? sp - p : strlen(p);
    bool full = snprintf(trial, sizeof(trial), "%s%s%.*s", line, line[0] ? " " : "", wl, p) >= (int)sizeof(trial);  // too long = new line
    if (line[0] && (full || txWidth(trial) > w)) {
      drawTx(line, x, y, center, col);
      y += lineH;
      snprintf(line, sizeof(line), "%.*s", wl, p);
    } else strlcpy(line, trial, sizeof(line));
    p += wl;
    while (*p == ' ') p++;
  }
  if (line[0]) {
    drawTx(line, x, y, center, col);
    y += lineH;
  }
  return y;
}

// The player as the tutorial got to know them (NVS "user"): nickname, generation, job
void userLoad() {
  Preferences p;
  p.begin("user", true);
  strlcpy(userNick, p.getString("nick", "").c_str(), sizeof(userNick));
  userGen = p.getInt("gen", -1);
  userJob = p.getInt("job", -1);
  p.end();
}

void userStore() {
  Preferences p;
  p.begin("user", false);
  p.putString("nick", userNick);
  p.putInt("gen", userGen);
  p.putInt("job", userJob);
  p.end();
}

const char *userName() { return userNick[0] ? userNick : tx(TX_STRANGER); }
