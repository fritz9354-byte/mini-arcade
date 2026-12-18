// =====================================================================
// SQUISHY JUMP
// Knopf halten = der Schleim wird zusammengedrückt und lädt Kraft.
// Loslassen = er springt, je länger geladen, desto weiter.
// Von Säule zu Säule hüpfen. Daneben fallen oder auf Stacheln landen = vorbei.
// =====================================================================

const float SQ_G = 260.0f;
const float SQ_COS = 0.5736f;        // Absprungwinkel 55 Grad
const float SQ_SIN = 0.8192f;
const float SQ_RMIN = 8.0f;          // kürzester Sprung (px)
const float SQ_RMAX = 62.0f;         // weitester Sprung (px)
const float SQ_CHARGE_T = 1.1f;      // so lange bis voll geladen (s)
const int   SQ_N = 8;
const int   SQ_TOP_MIN = 22;
const int   SQ_TOP_MAX = 32;

SqPlat sqP[SQ_N];
int sqLast = 0, sqCur = 0, sqScore = 0;
float sqX = 0, sqY = 0, sqVX = 0, sqVY = 0, sqCam = 0, sqCharge = 0;
bool sqAir = false, sqCharging = false, sqNewBest = false;

// Nächste Säule erzeugen. Der Abstand ist so begrenzt, dass man sie immer
// erreicht, auch wenn man am linken Rand der letzten Säule gelandet ist.
void sqGen() {
  int k = ++sqLast;
  const SqPlat& q = sqP[(k - 1) % SQ_N];
  SqPlat& p = sqP[k % SQ_N];
  int wMax = 24 - (sqScore / 2 < 10 ? sqScore / 2 : 10);
  int w = (int)random(wMax - 4, wMax + 1);
  int gapMax = (int)SQ_RMAX - 4 - q.w;
  int grow = 14 + sqScore * 3 / 2;
  if (gapMax > grow) gapMax = grow;
  if (gapMax < 10) gapMax = 10;
  int gap = 8 + (int)random(0, gapMax - 8 + 1);
  p.x = q.x + q.w + gap;
  p.w = w;
  p.y = clampi(q.y + (int)random(-4, 5), SQ_TOP_MIN, SQ_TOP_MAX);
  p.spike = -1;
  if (w >= 18 && sqScore >= 4 && random(0, 100) < 35) p.spike = random(0, 2) ? 3 : w - 7;
}

void sqStart() {
  sqP[0].x = -6;
  sqP[0].w = 36;
  sqP[0].y = 28;
  sqP[0].spike = -1;
  sqLast = 0;
  sqCur = 0;
  sqScore = 0;
  while (sqLast < 5) sqGen();
  sqX = 10;
  sqY = 28;
  sqVX = 0;
  sqVY = 0;
  sqCam = sqX - 16;
  sqCharge = 0;
  sqAir = false;
  sqCharging = false;
  sqNewBest = false;
  setPhase(PH_READY);
}

void sqDie() {
  sqNewBest = sqScore > bestSquishy;
  if (sqNewBest) {
    bestSquishy = sqScore;
    prefs.putInt("sqJ", bestSquishy);
  }
  partsSpawn(sqX - sqCam, sqY - 3);
  screenFlash(120);
  blockButton(1000);
  sqCharging = false;
  setPhase(PH_DEAD);
}

void sqJump() {
  float r = SQ_RMIN + (SQ_RMAX - SQ_RMIN) * sqCharge;
  float v = sqrtf(r * SQ_G / 0.9397f);
  sqVX = v * SQ_COS;
  sqVY = -v * SQ_SIN;
  sqAir = true;
}

void sqLandOn(int j) {
  const SqPlat& p = sqP[j % SQ_N];
  sqY = p.y;
  sqVX = 0;
  sqVY = 0;
  sqAir = false;
  if (p.spike >= 0 && sqX >= p.x + p.spike - 1.5f && sqX <= p.x + p.spike + 5.5f) {
    sqDie();
    return;
  }
  if (j > sqCur) {
    sqScore += j - sqCur;
    sqCur = j;
  }
  while (sqLast < sqCur + 5) sqGen();
}

void sqUpdate(float dt) {
  if (phase == PH_DEAD) {
    partsUpdate(dt);
    if (phaseMs() > 900) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      sqStart();
    }
    return;
  }

  sqCam += (sqX - 16 - sqCam) * fminf(1.0f, dt * 5.0f);

  if (phase == PH_READY) {
    if (btn.pressed) {
      sqCharging = true;
      sqCharge = 0;
      setPhase(PH_PLAY);
    }
    return;
  }

  if (btn.pressed) {
    sqCharging = true;
    sqCharge = 0;
  }
  if (sqCharging && held()) sqCharge = fminf(1.0f, sqCharge + dt / SQ_CHARGE_T);
  if (btn.released) {
    if (sqCharging && !sqAir) sqJump();
    sqCharging = false;
    sqCharge = 0;
  }

  if (!sqAir) return;

  float py = sqY;
  sqVY += SQ_G * dt;
  sqX += sqVX * dt;
  sqY += sqVY * dt;
  for (int j = (sqCur > 0 ? sqCur - 1 : 0); j <= sqLast; j++) {
    const SqPlat& p = sqP[j % SQ_N];
    if (sqX < p.x - 1.5f || sqX > p.x + p.w + 1.5f) continue;
    if (sqVY > 0 && py <= p.y + 0.01f && sqY >= p.y) {
      sqLandOn(j);
      return;
    }
    if (sqY > p.y + 1.0f) {           // seitlich gegen die Säule
      sqVX = 0;
      sqX = (sqX < p.x + p.w * 0.5f) ? p.x - 1.6f : p.x + p.w + 1.6f;
    }
  }
  if (sqY > 46) sqDie();
}

// Schleim: Halbkugel mit flachem Boden. by = Boden, w = Breite, h = Höhe
void sqDrawBlob(int cx, int by, int w, int h) {
  for (int r = 0; r < h; r++) {
    float t = (r + 0.5f) / h;
    int hw = (int)(w * 0.5f * sqrtf(1.0f - t * t) + 0.5f);
    hline(cx - hw, by - 1 - r, 2 * hw + 1);
  }
  if (h >= 4) {
    color(0);
    pixel(cx - 2, by - 1 - h / 2);
    pixel(cx + 2, by - 1 - h / 2);
    color(1);
  }
}

void sqDrawPlat(int x, int y, int w, int spike) {
  box(x, y, w, 2);
  vline(x, y, 40 - y);
  vline(x + w - 1, y, 40 - y);
  for (int yy = y + 5; yy < 40; yy += 4) {
    for (int xx = x + 2; xx < x + w - 2; xx += 3) pixel(xx, yy);
  }
  if (spike >= 0) {
    hline(x + spike, y - 1, 4);
    hline(x + spike + 1, y - 2, 2);
  }
}

void sqDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("JUMPS %d"), sqScore);
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestSquishy);
    int medal = sqScore >= 50 ? 3 : (sqScore >= 25 ? 2 : (sqScore >= 10 ? 1 : 0));
    drawOverScreen("GAME OVER", buf, b2, sqNewBest, medal);
    return;
  }

  display.clearBuffer();
  for (int j = (sqCur > 1 ? sqCur - 2 : 0); j <= sqLast; j++) {
    const SqPlat& p = sqP[j % SQ_N];
    int x = (int)lroundf(p.x - sqCam);
    if (x > W || x + p.w < 0) continue;
    sqDrawPlat(x, p.y, p.w, p.spike);
  }

  int sx = (int)lroundf(sqX - sqCam), sy = (int)lroundf(sqY);
  int w = 8, h = 6;
  if (sqAir) {
    w = 6;
    h = 8;
  } else if (sqCharging) {
    w = 8 + (int)(3.0f * sqCharge);
    h = 6 - (int)(3.0f * sqCharge);
  }
  if (phase != PH_DEAD) sqDrawBlob(sx, sy, w, h);
  else partsDraw();

  if (phase == PH_READY) {
    font(FONT_SMALL);
    txtBoxC(10, "HOLD = CHARGE");
    txtBoxC(18, "RELEASE = JUMP");
  } else {
    frame(1, 1, 26, 4);
    box(2, 2, (int)(24.0f * sqCharge), 2);
    font(FONT_SMALL);
    snprintf(buf, sizeof(buf), "%d", sqScore);
    txtBoxR(6, buf);
  }
  present();
}
