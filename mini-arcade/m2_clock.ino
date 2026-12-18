// =====================================================================
// UHR
// Läuft mit millis() weiter, auch im Schlafmodus. Ohne Strom geht die
// Zeit verloren: Sie wird jede Minute gespeichert und läuft nach dem
// Einstecken dort weiter (mit "?", bis man sie neu stellt).
// Nach RESET (Strom war nicht weg) läuft sie normal weiter.
// Tippen = anderes Aussehen (nach dem letzten kommt BACK = zur CLOCK-Auswahl),
// Halten = Einstellungen (Uhr stellen, 24/7)
// "?" oben rechts = Uhr nicht gestellt (Strom war weg)
// =====================================================================

#define FONT_CLOCK_BIG u8g2_font_logisoso20_tn
#define FONT_CLOCK_MID u8g2_font_logisoso16_tn

const uint32_t CLOCK_SAVE_MS = 60000UL;
const int CLOCK_STYLES = 3;

uint32_t clkBaseSec = 12UL * 3600;   // Sekunden seit "Tag 0"
uint32_t clkBaseMs = 0;
uint32_t clkLastSave = 0;
bool clkValid = false;               // false = seit dem Einstecken nicht gestellt
bool clock24 = true;                 // Uhr bleibt immer an
int clockStyle = 0;

// Kopie der Uhrzeit im RTC-Speicher: übersteht RESET, aber nicht Strom weg
RTC_NOINIT_ATTR uint32_t rtcMagic;
RTC_NOINIT_ATTR uint32_t rtcTime;
RTC_NOINIT_ATTR uint32_t rtcCheck;
const uint32_t RTC_MAGIC = 0xC10C4B1DUL;
uint32_t rtcLastWrite = 0;

// Kleine Verschiebung gegen Einbrennen (Buddy und Uhr)
int burnX = 0, burnY = 0;
uint32_t burnNext = 0;

uint32_t timeNow() { return clkBaseSec + (millis() - clkBaseMs) / 1000; }
int clockHour() { return (timeNow() / 3600) % 24; }
int clockMin() { return (timeNow() / 60) % 60; }
int clockSec() { return timeNow() % 60; }

bool isNight() {
  if (!clkValid) return false;
  int h = clockHour();
  return h >= 22 || h < 7;
}

void clockText(char* buf, int n) {
  snprintf(buf, n, "%02d:%02d", clockHour(), clockMin());
}

void clockSave() {
  prefs.putUInt("clk", timeNow());
  clkLastSave = millis();
}

void clockLoad() {
  clkBaseMs = millis();
  clkLastSave = millis();
  if (rtcMagic == RTC_MAGIC && rtcCheck == (rtcTime ^ RTC_MAGIC)) {
    // Nur RESET: Die Uhr stimmt noch (ein Reset dauert etwa 1 s)
    clkBaseSec = rtcTime + 1;
    clkValid = true;
  } else {
    clkBaseSec = prefs.getUInt("clk", 12UL * 3600);
    clkValid = false;
  }
  clock24 = prefs.getInt("clk24", 1) != 0;
  clockStyle = clampi(prefs.getInt("clkS", 0), 0, CLOCK_STYLES - 1);
}

// Stellt die Uhr. Liegt die neue Zeit deutlich vor der alten,
// ist inzwischen ein neuer Tag angebrochen.
// Wird die Uhr nach dem Einstecken zum ersten Mal gestellt, ist der
// Sprung echte Zeit ohne Strom (ein LIVE-Pet holt sie nach). Sonst ist
// es nur eine Korrektur und zählt nicht.
void clockSetTo(int h, int m) {
  bool realGap = !clkValid && prefs.getInt("clkEver", 0) != 0;
  clockSetRaw(h, m);
  if (!realGap) petRebase();
  prefs.putInt("clkEver", 1);
}

void clockSetRaw(int h, int m) {
  uint32_t now = timeNow();
  uint32_t t = (now / 86400UL) * 86400UL + (uint32_t)h * 3600 + (uint32_t)m * 60;
  if (t < now && now - t > 7200UL) t += 86400UL;
  clkBaseSec = t;
  clkBaseMs = millis();
  clkValid = true;
  clockSave();
}

// Uhr aus dem Internet stellen (mit Sekunden). Gleiche Regeln wie clockSetTo.
void clockSetFromNet(int h, int m, int s) {
  bool realGap = !clkValid && prefs.getInt("clkEver", 0) != 0;
  uint32_t now = timeNow();
  uint32_t t = (now / 86400UL) * 86400UL + (uint32_t)h * 3600 + (uint32_t)m * 60 + (uint32_t)s;
  if (t < now && now - t > 7200UL) t += 86400UL;
  clkBaseSec = t;
  clkBaseMs = millis();
  clkValid = true;
  clockSave();
  if (!realGap) petRebase();
  prefs.putInt("clkEver", 1);
}

// Jede Runde aufrufen: hält die Rechnung klein und speichert ab und zu
void clockTick() {
  uint32_t el = millis() - clkBaseMs;
  if (el >= 60000UL) {
    clkBaseSec += el / 1000;
    clkBaseMs += (el / 1000) * 1000;
  }
  if (millis() - clkLastSave >= CLOCK_SAVE_MS) clockSave();

  if (millis() - rtcLastWrite >= 1000) {
    rtcLastWrite = millis();
    rtcTime = timeNow();
    rtcCheck = rtcTime ^ RTC_MAGIC;
    rtcMagic = clkValid ? RTC_MAGIC : 0;
  }

  if ((int32_t)(millis() - burnNext) >= 0) {
    static const int8_t OFFS[8][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}};
    static int k = 0;
    k = (k + 1) % 8;
    burnX = OFFS[k][0];
    burnY = OFFS[k][1];
    burnNext = millis() + 120000UL;
  }
}

bool clockBackPage = false;          // nach dem letzten Design: BACK-Seite

void clockOpen() {
  setOrientation(false);
  mode = MODE_CLOCK;
  clockBackPage = false;
  blockButton(0);
}

void clockUpdate(float dt) {
  (void)dt;
  if (btn.tap) {
    if (clockBackPage) {
      clockBackPage = false;
      clockStyle = 0;
    } else if (clockStyle == CLOCK_STYLES - 1) {
      clockBackPage = true;
    } else {
      clockStyle++;
    }
    if (!clockBackPage) prefs.putInt("clkS", clockStyle);
  }
  if (btn.longPress) {
    if (clockBackPage) clockHubOpen();
    else settingsOpenPage(SP_CLOCK);
  }
}

void clockDrawAnalog(int cx, int cy, int r) {
  circle(cx, cy, r);
  for (int i = 0; i < 12; i++) {
    float a = i * 0.5236f;
    int len = (i % 3 == 0) ? 3 : 1;
    for (int k = 0; k < len; k++) {
      pixel(cx + (int)lroundf(sinf(a) * (r - 2 - k)), cy - (int)lroundf(cosf(a) * (r - 2 - k)));
    }
  }
  uint32_t t = timeNow() % 43200UL;
  float ah = t / 43200.0f * 6.2832f;
  float am = (t % 3600) / 3600.0f * 6.2832f;
  float as = (t % 60) / 60.0f * 6.2832f;
  line(cx, cy, cx + (int)lroundf(sinf(ah) * (r * 0.5f)), cy - (int)lroundf(cosf(ah) * (r * 0.5f)));
  line(cx + 1, cy, cx + 1 + (int)lroundf(sinf(ah) * (r * 0.5f)), cy - (int)lroundf(cosf(ah) * (r * 0.5f)));
  line(cx, cy, cx + (int)lroundf(sinf(am) * (r * 0.8f)), cy - (int)lroundf(cosf(am) * (r * 0.8f)));
  pixel(cx + (int)lroundf(sinf(as) * (r - 3)), cy - (int)lroundf(cosf(as) * (r - 3)));
  disc(cx, cy, 1);
}

void clockDraw() {
  char buf[12];
  display.clearBuffer();
  int ox = burnX, oy = burnY;

  if (clockBackPage) {
    drawBackPage();
    if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
    present();
    return;
  }

  if (clockStyle == 0) {
    // Groß: HH:MM, darunter Sekunden als Balken
    font(FONT_CLOCK_BIG);
    clockText(buf, sizeof(buf));
    txt((W - textWidth(buf)) / 2 + ox, 26 + oy, buf);
    int s = clockSec();
    hline(4 + ox, 33 + oy, (s * 64) / 59);
    pixel(4 + ox, 34 + oy);
    pixel(67 + ox, 34 + oy);
  } else if (clockStyle == 1) {
    // HH:MM mit Sekunden
    font(FONT_CLOCK_MID);
    clockText(buf, sizeof(buf));
    int w = textWidth(buf);
    int x = (W - w - 13) / 2 + ox;
    txt(x, 27 + oy, buf);
    font(FONT_MID);
    snprintf(buf, sizeof(buf), "%02d", clockSec());
    txt(x + w + 3, 27 + oy, buf);
  } else {
    // Analog mit kleiner Digitalzeit daneben
    clockDrawAnalog(20 + ox, 20 + oy, 18);
    font(FONT_MID);
    clockText(buf, sizeof(buf));
    txt(43 + ox, 23 + oy, buf);
  }

  if (!clkValid && blink(1000)) {
    font(FONT_SMALL);
    txt(66, 6, "?");
  }
  present();
}

// =====================================================================
// UHR STELLEN
// Tippen = +1, Halten = nächste Stelle. Nach der letzten Stelle: fertig.
// =====================================================================

int csField = 0;          // 0 Stunde, 1 Minuten-Zehner, 2 Minuten-Einer
int csH = 12, csM10 = 0, csM1 = 0;

void clockSetOpen() {
  csField = 0;
  csH = clockHour();
  csM10 = clockMin() / 10;
  csM1 = clockMin() % 10;
  setOrientation(false);
  mode = MODE_CLOCKSET;
  blockButton(0);
}

void clockSetUpdate(float dt) {
  (void)dt;
  if (btn.tap) {
    if (csField == 0) csH = (csH + 1) % 24;
    else if (csField == 1) csM10 = (csM10 + 1) % 6;
    else csM1 = (csM1 + 1) % 10;
  }
  if (btn.longPress) {
    csField++;
    if (csField > 2) {
      clockSetTo(csH, csM10 * 10 + csM1);
      settingsMessage("CLOCK SET!");
      settingsReturn();
    }
  }
}

void clockSetDraw() {
  char buf[12];
  display.clearBuffer();
  font(FONT_SMALL);
  txtC(6, "SET CLOCK");

  font(FONT_CLOCK_MID);
  snprintf(buf, sizeof(buf), "%02d:%d%d", csH, csM10, csM1);
  int w = textWidth(buf);
  int x = (W - w) / 2;
  txt(x, 27, buf);

  // Markierung unter der aktiven Stelle
  char part[8];
  int fx, fw;
  if (csField == 0) {
    snprintf(part, sizeof(part), "%02d", csH);
    fx = x;
    fw = textWidth(part);
  } else {
    snprintf(part, sizeof(part), "%02d:", csH);
    fx = x + textWidth(part);
    if (csField == 2) {
      snprintf(part, sizeof(part), "%d", csM10);
      fx += textWidth(part);
    }
    snprintf(part, sizeof(part), "%d", csField == 1 ? csM10 : csM1);
    fw = textWidth(part);
  }
  if (blink(300)) box(fx, 29, fw, 2);

  if (held()) {
    drawHoldBar(LONG_PRESS_MS);
  } else {
    font(FONT_SMALL);
    txtC(39, csField < 2 ? "TAP:+1  HOLD:NEXT" : "TAP:+1  HOLD:DONE");
  }
  present();
}
