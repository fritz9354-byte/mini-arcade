// =====================================================================
// FISHING (hochkant)
// Halten = Haken sinkt, Loslassen = Haken kommt hoch.
// Fische am Haken zählen, sobald er oben ist. Quallen klauen den Fang.
// Wer schafft in der Zeit die meisten Punkte?
// =====================================================================

const int   FI_X     = 20;
const int   FI_SURF  = 30;      // Wasserlinie (Welt)
const int   FI_BED   = 210;     // Meeresgrund
const float FI_DOWN  = 50.0f;
const float FI_UP    = 64.0f;
const int   FI_CAP   = 5;       // so viele Fische passen an den Haken
const int   FI_N     = 12;
const int   FI_MODES = 5;
const int   FI_SECS[FI_MODES] = {30, 60, 120, 180, 300};
const char* const FI_MODE_NAMES[FI_MODES] = {"30 SEC", "1 MIN", "2 MIN", "3 MIN", "5 MIN"};
const char* const FI_MODE_SHORT[FI_MODES] = {"30S", "1M", "2M", "3M", "5M"};

enum { FI_SMALL, FI_MID, FI_DEEP, FI_GOLD, FI_JELLY };
const uint8_t FI_VALUE[4] = {1, 2, 3, 6};

const char* const FI_SPR_SMALL[] = {"#.###.", ".#####", "#.###."};
const char* const FI_SPR_MID[]   = {"...####.", "#.######", ".#####.#", "#.######", "...####."};
const char* const FI_SPR_DEEP[]  = {"#...####.", "##.######", ".######.#", "##.######", "#...#.#.#"};
const char* const FI_SPR_GOLD[]  = {"#.####.", ".######", ".####.#", "#.####."};
const char* const FI_SPR_JELLY[2][6] = {
  {".###.", "#####", "#.#.#", "#####", "#.#.#", ".#.#."},
  {".###.", "#####", "#.#.#", "#####", ".#.#.", "#.#.#"},
};
const char* const* const FI_SPR[4] = {FI_SPR_SMALL, FI_SPR_MID, FI_SPR_DEEP, FI_SPR_GOLD};
const uint8_t FI_SPR_W[5] = {6, 8, 9, 7, 5};
const uint8_t FI_SPR_H[5] = {3, 5, 5, 4, 6};

FiFish fiF[FI_N];
uint8_t fiHook[FI_CAP];
int fiHookN = 0, fiMode = 1, fiScore = 0, fiCount = 0, fiPop = 0;
float fiY = FI_SURF, fiCam = 0, fiTime = 0, fiPopT = 0, fiJellyT = 0, fiT = 0;
bool fiNewBest = false;

// Feste Plätze: 0-3 klein, 4-6 mittel, 7-9 tief (9 manchmal Gold), 10-11 Quallen
uint8_t fiSlotType(int i) {
  if (i < 4) return FI_SMALL;
  if (i < 7) return FI_MID;
  if (i < 10) return FI_DEEP;
  return FI_JELLY;
}

void fiSpawn(int i, bool anywhere) {
  FiFish& f = fiF[i];
  uint8_t t = fiSlotType(i);
  if (i == 9 && random(100) < 35) t = FI_GOLD;
  int lo, hi;
  float sp;
  switch (t) {
    case FI_SMALL: lo = 40;  hi = 88;  sp = random(12, 24); break;
    case FI_MID:   lo = 88;  hi = 140; sp = random(16, 28); break;
    case FI_DEEP:  lo = 140; hi = 200; sp = random(20, 32); break;
    case FI_GOLD:  lo = 168; hi = 200; sp = 42;             break;
    default:       lo = 84;  hi = 194; sp = random(5, 9);   break;
  }
  bool right = random(2);
  f.type = t;
  f.y = random(lo, hi);
  f.vx = right ? sp : -sp;
  if (anywhere) f.x = random(0, 36);
  else f.x = right ? -10 - random(0, 30) : 42 + random(0, 30);
}

void fiStart() {
  fiY = FI_SURF;
  fiCam = 0;
  setPhase(PH_READY);
}

void fiBegin() {
  for (int i = 0; i < FI_N; i++) fiSpawn(i, true);
  fiHookN = 0;
  fiScore = 0;
  fiCount = 0;
  fiPopT = 0;
  fiJellyT = 0;
  fiY = FI_SURF;
  fiCam = 0;
  fiNewBest = false;
  fiTime = FI_SECS[fiMode];
  setPhase(PH_PLAY);
}

void fiTimeUp() {
  fiNewBest = fiScore > bestFish[fiMode];
  if (fiNewBest) {
    bestFish[fiMode] = fiScore;
    prefs.putInt(FISH_KEYS[fiMode], fiScore);
  }
  screenFlash(150);
  blockButton(OVER_LOCK_MS);
  setPhase(PH_OVER);
}

void fiUpdate(float dt) {
  fiT += dt;
  if (phase == PH_READY) {
    if (btn.tap) fiMode = (fiMode + 1) % FI_MODES;
    if (btn.longPress) {
      blockButton(0);
      fiBegin();
    }
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      fiStart();
    }
    return;
  }

  // PH_PLAY
  fiTime -= dt;
  if (fiTime <= 0) {
    fiTime = 0;
    fiTimeUp();
    return;
  }
  if (fiPopT > 0) fiPopT -= dt;
  if (fiJellyT > 0) fiJellyT -= dt;

  if (held()) {
    fiY = fminf(fiY + FI_DOWN * dt, (float)(FI_BED - 4));
  } else if (fiY > FI_SURF) {
    fiY -= FI_UP * dt;
    if (fiY <= FI_SURF) {
      fiY = FI_SURF;
      if (fiHookN > 0) {
        int sum = 0;
        for (int k = 0; k < fiHookN; k++) sum += FI_VALUE[fiHook[k]];
        fiScore += sum;
        fiCount += fiHookN;
        fiPop = sum;
        fiPopT = 1.0f;
        fiHookN = 0;
        screenFlash(50);
      }
    }
  }

  int hy = (int)fiY;
  for (int i = 0; i < FI_N; i++) {
    FiFish& f = fiF[i];
    f.x += f.vx * dt;
    if (f.type == FI_JELLY) f.y += sinf(fiT * 1.5f + i) * 6.0f * dt;
    if ((f.vx > 0 && f.x > 44) || (f.vx < 0 && f.x < -12)) {
      fiSpawn(i, false);
      continue;
    }
    if (hy <= FI_SURF + 2) continue;
    if (!rectHit(FI_X - 1, hy - 2, 4, 4, (int)f.x, (int)f.y, FI_SPR_W[f.type], FI_SPR_H[f.type])) continue;
    if (f.type == FI_JELLY) {
      if (fiJellyT <= 0 && fiHookN > 0) {
        fiHookN = 0;        // Qualle! Der Fang schwimmt weg
        fiJellyT = 1.0f;
        fiPop = -1;
        fiPopT = 1.0f;
        screenFlash(120);
      }
    } else if (fiHookN < FI_CAP) {
      fiHook[fiHookN++] = f.type;
      fiSpawn(i, false);
    }
  }

  fiCam = clampf(fiY - 30, 0, (float)(FI_BED + 8 - 72));
}

void fiDrawHook(int y) {
  vline(FI_X, y - 3, 3);
  pixel(FI_X, y);
  pixel(FI_X + 1, y + 1);
  pixel(FI_X + 2, y);
  pixel(FI_X + 2, y - 1);
  // gefangene Fische hängen als Bündel dran
  for (int k = 0; k < fiHookN; k++) {
    int fx = FI_X - 3 + (k % 2) * 4;
    int fy = y + 2 + k * 2;
    box(fx, fy, 2, 3);
    pixel(fx, fy + 4);
    pixel(fx + 1, fy + 4);
    if (fiHook[k] == FI_GOLD && blink(150)) pixel(fx - 1, fy);
  }
}

void fiDrawWorld() {
  int cam = (int)fiCam;
  int sy = FI_SURF - cam;

  // Wolke und Boot
  if (sy > -2) {
    hline(30, sy - 15, 5);
    hline(28, sy - 14, 9);
    hline(8, sy - 3, 18);
    hline(9, sy - 2, 16);
    hline(10, sy - 1, 14);
    box(12, sy - 8, 2, 2);
    vline(12, sy - 6, 3);
    line(13, sy - 6, FI_X, sy - 11);
  }

  // Wellen
  int ph = (int)(fiT * 8);
  for (int x = 0; x < scrW; x++) {
    if (x >= 9 && x < 25 && sy > -2) continue;
    pixel(x, sy + (((x + ph) % 6) < 3 ? 0 : 1));
  }

  // Schwebeteilchen zeigen die Tiefe
  for (int k = 0; k < 16; k++) {
    int wy = FI_SURF + 10 + (k * 53) % (FI_BED - FI_SURF - 14);
    pixel((k * 17 + 3) % scrW, wy - cam);
  }
  // Tiefenmarken
  for (int wy = FI_SURF + 20; wy < FI_BED; wy += 20) {
    hline(scrW - 2, wy - cam, 2);
  }

  // Meeresgrund mit Seegras
  int by = FI_BED - cam;
  if (by < scrH) {
    for (int x = 0; x < scrW; x++) {
      int top = by + ((x * 7) % 3);
      for (int y = top; y < scrH; y += 2) pixel(x, y + (x & 1));
      pixel(x, top);
    }
    int sway = blink(400) ? 1 : 0;
    for (int k = 0; k < 3; k++) {
      int gx = 5 + k * 13;
      for (int y = 0; y < 8 + k * 2; y++) pixel(gx + ((y / 2 + sway) % 2), by - y);
    }
  }

  for (int i = 0; i < FI_N; i++) {
    const FiFish& f = fiF[i];
    int fx = (int)f.x;
    int fy = (int)f.y - cam;
    if (fy < -8 || fy > scrH) continue;
    if (f.type == FI_JELLY) {
      drawSprite(FI_SPR_JELLY[blink(300) ? 0 : 1], 6, fx, fy, false);
    } else {
      drawSprite(FI_SPR[f.type], FI_SPR_H[f.type], fx, fy, f.vx < 0);
      if (f.type == FI_DEEP) {
        // Leuchte vom Anglerfisch
        int lx = f.vx < 0 ? fx - 1 : fx + 9;
        if (blink(250)) pixel(lx, fy - 1);
      }
      if (f.type == FI_GOLD && blink(150)) {
        pixel(fx + 3, fy - 2);
        pixel(fx + 3, fy + 5);
      }
    }
  }

  // Schnur von der Rutenspitze bis zum Haken
  int hy = (int)fiY - cam;
  int top = sy - 11;
  if (top < 0) top = 0;
  if (hy - 3 > top) vline(FI_X, top, hy - 3 - top);
  fiDrawHook(hy);
}

void fiDraw() {
  char buf[20];

  if (phase == PH_READY) {
    display.clearBuffer();
    font(FONT_MID);
    txtC(8, "FISHING");
    hline(0, 10, scrW);
    drawSprite(FI_SPR_MID, 5, 4, 15, false);
    drawSprite(FI_SPR_SMALL, 3, 28, 18, true);
    font(FONT_SMALL);
    txtC(30, "TIME");
    font(FONT_BIG);
    txtC(41, FI_MODE_NAMES[fiMode]);
    font(FONT_SMALL);
    snprintf(buf, sizeof(buf), tr("BEST %d"), bestFish[fiMode]);
    txtC(50, buf);
    if (held()) {
      drawHoldBar(LONG_PRESS_MS);
    } else {
      txtC(61, "TAP:TIME");
      txtC(69, "HOLD:GO");
    }
    present();
    return;
  }

  if (phase == PH_OVER) {
    char b2[16];
    snprintf(b2, sizeof(b2), tr("%d FISH"), fiCount);
    drawOverPortrait("TIME", "UP!", fiScore, b2, bestFish[fiMode], fiNewBest);
    return;
  }

  display.clearBuffer();
  fiDrawWorld();

  // Anzeige oben: Zeit, Punkte, freie Plätze am Haken
  color(0);
  box(0, 0, scrW, 8);
  color(1);
  font(FONT_SMALL);
  int t = (int)ceilf(fiTime);
  snprintf(buf, sizeof(buf), "%d:%02d", t / 60, t % 60);
  if (t > 10 || blink(250)) txt(0, 6, buf);
  snprintf(buf, sizeof(buf), "%d", fiScore);
  txt(scrW - textWidth(buf), 6, buf);
  hline(0, 7, scrW);
  for (int k = 0; k < FI_CAP; k++) {
    int px = 14 + k * 3;
    if (k < fiHookN) box(px, 9, 2, 2);
    else pixel(px, 10);
  }

  if (fiPopT > 0) {
    if (fiPop < 0) snprintf(buf, sizeof(buf), tr("LOST!"));
    else snprintf(buf, sizeof(buf), "+%d", fiPop);
    txtBoxC(42, buf);
  }
  if (fiHookN >= FI_CAP && blink(300)) txtBoxC(50, "FULL");
  present();
}
