// =====================================================================
// CLOCK-MENÜ, TIMER, STOPPUHR
// CLOCK im Hauptmenü öffnet zuerst eine Auswahl:
//   CLOCK, TIMER, STOPWATCH (Tippen = weiter, Halten = öffnen)
//   Zurück ins Hauptmenü: RESET
// Zurück zur Auswahl:
//   Uhr:       nach dem letzten Design kommt die Seite BACK (Halten)
//   Timer:     am Ende der Zeit-Liste kommt BACK (Halten)
//   Stoppuhr:  Halten = Menü, ganz oben BACK (unten OK = zurück zur Stoppuhr)
//
// TIMER:     Tippen = Zeit wählen (CUSTOM, 1 bis 60 min, Zahnrad, BACK), Halten = Start.
//            CUSTOM: Halten = eigene Zeit MM:SS einstellen (wie Uhr stellen:
//            Tippen = +1, Halten = nächste Stelle), nach der letzten Stelle startet er.
//            Läuft: Tippen = Pause/weiter. Ende: Bildschirm blinkt, Tippen = OK.
//            Der Timer läuft auch weiter, wenn man etwas anderes macht.
//            Ist er fertig, springt das Gerät zum Timer (nicht mitten im Spiel).
// STOPWATCH: Tippen = Start/Stopp. Zurücksetzen in den Einstellungen.
// Solange Timer oder Stoppuhr laufen, schläft das Gerät nicht ein.
// =====================================================================

enum { CH_CLOCK, CH_TIMER, CH_STOPW, CH_BACK, CH_COUNT };
enum { TM_SET, TM_RUN, TM_PAUSE, TM_DONE, TM_EDIT };

const uint8_t TM_PRESETS[] = {1, 3, 5, 10, 15, 20, 25, 30, 45, 60};   // Minuten
const int TM_PRESET_N = sizeof(TM_PRESETS);
// Liste: 0 = CUSTOM, 1..TM_PRESET_N = feste Zeiten, dann Zahnrad, dann BACK
const int TM_CUSTOM = 0;                   // Auswahl-Nummer für eigene Zeit (MM:SS)
const int TM_GEAR = TM_PRESET_N + 1;       // Auswahl-Nummer für Einstellungen
const int TM_BACK = TM_PRESET_N + 2;       // Auswahl-Nummer für BACK (zur CLOCK-Auswahl)

bool tmIsPreset(int sel) { return sel >= 1 && sel <= TM_PRESET_N; }
uint32_t tmPresetMs(int sel) { return TM_PRESETS[sel - 1] * 60000UL; }
const uint32_t TM_ALARM_MS = 120000UL;     // so lange blinkt der Alarm

const int TIMER_LOOKS = 3;
const char* const TIMER_LOOK_NAMES[TIMER_LOOKS] = {"BIG", "RING", "SAND"};
const int SW_LOOKS = 2;
const char* const SW_LOOK_NAMES[SW_LOOKS] = {"BIG", "DIAL"};

int chIdx = 0;
float chSlide = 0;

int tmState = TM_SET;
int tmSel = TM_CUSTOM;         // beim Öffnen steht die Liste auf CUSTOM
uint32_t tmTotal = 0, tmEnd = 0, tmLeft = 0, tmDoneAt = 0;
bool tmShown = true;
int tmLook = 0;
int tmCustSec = 0;             // eigene Zeit in Sekunden (0 = noch keine, max. 5999 = 99:59)
int tmField = 0;               // Stelle beim Einstellen: 0 Min-Zehner, 1 Min-Einer, 2 Sek-Zehner, 3 Sek-Einer
int tmDig[4] = {0, 0, 0, 0};

bool swRun = false;
uint32_t swStart = 0, swAcc = 0;
int swLook = 0;

void timerLoad() {
  tmLook = clampi(prefs.getInt("tmLook", 0), 0, TIMER_LOOKS - 1);
  tmCustSec = clampi(prefs.getInt("tmCust", 0), 0, 5999);
  swLook = clampi(prefs.getInt("swLook", 0), 0, SW_LOOKS - 1);
}

// ---------------------------------------------------------------------
// Rechnen
// ---------------------------------------------------------------------

uint32_t tmRemain() {
  if (tmState == TM_RUN) {
    int32_t r = (int32_t)(tmEnd - millis());
    return r > 0 ? (uint32_t)r : 0;
  }
  if (tmState == TM_PAUSE) return tmLeft;
  if (tmState == TM_SET || tmState == TM_EDIT) {
    if (tmIsPreset(tmSel)) return tmPresetMs(tmSel);
    return tmCustSec * 1000UL;
  }
  return 0;
}

float tmFrac() { return tmTotal > 0 ? clampf((float)tmRemain() / tmTotal, 0.0f, 1.0f) : 1.0f; }

void tmStartPhase(uint32_t ms) {
  tmTotal = ms;
  tmEnd = millis() + ms;
  tmState = TM_RUN;
}

void timerStop() {
  tmState = TM_SET;
}

uint32_t swElapsed() { return swAcc + (swRun ? millis() - swStart : 0); }

void swReset() {
  swRun = false;
  swAcc = 0;
}

// "mm:ss" (aufgerundet, damit 0:00 erst am Ende kommt)
void tmText(char* buf, int n, uint32_t ms) {
  uint32_t s = (ms + 999) / 1000;
  snprintf(buf, n, "%02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
}

// Für die Einstellungen (m5_home.ino)
const char* timerLookName() { return TIMER_LOOK_NAMES[tmLook]; }
const char* swLookName() { return SW_LOOK_NAMES[swLook]; }
void timerNextLook() { tmLook = (tmLook + 1) % TIMER_LOOKS; prefs.putInt("tmLook", tmLook); }
void swNextLook() { swLook = (swLook + 1) % SW_LOOKS; prefs.putInt("swLook", swLook); }

bool tmAlarmOn() { return tmState == TM_DONE && millis() - tmDoneAt < TM_ALARM_MS; }

// Gerät wach halten, solange etwas läuft
bool timerKeepsAwake() {
  return tmState == TM_RUN || tmAlarmOn() || (mode == MODE_STOPW && swRun);
}

void timerOpen() {
  setOrientation(false);
  mode = MODE_TIMER;
  if (tmState == TM_SET) tmSel = TM_CUSTOM;
  if (tmState == TM_DONE) tmShown = true;
  blockButton(0);
}

void stopwOpen() {
  setOrientation(false);
  mode = MODE_STOPW;
  blockButton(0);
}

// Jede Runde aufrufen (auch wenn der Timer nicht offen ist)
void timerTick() {
  if (tmState == TM_RUN && tmRemain() == 0) {
    tmState = TM_DONE;
    tmDoneAt = millis();
    tmShown = false;
  }
  if (tmState == TM_DONE && !tmShown) {
    if (mode == MODE_TIMER) tmShown = true;
    else if (mode != MODE_GAME) timerOpen();
  }
  if (tmAlarmOn() && mode == MODE_TIMER) lastActivity = millis();   // hell bleiben
}

// ---------------------------------------------------------------------
// Bildchen
// ---------------------------------------------------------------------

// Sanduhr: f = Anteil Sand oben (0..1), flow = Sand rieselt
void tmHourglass(int cx, int y0, float f, bool flow) {
  const int MID = y0 + 16, BOT = y0 + 31;
  hline(cx - 9, y0, 19);
  hline(cx - 9, BOT, 19);
  line(cx - 8, y0 + 1, cx - 1, MID);
  line(cx - 1, MID, cx - 8, BOT - 1);
  line(cx + 8, y0 + 1, cx + 1, MID);
  line(cx + 1, MID, cx + 8, BOT - 1);
  // Sand oben (sammelt sich unten in der oberen Hälfte)
  int topRows = (int)lroundf(f * 12);
  for (int y = MID - 1; y > MID - 1 - topRows; y--) {
    int hw = 1 + (MID - y) * 7 / 15;
    if (hw > 1) hline(cx - hw + 1, y, 2 * hw - 1);
  }
  // Sand unten
  int botRows = (int)lroundf((1.0f - f) * 12);
  for (int y = BOT - 1; y > BOT - 1 - botRows; y--) {
    int hw = 1 + (y - MID) * 7 / 15;
    if (hw > 1) hline(cx - hw + 1, y, 2 * hw - 1);
  }
  if (flow && f > 0.0f) {
    int stop = BOT - 1 - botRows;
    for (int y = MID; y <= stop; y++) {
      if ((y + millis() / 70) % 3 != 0) pixel(cx, y);
    }
  }
}

// Ring aus 60 Punkten, frac = Anteil, der noch leuchtet
void tmRing(int cx, int cy, int r, float frac) {
  int lit = (int)ceilf(frac * 60.0f);
  for (int i = 0; i < 60; i++) {
    float a = i * 0.10472f;
    int x = cx + (int)lroundf(sinf(a) * r);
    int y = cy - (int)lroundf(cosf(a) * r);
    if (i < lit) {
      if (i % 5 == 0) box(x - 1, y - 1, 2, 2);
      else pixel(x, y);
    } else if (i % 5 == 0) {
      pixel(x, y);
    }
  }
}

void iconTimer(int ox) {
  bool show = tmState == TM_RUN || tmState == TM_PAUSE;
  float f = show ? tmFrac() : 1.0f - (millis() % 4000) / 4000.0f;
  tmHourglass(ox + 36, 2, f, tmState != TM_PAUSE);
  font(FONT_SMALL);
  txt(ox, 5, "TIMER");
  if (show) {
    char buf[8];
    tmText(buf, sizeof(buf), tmRemain());
    txt(ox + 50, 21, buf);
  } else if (tmState == TM_DONE && blink(300)) {
    txt(ox + 52, 21, "!");
  }
}

void iconStopw(int ox) {
  int cx = ox + 44, cy = 20;
  circle(cx, cy, 13);
  box(cx - 2, 3, 5, 2);
  vline(cx, 5, 2);
  line(cx + 9, 8, cx + 11, 6);
  for (int k = 0; k < 4; k++) {
    float a = k * 1.5708f;
    pixel(cx + (int)lroundf(sinf(a) * 11), cy - (int)lroundf(cosf(a) * 11));
  }
  uint32_t e = (swRun || swAcc > 0) ? swElapsed() : millis();
  float a = (e % 60000UL) / 60000.0f * 6.2832f;
  line(cx, cy, cx + (int)lroundf(sinf(a) * 10), cy - (int)lroundf(cosf(a) * 10));
  disc(cx, cy, 1);
  font(FONT_SMALL);
  txt(ox, 5, "STOPWATCH");
  if (swRun || swAcc > 0) {
    char buf[8];
    tmText(buf, sizeof(buf), swElapsed() / 1000 * 1000);
    txt(ox + 2, 21, buf);
  }
}

// BACK-Seite (Uhr-Designs, Timer-Liste): Pfeil nach links, Halten = zurück
void drawBackPage() {
  int y = 15;
  box(20, y - 1, 32, 3);
  line(20, y, 28, y - 8);
  line(20, y, 28, y + 8);
  line(21, y, 29, y - 8);
  line(21, y, 29, y + 8);
  font(FONT_BIG);
  txtC(34, "BACK");
}

// ---------------------------------------------------------------------
// CLOCK-AUSWAHL
// ---------------------------------------------------------------------

void clockHubOpen() {
  setOrientation(false);
  mode = MODE_CLOCKHUB;
  chSlide = 1.0f;
  blockButton(0);
}

void clockHubUpdate(float dt) {
  if (chSlide > 0) chSlide = fmaxf(0.0f, chSlide - dt * 7.0f);
  if (btn.tap) {
    chIdx = (chIdx + 1) % CH_COUNT;
    chSlide = 1.0f;
  }
  if (!btn.longPress) return;
  switch (chIdx) {
    case CH_CLOCK: clockOpen(); break;
    case CH_TIMER: timerOpen(); break;
    case CH_BACK: goHome(); break;
    default: stopwOpen(); break;
  }
}

void clockHubDraw() {
  display.clearBuffer();
  int ox = (int)(chSlide * W);
  switch (chIdx) {
    case CH_CLOCK:
      iconClock(ox);
      font(FONT_SMALL);
      txt(ox, 5, "CLOCK");
      break;
    case CH_TIMER: iconTimer(ox); break;
    case CH_BACK: drawBackPage(); break;
    default: iconStopw(ox); break;
  }
  color(0);
  box(0, 36, W, 4);
  color(1);
  drawPageDots(CH_COUNT, chIdx);
  if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
  present();
}

// ---------------------------------------------------------------------
// TIMER
// ---------------------------------------------------------------------

void timerUpdate(float dt) {
  (void)dt;
  switch (tmState) {
    case TM_SET:
      if (btn.tap) tmSel = (tmSel + 1) % (TM_BACK + 1);
      if (btn.longPress) {
        if (tmSel == TM_GEAR) {
          settingsOpenPage(SP_TIMER);
          return;
        }
        if (tmSel == TM_BACK) {
          tmSel = 0;
          clockHubOpen();
          return;
        }
        if (tmSel == TM_CUSTOM) {
          // Eigene Zeit einstellen (wie beim Uhr-Stellen), beginnt immer bei 00:00
          for (int i = 0; i < 4; i++) tmDig[i] = 0;
          tmField = 0;
          tmState = TM_EDIT;
          blockButton(0);
          return;
        }
        tmStartPhase(tmPresetMs(tmSel));
        screenFlash(60);
        blockButton(0);
      }
      break;
    case TM_RUN:
      if (btn.tap) {
        tmLeft = tmRemain();
        tmState = TM_PAUSE;
      }
      if (btn.longPress) settingsOpenPage(SP_TIMER);
      break;
    case TM_PAUSE:
      if (btn.tap) {
        tmEnd = millis() + tmLeft;
        tmState = TM_RUN;
      }
      if (btn.longPress) settingsOpenPage(SP_TIMER);
      break;
    case TM_EDIT:
      // Tippen = +1, Halten = nächste Stelle, nach der letzten: Start
      if (btn.tap) tmDig[tmField] = (tmDig[tmField] + 1) % (tmField == 2 ? 6 : 10);
      if (btn.longPress) {
        tmField++;
        if (tmField > 3) {
          int sec = (tmDig[0] * 10 + tmDig[1]) * 60 + tmDig[2] * 10 + tmDig[3];
          if (sec == 0) {
            tmField = 0;            // 00:00 geht nicht: nochmal von vorn
            screenFlash(100);
          } else {
            tmCustSec = sec;
            prefs.putInt("tmCust", sec);
            tmStartPhase(sec * 1000UL);
            screenFlash(60);
            blockButton(0);
          }
        }
      }
      break;
    default:   // TM_DONE
      if (btn.tap || btn.longPress) {
        tmState = TM_SET;
        blockButton(0);
      }
      break;
  }
}

void tmLabel(char* buf, int n) {
  snprintf(buf, n, tmState == TM_PAUSE ? "PAUSE" : "TIMER");
}

void tmDrawHint(const char* s) {
  if (held() && holdMs() > 60) {
    drawHoldBar(LONG_PRESS_MS);
    return;
  }
  font(FONT_SMALL);
  txtC(39, s);
}

void timerDraw() {
  char buf[12], lab[12];
  display.clearBuffer();

  if (tmState == TM_DONE) {
    font(FONT_BIG);
    txtC(19, "TIME UP!");
    tmDrawHint("TAP = OK");
    if (tmAlarmOn() && blink(250)) invertScreen();
    present();
    return;
  }

  if (tmState == TM_EDIT) {
    // Wie beim Uhr-Stellen: MM:SS, die aktive Stelle blinkt unterstrichen
    font(FONT_SMALL);
    txtC(6, "SET TIMER");
    font(FONT_CLOCK_MID);
    snprintf(buf, sizeof(buf), "%d%d:%d%d", tmDig[0], tmDig[1], tmDig[2], tmDig[3]);
    int x = (W - textWidth(buf)) / 2;
    txt(x, 27, buf);
    int pos = tmField < 2 ? tmField : tmField + 1;      // Stelle im Text (":" überspringen)
    char part[8];
    memcpy(part, buf, pos);
    part[pos] = 0;
    int fx = x + textWidth(part);
    char one[2] = {buf[pos], 0};
    if (blink(300)) box(fx, 29, textWidth(one), 2);
    tmDrawHint(tmField < 3 ? "TAP:+1  HOLD:NEXT" : "TAP:+1  HOLD:START");
    present();
    return;
  }

  if (tmState == TM_SET) {
    font(FONT_SMALL);
    txt(0, 5, "TIMER");
    if (tmIsPreset(tmSel)) {
      font(FONT_CLOCK_BIG);
      snprintf(buf, sizeof(buf), "%02d:00", TM_PRESETS[tmSel - 1]);
      txtC(28, buf);
      tmDrawHint("TAP:TIME HOLD:GO");
    } else if (tmSel == TM_CUSTOM) {
      font(FONT_SMALL);
      txt(W - textWidth("CUSTOM"), 5, "CUSTOM");
      font(FONT_CLOCK_BIG);
      tmText(buf, sizeof(buf), tmCustSec * 1000UL);
      txtC(28, buf);
      tmDrawHint("TAP:NEXT HOLD:SET");
    } else if (tmSel == TM_GEAR) {
      iconSettings(0);
      tmDrawHint("HOLD = SETTINGS");
    } else {
      display.clearBuffer();
      drawBackPage();
      if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
    }
    present();
    return;
  }

  // TM_RUN oder TM_PAUSE
  uint32_t rem = tmRemain();
  float f = tmFrac();
  bool showTime = tmState == TM_RUN || blink(400);
  tmText(buf, sizeof(buf), rem);
  tmLabel(lab, sizeof(lab));

  if (tmLook == 0) {
    // BIG: große Zahlen, darunter ein Balken, der kleiner wird
    font(FONT_SMALL);
    txt(0, 5, lab);
    if (showTime) {
      font(FONT_CLOCK_BIG);
      txtC(27, buf);
    }
    frame(4, 30, 64, 4);
    box(5, 31, (int)(62 * f), 2);
  } else {
    // RING oder SAND links, Zeit rechts
    if (tmLook == 1) tmRing(19, 19, 16, f);
    else tmHourglass(15, 3, f, tmState == TM_RUN);
    font(FONT_SMALL);
    txt(39, 11, lab);
    if (showTime) {
      font(FONT_BIG);
      txt(39, 25, buf);
    }
  }
  if (tmState == TM_PAUSE) tmDrawHint("TAP:GO HOLD:MENU");
  else if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
  present();
}

// ---------------------------------------------------------------------
// STOPPUHR
// ---------------------------------------------------------------------

void stopwUpdate(float dt) {
  (void)dt;
  if (btn.tap) {
    if (swRun) {
      swAcc += millis() - swStart;
      swRun = false;
    } else {
      swStart = millis();
      swRun = true;
    }
  }
  if (btn.longPress) settingsOpenPage(SP_STOPW);
}

void stopwDraw() {
  char buf[12], cs[6];
  display.clearBuffer();
  uint32_t e = swElapsed();
  uint32_t h = e / 3600000UL, m = (e / 60000UL) % 60, s = (e / 1000UL) % 60;
  snprintf(cs, sizeof(cs), ".%02lu", (unsigned long)((e / 10) % 100));
  if (h > 0) snprintf(buf, sizeof(buf), "%lu:%02lu:%02lu", (unsigned long)h, (unsigned long)m, (unsigned long)s);
  else snprintf(buf, sizeof(buf), "%02lu:%02lu", (unsigned long)m, (unsigned long)s);

  font(FONT_SMALL);
  if (swLook == 0) {
    // BIG: große Zeit, Hundertstel klein daneben
    txt(0, 5, "STOPWATCH");
    font(FONT_CLOCK_MID);
    int w = textWidth(buf);
    font(FONT_MID);
    int wc = h > 0 ? 0 : textWidth(cs);
    int x = (W - w - wc - 1) / 2;
    font(FONT_CLOCK_MID);
    txt(x, 27, buf);
    if (h == 0) {
      font(FONT_MID);
      txt(x + w + 1, 27, cs);
    }
  } else {
    // DIAL: Zifferblatt mit Sekundenzeiger, Zeit rechts
    int cx = 19, cy = 19;
    circle(cx, cy, 17);
    for (int i = 0; i < 12; i++) {
      float a = i * 0.5236f;
      int len = (i % 3 == 0) ? 3 : 1;
      for (int k = 0; k < len; k++) {
        pixel(cx + (int)lroundf(sinf(a) * (15 - k)), cy - (int)lroundf(cosf(a) * (15 - k)));
      }
    }
    float a = (e % 60000UL) / 60000.0f * 6.2832f;
    line(cx, cy, cx + (int)lroundf(sinf(a) * 14), cy - (int)lroundf(cosf(a) * 14));
    float am = (e % 3600000UL) / 3600000.0f * 6.2832f;     // kleiner Minutenzeiger
    line(cx, cy, cx + (int)lroundf(sinf(am) * 8), cy - (int)lroundf(cosf(am) * 8));
    disc(cx, cy, 1);
    txt(40, 9, swRun ? "RUN" : "STOP");
    if (h > 0) {
      font(FONT_MID);
      txt(W - textWidth(buf), 22, buf);
    } else {
      font(FONT_BIG);
      txt(40, 22, buf);
      font(FONT_MID);
      txt(40, 31, cs);
    }
  }

  if (!swRun && e == 0) tmDrawHint(blink(600) ? "TAP = START" : "HOLD = MENU");
  else if (!swRun) tmDrawHint("TAP:GO HOLD:MENU");
  else if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
  present();
}
