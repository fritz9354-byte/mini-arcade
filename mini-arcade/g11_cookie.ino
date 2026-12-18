// =====================================================================
// COOKIE
// Tippen = Keks klicken. Halten = Laden öffnen.
// Im Laden: Tippen = nächster Eintrag, Halten = kaufen.
// BACK = zurück zum Keks, EXIT = zurück zur Spiel-Auswahl.
// Der Stand (Kekse und Upgrades) wird gespeichert.
// =====================================================================

const char* const CK_NAMES[CK_N] = {"POWER", "CURSOR", "GRANDMA", "FARM", "MINE"};
const float CK_BASE[CK_N] = {40.0f, 15.0f, 100.0f, 1100.0f, 12000.0f};
const float CK_GROW[CK_N] = {1.7f, 1.15f, 1.15f, 1.15f, 1.15f};
const float CK_CPS[CK_N]  = {0.0f, 0.2f, 1.0f, 8.0f, 47.0f};   // Kekse pro Sekunde je Stufe
const uint32_t CK_MAX = 4000000000UL;
const uint32_t CK_NOBUY = 0xFFFFFFFFUL;
const int CK_LV_MAX = 99;

float ckFrac = 0;
bool ckShop = false;
bool ckDirty = false;
int ckSel = 0;                 // 0..CK_N-1 Upgrades, CK_N = BACK, CK_N+1 = EXIT
uint32_t ckClickAt = 0;
uint32_t ckSaveAt = 0;

// "+X" beim Klick: schwebt an einer zufälligen Stelle über dem Keks nach oben (mehrere gleichzeitig)
const int CK_POPS = 4;
const uint32_t CK_POP_MS = 700;
int8_t ckPopX[CK_POPS], ckPopY[CK_POPS];
uint32_t ckPopAt[CK_POPS];
bool ckPopOn[CK_POPS];
int ckPopNext = 0;

void ckPopSpawn() {
  ckPopX[ckPopNext] = (int8_t)random(2, 24);
  ckPopY[ckPopNext] = (int8_t)random(16, 33);
  ckPopAt[ckPopNext] = millis();
  ckPopOn[ckPopNext] = true;
  ckPopNext = (ckPopNext + 1) % CK_POPS;
}

uint32_t ckCost(int i) {
  float c = CK_BASE[i] * powf(CK_GROW[i], (float)ckLevel[i]);
  if (c > 3.9e9f) return CK_NOBUY;
  return (uint32_t)c;
}

float ckRate() {
  float r = 0;
  for (int i = 1; i < CK_N; i++) r += CK_CPS[i] * ckLevel[i];
  return r;
}

int ckClickPower() { return 1 + ckLevel[0]; }

void ckSave() {
  prefs.putUInt("ckC", ckCookies);
  for (int i = 0; i < CK_N; i++) prefs.putInt(CK_KEYS[i], ckLevel[i]);
  ckDirty = false;
  ckSaveAt = millis();
}

void ckAdd(uint32_t n) {
  ckCookies += n;
  if (ckCookies > CK_MAX) ckCookies = CK_MAX;
  ckDirty = true;
}

// Große Zahlen kurz: 12345 -> 12K, 12000000 -> 12M
void ckFmt(char* b, int n, uint32_t v) {
  if (v < 10000UL) snprintf(b, n, "%lu", (unsigned long)v);
  else if (v < 10000000UL) snprintf(b, n, "%luK", (unsigned long)(v / 1000UL));
  else snprintf(b, n, "%luM", (unsigned long)(v / 1000000UL));
}

void ckStart() {
  ckShop = false;
  ckSel = 0;
  ckClickAt = 0;
  for (int i = 0; i < CK_POPS; i++) ckPopOn[i] = false;
  ckSaveAt = millis();
  setPhase(PH_PLAY);
}

bool ckBuy(int i) {
  uint32_t c = ckCost(i);
  if (ckLevel[i] >= CK_LV_MAX || c > ckCookies) return false;
  ckCookies -= c;
  ckLevel[i]++;
  ckSave();
  return true;
}

void ckUpdate(float dt) {
  ckFrac += ckRate() * dt;
  if (ckFrac >= 1.0f) {
    uint32_t a = (uint32_t)ckFrac;
    ckFrac -= (float)a;
    ckAdd(a);
  }
  if (ckDirty && millis() - ckSaveAt > 15000UL) ckSave();

  if (!ckShop) {
    if (btn.tap) {
      ckAdd((uint32_t)ckClickPower());
      ckClickAt = millis();
      ckPopSpawn();
    }
    if (btn.longPress) {
      ckShop = true;
      ckSel = 0;
      blockButton(0);
    }
    return;
  }

  if (btn.tap) ckSel = (ckSel + 1) % (CK_N + 2);
  if (!btn.longPress) return;
  if (ckSel == CK_N) {
    ckShop = false;
  } else if (ckSel == CK_N + 1) {
    ckSave();
    gameExit();
    return;
  } else if (ckBuy(ckSel)) {
    screenFlash(60);
  }
  blockButton(0);
}

void ckDrawCookie(int cx, int cy, int r) {
  static const int8_t CHIPS[6][2] = {{-6, -5}, {3, -8}, {6, 0}, {-8, 2}, {-1, 3}, {-3, 8}};
  disc(cx, cy, r);
  color(0);
  for (int i = 0; i < 6; i++) box(cx + CHIPS[i][0], cy + CHIPS[i][1], 2, 2);
  color(1);
}

void ckDrawShop() {
  char a[16], b[24];
  if (ckSel >= CK_N) {
    font(FONT_BIG);
    txtC(18, ckSel == CK_N ? "BACK" : "EXIT");
    font(FONT_SMALL);
    txtC(28, ckSel == CK_N ? "TO COOKIE" : "TO MENU");
    return;
  }

  uint32_t c = ckCost(ckSel);
  bool maxed = ckLevel[ckSel] >= CK_LV_MAX || c == CK_NOBUY;

  font(FONT_BIG);
  txt(0, 9, CK_NAMES[ckSel]);
  font(FONT_MID);
  snprintf(b, sizeof(b), "x%d", ckLevel[ckSel]);
  txt(W - textWidth(b), 8, b);
  hline(0, 11, W);

  if (maxed) {
    txt(0, 20, "MAX");
  } else {
    ckFmt(a, sizeof(a), c);
    snprintf(b, sizeof(b), tr("COST %s"), a);
    txt(0, 20, b);
  }

  font(FONT_SMALL);
  if (ckSel == 0) {
    txt(0, 28, "+1 / CLICK");
  } else {
    int r10 = (int)(CK_CPS[ckSel] * 10.0f + 0.5f);
    snprintf(b, sizeof(b), tr("+%d.%d / SEC"), r10 / 10, r10 % 10);
    txt(0, 28, b);
  }

  ckFmt(a, sizeof(a), ckCookies);
  if (!maxed && c <= ckCookies && blink(600)) {
    txt(0, 36, "HOLD = BUY");
  } else {
    snprintf(b, sizeof(b), tr("HAVE %s"), a);
    txt(0, 36, b);
  }
}

void ckDraw() {
  char b[16];
  display.clearBuffer();

  if (ckShop) {
    ckDrawShop();
  } else {
    uint32_t since = millis() - ckClickAt;
    int r = since < 90 ? 11 : 13;
    ckDrawCookie(19, 20, r);

    font(FONT_BIG);
    ckFmt(b, sizeof(b), ckCookies);
    txt(38, 10, b);
    font(FONT_SMALL);
    txt(38, 17, "COOKIES");
    int r10 = (int)(ckRate() * 10.0f + 0.5f);
    snprintf(b, sizeof(b), "%d.%d/S", r10 / 10, r10 % 10);
    txt(38, 25, b);
    txt(36, 37, (millis() / 1500) % 2 ? "HOLD=SHOP" : "TAP=CLICK");

    font(FONT_SMALL);
    for (int i = 0; i < CK_POPS; i++) {
      if (!ckPopOn[i]) continue;
      uint32_t age = millis() - ckPopAt[i];
      if (age >= CK_POP_MS) {
        ckPopOn[i] = false;
        continue;
      }
      snprintf(b, sizeof(b), "+%d", ckClickPower());
      int y = ckPopY[i] - (int)(age / 55);              // steigt in 0,7 s um ca. 12 Pixel
      int w = textWidth(b);
      color(0);
      box(ckPopX[i] - 1, y - 6, w + 2, 8);               // dunkler Hintergrund, damit man es auf dem Keks lesen kann
      color(1);
      txt(ckPopX[i], y, b);
    }
  }

  if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
  present();
}
