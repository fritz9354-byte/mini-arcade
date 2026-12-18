// =====================================================================
// DESK-BUDDY
// Ein Gesicht, das blinzelt, sich umschaut und auf dich reagiert.
// Tippen = anstupsen (oft tippen macht ihn schwindelig), Halten = Einstellungen
// Mit gestellter Uhr: tagsüber immer wach, abends wird er müde, nachts schläft er
// (einschlafen zufällig 21:00-22:30, aufwachen 6:30-8:00, jeden Tag anders).
// Ohne gestellte Uhr: schläft erst nach 3 Stunden ohne Bedienung ein (Tippen weckt ihn).
// Nach einem RESET schläft er weiter, wenn er vorher geschlafen hat.
// Braucht das Pet etwas, fragt er mit einer Sprechblase "PET?".
// Aussehen und 24/7: in den Buddy-Einstellungen (Halten)
// Looks: ROBOT, CAT, ALIEN, GHOST, HEART
// =====================================================================

enum { BD_IDLE, BD_HAPPY, BD_LOVE, BD_SURPRISE, BD_DIZZY, BD_SLEEPY, BD_SLEEP };
enum { EYE_OPEN, EYE_HAPPY, EYE_CLOSED, EYE_HEART, EYE_DIZZY, EYE_ROUND };

enum { BL_ROBOT, BL_CAT, BL_ALIEN, BL_GHOST, BL_HEART };
const int BUDDY_LOOKS = 5;
const char* const BUDDY_LOOK_NAMES[BUDDY_LOOKS] = {"ROBOT", "CAT", "ALIEN", "GHOST", "HEART"};

int buddyLook = 0;
bool buddy24 = true;                 // Buddy bleibt immer an

int bdMood = BD_IDLE;
uint32_t bdMoodUntil = 0, bdLastTouch = 0, bdNextLook = 0, bdNextBlink = 0, bdTapStart = 0;
int bdTaps = 0;
float bdLookX = 0, bdLookY = 0, bdTX = 0, bdTY = 0, bdBlink = 0, bdJump = 0;
bool bdBlinking = false, bdDouble = false;

const char* const HEART[] = {".##.##.", "#######", "#######", ".#####.", "..###..", "...#..."};

void buddyLoad() {
  buddyLook = clampi(prefs.getInt("bLook", 0), 0, BUDDY_LOOKS - 1);
  buddy24 = prefs.getInt("b24", 1) != 0;
}

// ---------------------------------------------------------------------
// TAGESABLAUF (nur wenn die Uhr gestellt ist)
// Jeden Tag andere, zufällige Schlafens- und Aufwachzeit.
// Die Zeiten hängen nur vom Datum ab, ein Reset würfelt sie nicht neu.
// ---------------------------------------------------------------------

const int BD_BED_FROM   = 21 * 60;        // schläft ein zwischen 21:00 ...
const int BD_BED_RANGE  = 90;             // ... und 22:30
const int BD_WAKE_FROM  = 6 * 60 + 30;    // wacht auf zwischen 6:30 ...
const int BD_WAKE_RANGE = 90;             // ... und 8:00
const int BD_MORNING    = 180;            // so viele Minuten nach dem Aufwachen munter
const int BD_EVENING    = 90;             // so viele Minuten vor dem Schlafen müde

enum { BT_DAY, BT_MORNING, BT_EVENING, BT_NIGHT };

uint32_t bdDayHash(uint32_t day) {
  uint32_t h = day * 2654435761UL;
  h ^= h >> 15;
  h *= 2246822519UL;
  h ^= h >> 13;
  return h;
}

int bdBedMin(uint32_t day) { return BD_BED_FROM + bdDayHash(day) % (BD_BED_RANGE + 1); }
int bdWakeMin(uint32_t day) { return BD_WAKE_FROM + (bdDayHash(day) >> 10) % (BD_WAKE_RANGE + 1); }

int bdDayTime() {
  if (!clkValid) return BT_DAY;
  uint32_t t = timeNow();
  uint32_t day = t / 86400UL;
  int m = (t % 86400UL) / 60;
  int bed = bdBedMin(day), wake = bdWakeMin(day);
  if (m < wake || m >= bed) return BT_NIGHT;
  if (m < wake + BD_MORNING) return BT_MORNING;
  if (m >= bed - BD_EVENING) return BT_EVENING;
  return BT_DAY;
}

int bdLastDayTime = -1;

// Ohne gestellte Uhr: so lange ohne Bedienung, bis er müde wird / einschläft
const uint32_t BD_NOCLK_SLEEPY = 170UL * 60000UL;
const uint32_t BD_NOCLK_SLEEP  = 180UL * 60000UL;
const uint32_t BD_NEVER        = 0xFFFFFFFFUL;

// Merkt sich über RESET hinweg (RTC-Speicher), ob er geschlafen hat
RTC_NOINIT_ATTR uint32_t rtcBdSleep;
RTC_NOINIT_ATTR uint32_t rtcBdCheck;
const uint32_t RTC_BD_MAGIC = 0xB5EE5001UL;

void bdRtcStore(bool asleep) {
  uint32_t v = asleep ? RTC_BD_MAGIC : 0;
  if (rtcBdSleep != v || rtcBdCheck != (v ^ RTC_BD_MAGIC)) {
    rtcBdSleep = v;
    rtcBdCheck = v ^ RTC_BD_MAGIC;
  }
}

bool bdRtcWasAsleep() {
  return rtcBdSleep == RTC_BD_MAGIC && rtcBdCheck == (rtcBdSleep ^ RTC_BD_MAGIC);
}
uint32_t bdNextPerk = 0;       // morgens: nächster fröhlicher Hüpfer von selbst

// Pet braucht etwas: Sprechblase "PET?" (nicht im Schlaf), immer wieder für 3,5 s
bool bdPetAsk() {
  if (bdMood == BD_SLEEP || bdMood == BD_SLEEPY) return false;
  if (!petNeeds()) return false;
  return millis() % 9000 < 3500;
}

void buddyOpen() {
  setOrientation(false);
  mode = MODE_BUDDY;
  uint32_t now = millis();
  bdLastDayTime = bdDayTime();
  // Nachts schläft er schon; nach einem RESET schläft er auch weiter, wenn er vorher geschlafen hat
  bool keepSleeping = bdRtcWasAsleep() && (bdLastDayTime != BT_DAY || !clkValid) && bdLastDayTime != BT_MORNING;
  if (bdLastDayTime == BT_NIGHT || keepSleeping) {
    bdMood = BD_SLEEP;
    bdMoodUntil = now;
    bdLastTouch = now - 4UL * 3600000UL;     // länger her als jede Einschlafzeit
  } else {
    bdMood = BD_SURPRISE;
    bdMoodUntil = now + 900;
    bdLastTouch = now;
  }
  bdNextBlink = now + 1500;
  bdNextLook = now + 1200;
  bdNextPerk = now + random(15000, 30000);
  blockButton(0);
}

void bdSetMood(int m, uint32_t ms) {
  bdMood = m;
  bdMoodUntil = millis() + ms;
}

void buddyUpdate(float dt) {
  uint32_t now = millis();

  if (btn.longPress) {
    settingsOpenPage(SP_BUDDY);
    return;
  }

  if (btn.tap) {
    bdLastTouch = now;
    bdJump = 1.0f;
    if (now - bdTapStart > 1500) {
      bdTapStart = now;
      bdTaps = 0;
    }
    bdTaps++;
    if (bdMood == BD_SLEEP || bdMood == BD_SLEEPY) bdSetMood(BD_SURPRISE, 1200);
    else if (bdTaps >= 5) bdSetMood(BD_DIZZY, 2500);
    else bdSetMood(random(100) < 25 ? BD_LOVE : BD_HAPPY, 1800);
    bdTX = 0;
    bdTY = 0;
  }

  // Tageszeit wechselt: abends einschlafen, morgens aufwachen
  int dtime = bdDayTime();
  if (dtime != bdLastDayTime) {
    if (dtime == BT_NIGHT) {
      bdLastTouch = now - 3600000UL;          // gleich einschlafen
    } else if (bdLastDayTime == BT_NIGHT) {
      bdLastTouch = now;                       // guten Morgen!
      bdJump = 1.0f;
      bdSetMood(BD_SURPRISE, 1200);
    }
    bdLastDayTime = dtime;
  }

  // Morgens munter: hüpft ab und zu von selbst fröhlich
  if (dtime == BT_MORNING && bdMood == BD_IDLE && (int32_t)(now - bdNextPerk) >= 0) {
    bdSetMood(BD_HAPPY, 1500);
    bdJump = 1.0f;
    bdNextPerk = now + random(20000, 45000);
  }

  // Wann er müde wird, hängt von der Tageszeit ab: tagsüber nie (mit gestellter Uhr),
  // abends nach einer Weile, nachts bald wieder. Ohne gestellte Uhr erst nach 3 Stunden.
  uint32_t sleepyAfter, sleepAfter;
  if (!clkValid) {
    sleepyAfter = BD_NOCLK_SLEEPY;
    sleepAfter = BD_NOCLK_SLEEP;
  } else {
    switch (dtime) {
      case BT_EVENING: sleepyAfter = 300000UL; sleepAfter = 600000UL; break;
      case BT_NIGHT:   sleepyAfter = 6000UL;   sleepAfter = 15000UL;  break;   // angetippt: schläft bald wieder
      default:         sleepyAfter = BD_NEVER; sleepAfter = BD_NEVER; break;   // morgens und tagsüber wach
    }
  }

  // Gefühl läuft ab: zurück zu neutral, müde oder schlafend
  uint32_t idle = now - bdLastTouch;
  if ((int32_t)(now - bdMoodUntil) >= 0) {
    if (idle > sleepAfter) bdMood = BD_SLEEP;
    else if (idle > sleepyAfter) bdMood = BD_SLEEPY;
    else bdMood = BD_IDLE;
  }
  bdRtcStore(bdMood == BD_SLEEP);

  // "PET?": schaut nach oben rechts zur Sprechblase
  if (bdPetAsk() && bdMood == BD_IDLE) {
    bdTX = 1.0f;
    bdTY = -0.4f;
    bdNextLook = now + 1000;
  }

  // Umschauen
  if ((bdMood == BD_IDLE || bdMood == BD_SLEEPY) && (int32_t)(now - bdNextLook) >= 0) {
    if (random(100) < 35) {
      bdTX = 0;
      bdTY = 0;
    } else {
      bdTX = random(-10, 11) / 10.0f;
      bdTY = random(-10, 11) / 10.0f;
    }
    bdNextLook = now + (bdMood == BD_SLEEPY ? random(4000, 9000) : random(1500, 5000));
  }

  // Blinzeln (manchmal doppelt)
  if (!bdBlinking && (int32_t)(now - bdNextBlink) >= 0) {
    bdBlinking = true;
    bdDouble = random(100) < 20;
  }
  if (bdBlinking) {
    bdBlink += dt * (bdMood == BD_SLEEPY ? 5.0f : 14.0f);
    if (bdBlink >= 2.0f) {
      bdBlink = 0;
      if (bdDouble) {
        bdDouble = false;
      } else {
        bdBlinking = false;
        bdNextBlink = now + (bdMood == BD_SLEEPY ? random(1200, 3000) : random(2000, 6000));
      }
    }
  }

  float k = fminf(1.0f, dt * 10.0f);
  bdLookX += (bdTX - bdLookX) * k;
  bdLookY += (bdTY - bdLookY) * k;
  if (bdJump > 0) bdJump = fmaxf(0.0f, bdJump - dt * 3.0f);
}

// Abgerundetes Rechteck
void roundBox(int x, int y, int w, int h) {
  box(x, y, w, h);
  if (w < 5 || h < 5) return;
  color(0);
  pixel(x, y); pixel(x + 1, y); pixel(x, y + 1);
  pixel(x + w - 1, y); pixel(x + w - 2, y); pixel(x + w - 1, y + 1);
  pixel(x, y + h - 1); pixel(x + 1, y + h - 1); pixel(x, y + h - 2);
  pixel(x + w - 1, y + h - 1); pixel(x + w - 2, y + h - 1); pixel(x + w - 1, y + h - 2);
  color(1);
}

void drawSpriteBig(const char* const* rows, int h, int x, int y, int s) {
  for (int r = 0; r < h; r++) {
    int w = strlen(rows[r]);
    for (int c = 0; c < w; c++) {
      if (rows[r][c] == '#') box(x + c * s, y + r * s, s, s);
    }
  }
}

// Bogen nach oben (fröhliches Auge) oder unten (geschlossenes Auge)
void eyeArc(int cx, int cy, int w, bool up) {
  int hw = w / 2;
  for (int dx = -hw; dx <= hw; dx++) {
    int d = (dx * dx * 4) / (hw * hw);
    int y = up ? cy - 2 + d : cy + 2 - d;
    box(cx + dx, y, 1, 2);
  }
}

void drawEye(int cx, int cy, int w, int h, int type, float lid) {
  switch (type) {
    case EYE_HAPPY:
      eyeArc(cx, cy, w, true);
      return;
    case EYE_CLOSED:
      eyeArc(cx, cy + h / 4, w, false);
      return;
    case EYE_HEART:
      if (w >= 12) drawSpriteBig(HEART, 6, cx - 7, cy - 6, 2);
      else drawSprite(HEART, 6, cx - 3, cy - 3, false);
      return;
    case EYE_DIZZY: {
      int r = w / 2;
      circle(cx, cy, r);
      circle(cx, cy, r / 2);
      float a = millis() / 120.0f;
      box(cx + (int)(cosf(a) * (r - 1)) - 1, cy + (int)(sinf(a) * (r - 1)) - 1, 2, 2);
      return;
    }
    case EYE_ROUND:
      disc(cx, cy, w / 2 + 1);
      return;
    default: {
      // offenes Auge, Blinzeln drückt es zusammen, "lid" = halb zu (müde)
      int hh = h;
      if (bdBlinking) {
        float b = bdBlink < 1.0f ? bdBlink : 2.0f - bdBlink;
        hh = (int)(h * (1.0f - b * 0.9f));
      }
      if (hh < 2) hh = 2;
      int top = cy - hh / 2;
      roundBox(cx - w / 2, top, w, hh);
      if (lid > 0) {
        color(0);
        box(cx - w / 2, top, w, (int)(hh * lid));
        color(1);
      }
    }
  }
}

int bdEyeType() {
  switch (bdMood) {
    case BD_HAPPY: return EYE_HAPPY;
    case BD_LOVE: return EYE_HEART;
    case BD_SURPRISE: return EYE_ROUND;
    case BD_DIZZY: return EYE_DIZZY;
    case BD_SLEEP: return EYE_CLOSED;
    default: return EYE_OPEN;
  }
}

void bdDrawZzz(int x, int y) {
  uint32_t t = millis() % 3000;
  font(FONT_SMALL);
  int k = t / 1000;
  txt(x, y - k * 4, "z");
  if (k >= 1) txt(x + 4, y - 6 - (k - 1) * 4, "z");
  if (k >= 2) txt(x + 8, y - 12, "Z");
}

void bdDrawRobot(int ox, int oy) {
  int type = bdEyeType();
  float lid = bdMood == BD_SLEEPY ? 0.45f : 0.0f;
  int lx = (int)(bdLookX * 7) + ox;
  int ly = (int)(bdLookY * 4) + oy;
  int w = 13, h = 15;
  drawEye(22 + lx, 18 + ly, w, h, type, lid);
  drawEye(50 + lx, 18 + ly, w, h, type, lid);
  if (type == EYE_HAPPY || type == EYE_HEART) eyeArc(36 + lx, 33 + ly, 8, false);
  if (type == EYE_ROUND) circle(36 + lx, 33 + ly, 2);
  if (bdMood == BD_SLEEP) bdDrawZzz(59 + ox, 34 + oy);
}

// ---------------------------------------------------------------------
// Weitere Looks: ALIEN, GHOST, HEART
// Gemeinsame Werte: type = Augen-Art, lid = Lid halb zu (müde),
// lx/ly = Blickrichtung in Pixeln, sleep = Zzz anzeigen
// ---------------------------------------------------------------------

// Mund passend zu den Augen (Lächeln, "o" oder Strich)
void bdMouth(int cx, int cy, int type, int w) {
  if (type == EYE_HAPPY || type == EYE_HEART) eyeArc(cx, cy, w, false);
  else if (type == EYE_ROUND) circle(cx, cy + 1, 2);
  else if (type == EYE_DIZZY) { line(cx - 3, cy + 1, cx - 1, cy); line(cx - 1, cy, cx + 1, cy + 1); line(cx + 1, cy + 1, cx + 3, cy); }
  else hline(cx - w / 4, cy, w / 2 + 1);
}

// Ellipsen-Umriss
void bdEllipse(int cx, int cy, int rx, int ry) {
  for (int dx = -rx; dx <= rx; dx++) {
    float f = 1.0f - (float)(dx * dx) / (rx * rx);
    int dy = (int)lroundf(ry * sqrtf(fmaxf(f, 0.0f)));
    pixel(cx + dx, cy - dy);
    pixel(cx + dx, cy + dy);
  }
  for (int dy = -ry; dy <= ry; dy++) {
    float f = 1.0f - (float)(dy * dy) / (ry * ry);
    int dx = (int)lroundf(rx * sqrtf(fmaxf(f, 0.0f)));
    pixel(cx - dx, cy + dy);
    pixel(cx + dx, cy + dy);
  }
}

void bdAlien(int ox, int oy, int type, float lid, int lx, int ly, bool sleep) {
  // Fühler wackeln (fröhlich schneller)
  float sp = (type == EYE_HAPPY || type == EYE_HEART) ? 120.0f : 350.0f;
  int wob = sleep ? 0 : (int)lroundf(sinf(millis() / sp));
  line(30 + ox, 8 + oy, 26 + ox + wob, 2 + oy);
  line(42 + ox, 8 + oy, 46 + ox + wob, 2 + oy);
  disc(26 + ox + wob, 2 + oy, 1);
  disc(46 + ox + wob, 2 + oy, 1);
  bdEllipse(36 + ox, 22 + oy, 20, 15);
  int ex = ox + lx, ey = oy + ly;
  drawEye(27 + ex, 21 + ey, 11, 9, type, lid);
  drawEye(45 + ex, 21 + ey, 11, 9, type, lid);
  if (type == EYE_OPEN && lid == 0 && !bdBlinking) {
    color(0);
    pixel(25 + ex, 19 + ey);       // Glanzpunkt
    pixel(43 + ex, 19 + ey);
    color(1);
  }
  bdMouth(36 + ox + lx / 2, 31 + oy + ly / 2, type, 6);
  if (sleep) bdDrawZzz(58 + ox, 16 + oy);
}

void bdGhost(int ox, int oy, int type, float lid, int lx, int ly, bool sleep) {
  // Schwebt auf und ab
  oy += (int)lroundf(sinf(millis() / 700.0f) * 1.5f);
  // Kopf: Halbkreis, darunter gerade Seiten und ein welliger Saum
  circle(36 + ox, 19 + oy, 15);
  color(0);
  box(22 + ox, 20 + oy, 29, 18);
  color(1);
  vline(21 + ox, 19 + oy, 15);
  vline(51 + ox, 19 + oy, 15);
  float ph = millis() / 150.0f;
  int prev = 0;
  for (int x = 21; x <= 51; x++) {
    int y = 33 + (int)lroundf(sinf(x * 0.8f + ph) * 1.4f);
    if (x == 21) prev = y;
    int y0 = y < prev ? y : prev;
    int y1 = y < prev ? prev : y;
    box(x + ox, y0 + oy, 1, y1 - y0 + 1);
    prev = y;
  }
  drawEye(30 + ox + lx, 19 + oy + ly, 7, 9, type, lid);
  drawEye(42 + ox + lx, 19 + oy + ly, 7, 9, type, lid);
  bdMouth(36 + ox + lx / 2, 28 + oy + ly / 2, type, 6);
  if (sleep) bdDrawZzz(55 + ox, 10 + oy);
}

// Gefüllte Ellipse
void bdEllipseFill(int cx, int cy, int rx, int ry) {
  for (int dy = -ry; dy <= ry; dy++) {
    float f = 1.0f - (float)(dy * dy) / (ry * ry);
    int dx = (int)lroundf(rx * sqrtf(fmaxf(f, 0.0f)));
    hline(cx - dx, cy + dy, 2 * dx + 1);
  }
}

int bdMin(int a, int b) { return a < b ? a : b; }
int bdMax(int a, int b) { return a > b ? a : b; }

// Gefülltes Dreieck (Zeile für Zeile)
void bdFillTri(int x0, int y0, int x1, int y1, int x2, int y2) {
  int xs[3] = {x0, x1, x2}, ys[3] = {y0, y1, y2};
  int top = bdMin(y0, bdMin(y1, y2)), bot = bdMax(y0, bdMax(y1, y2));
  for (int y = top; y <= bot; y++) {
    int lo = 999, hi = -999;
    for (int e = 0; e < 3; e++) {
      int ax = xs[e], ay = ys[e], bx = xs[(e + 1) % 3], by = ys[(e + 1) % 3];
      if (ay == by) {
        if (y == ay) { lo = bdMin(lo, bdMin(ax, bx)); hi = bdMax(hi, bdMax(ax, bx)); }
        continue;
      }
      if (y < bdMin(ay, by) || y > bdMax(ay, by)) continue;
      int x = ax + (y - ay) * (bx - ax) / (by - ay);
      lo = bdMin(lo, x);
      hi = bdMax(hi, x);
    }
    if (hi >= lo) hline(lo, y, hi - lo + 1);
  }
}

// Kulleraugen und Gesichter in Farbe "ink" (1 = weiß auf schwarz,
// 0 = schwarz auf weiß, z. B. im gefüllten Herz). r = Augen-Radius.
void bdCuteEyes(int ex1, int ex2, int ey, int r, int type, float lid, uint8_t ink) {
  uint8_t skin = 1 - ink;
  for (int k = 0; k < 2; k++) {
    int ex = k ? ex2 : ex1;
    color(ink);
    switch (type) {
      case EYE_HAPPY:  eyeArc(ex, ey, 2 * r + 1, true); break;
      case EYE_CLOSED: eyeArc(ex, ey + 1, 2 * r + 1, false); break;
      case EYE_HEART:  drawSprite(HEART, 6, ex - 3, ey - 3, false); break;
      case EYE_ROUND:  circle(ex, ey, r + 1); circle(ex, ey, r); break;
      case EYE_DIZZY: {
        circle(ex, ey, r);
        float a = millis() / 120.0f;
        box(ex + (int)(cosf(a) * (r - 1)), ey + (int)(sinf(a) * (r - 1)), 2, 2);
        break;
      }
      default: {
        // Blinzeln: kurz zu
        if (bdBlinking) {
          float b = bdBlink < 1.0f ? bdBlink : 2.0f - bdBlink;
          if (b > 0.4f) { eyeArc(ex, ey + 1, 2 * r + 1, false); break; }
        }
        disc(ex, ey, r);
        color(skin);
        // Glanzpunkte (machen die Augen lebendig)
        if (r >= 5) {
          disc(ex - 2, ey - 2, 1);
          pixel(ex + 2, ey + 2);
        } else {
          pixel(ex - 1, ey - 1);
          pixel(ex - 1, ey - 2);
        }
        if (lid > 0) box(ex - r, ey - r, 2 * r + 1, (int)((2 * r + 1) * lid));
        break;
      }
    }
  }
  color(1);
}

void bdCat(int ox, int oy, int type, float lid, int lx, int ly, bool sleep) {
  // Ab und zu zuckt das linke Ohr
  int tw = (!sleep && millis() % 4200 < 160) ? 2 : 0;
  bdFillTri(16 + ox, 16 + oy, 20 - tw + ox, 1 + tw + oy, 31 + ox, 10 + oy);
  bdFillTri(56 + ox, 16 + oy, 52 + ox, 1 + oy, 41 + ox, 10 + oy);
  color(0);
  bdFillTri(19 + ox, 12 + oy, 21 - tw + ox, 5 + tw + oy, 26 + ox, 10 + oy);
  bdFillTri(53 + ox, 12 + oy, 51 + ox, 5 + oy, 46 + ox, 10 + oy);
  // Kopf
  bdEllipseFill(36 + ox, 22 + oy, 24, 13);
  color(1);
  bdEllipse(36 + ox, 22 + oy, 25, 14);

  bdCuteEyes(26 + ox + lx, 46 + ox + lx, 21 + oy + ly, 5, type, lid, 1);

  // Näschen und "ω"-Mund
  int nx = 36 + ox + lx / 2, ny = 27 + oy + ly / 2;
  hline(nx - 1, ny, 3);
  pixel(nx, ny + 1);
  if (type == EYE_ROUND) {
    circle(nx, ny + 4, 2);
  } else {
    pixel(nx, ny + 2);
    pixel(nx - 1, ny + 3); pixel(nx - 2, ny + 3); pixel(nx - 3, ny + 2);
    pixel(nx + 1, ny + 3); pixel(nx + 2, ny + 3); pixel(nx + 3, ny + 2);
  }
  // Bäckchen
  line(18 + ox, 30 + oy, 19 + ox, 29 + oy);
  line(21 + ox, 30 + oy, 22 + ox, 29 + oy);
  line(50 + ox, 30 + oy, 51 + ox, 29 + oy);
  line(53 + ox, 30 + oy, 54 + ox, 29 + oy);
  // Schnurrhaare (außen am Kopf)
  line(10 + ox, 25 + oy, 3 + ox, 23 + oy);
  line(10 + ox, 28 + oy, 3 + ox, 29 + oy);
  line(62 + ox, 25 + oy, 69 + ox, 23 + oy);
  line(62 + ox, 28 + oy, 69 + ox, 29 + oy);

  if (sleep) bdDrawZzz(62 + ox, 12 + oy);
}

// Glatte Herzform (Herz-Formel), s = Größe in Pixeln
void bdHeartFill(int cx, int cy, float s) {
  for (int py = cy - 19; py <= cy + 18; py++) {
    float y = (cy - py) / s + 0.1f;
    for (int px = cx - 19; px <= cx + 19; px++) {
      float x = (px - cx) / s;
      float a = x * x + y * y - 1.0f;
      if (a * a * a - x * x * y * y * y <= 0.0f) pixel(px, py);
    }
  }
}

void bdHeart(int ox, int oy, int type, float lid, int lx, int ly, bool sleep) {
  // Herzschlag "ba-bumm", verliebt/fröhlich schneller, im Schlaf langsam
  uint32_t per = sleep ? 2000 : ((type == EYE_HAPPY || type == EYE_HEART) ? 650 : 1100);
  uint32_t t = millis() % per;
  bool beat = t < 110 || (t > 200 && t < 300);
  int cx = 36 + ox, cy = 20 + oy;
  bdHeartFill(cx, cy, beat ? 16.0f : 15.0f);

  // Gesicht in Schwarz
  color(0);
  line(cx - 13, cy - 9, cx - 11, cy - 12);     // Glanz oben links
  pixel(cx - 9, cy - 13);
  color(1);
  bdCuteEyes(cx - 7 + lx, cx + 7 + lx, cy - 2 + ly, 3, type, lid, 0);
  color(0);
  int mx = cx + lx / 2, my = cy + 5 + ly / 2;
  if (type == EYE_ROUND || type == EYE_DIZZY) {
    bdMouth(mx, my, type, 6);
  } else {
    // kleines Lächeln
    hline(mx - 2, my + 1, 5);
    pixel(mx - 3, my);
    pixel(mx + 3, my);
  }
  line(cx - 12, cy + 4, cx - 11, cy + 3);      // Bäckchen
  line(cx - 10, cy + 4, cx - 9, cy + 3);
  line(cx + 9, cy + 4, cx + 10, cy + 3);
  line(cx + 11, cy + 4, cx + 12, cy + 3);
  color(1);
  if (sleep) bdDrawZzz(60 + ox, 8 + oy);
}

// Zeichnet einen Look (alle außer ROBOT)
void bdDrawLook(int look, int ox, int oy, int type, float lid, int lx, int ly, bool sleep) {
  if (look == BL_CAT) bdCat(ox, oy, type, lid, lx, ly, sleep);
  else if (look == BL_ALIEN) bdAlien(ox, oy, type, lid, lx, ly, sleep);
  else if (look == BL_GHOST) bdGhost(ox, oy, type, lid, lx, ly, sleep);
  else bdHeart(ox, oy, type, lid, lx, ly, sleep);
}

void bdDrawNew(int ox, int oy) {
  int type = bdEyeType();
  float lid = bdMood == BD_SLEEPY ? 0.45f : 0.0f;
  int lx = (int)(bdLookX * 3);
  int ly = (int)(bdLookY * 2);
  bdDrawLook(buddyLook, ox, oy, type, lid, lx, ly, bdMood == BD_SLEEP);
}

void buddyDraw() {
  display.clearBuffer();
  int jump = (int)(sinf(bdJump * 3.1416f) * 3);
  int ox = burnX, oy = burnY - jump;
  if (bdMood == BD_SLEEP) oy += ((millis() / 1500) % 2);
  if (buddyLook == BL_ROBOT) bdDrawRobot(ox, oy);
  else bdDrawNew(ox, oy);
  if (bdPetAsk()) {
    // Sprechblase ganz oben rechts (helle Fläche, dunkle Schrift) mit Zipfel
    font(FONT_SMALL);
    color(0);
    box(54, 0, 18, 10);
    color(1);
    txt(56, 6, "PET?");
    color(2);                      // XOR: Kasten umdrehen
    box(55, 0, 17, 8);
    color(1);
    pixel(56, 8);
    pixel(55, 9);
  }
  if (held() && holdMs() > 150) drawHoldBar(LONG_PRESS_MS);
  present();
}

// Großes Gesicht für das Hauptmenü: schaut hin und her und blinzelt
void iconBuddy(int ox) {
  uint32_t t = millis();
  bool shut = (t % 3200) < 150;
  if (buddyLook != BL_ROBOT) {
    // Blinzeln hier selbst steuern, nicht das vom Buddy-Bildschirm
    bool wasBlinking = bdBlinking;
    bdBlinking = false;
    int lx = (int)lroundf(sinf(t / 1100.0f) * 3);
    bdDrawLook(buddyLook, ox, -1, shut ? EYE_CLOSED : EYE_OPEN, 0.0f, lx, 0, false);
    bdBlinking = wasBlinking;
  } else {
    int lx = (int)lroundf(sinf(t / 1100.0f) * 3);
    frame(ox + 12, 4, 48, 30);
    color(0);
    pixel(ox + 12, 4); pixel(ox + 59, 4); pixel(ox + 12, 33); pixel(ox + 59, 33);
    color(1);
    vline(ox + 36, 1, 3);
    if (blink(600)) box(ox + 35, 0, 3, 2);
    for (int e = 0; e < 2; e++) {
      int ex = ox + lx + (e ? 42 : 20);
      if (shut) box(ex, 17, 10, 2);
      else roundBox(ex, 11, 10, 13);
    }
    eyeArc(ox + 36 + lx, 27, 10, false);
  }
}
