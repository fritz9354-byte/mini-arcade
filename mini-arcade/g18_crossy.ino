// =====================================================================
// CHICKEN HOP (Strasse queren)
// Das Hühnchen hüpft von unten nach oben über die Spuren.
// Tippen = ein Feld nach vorn hüpfen. Halten = Lauf beenden (Game Over).
// Straße: Autos fahren hin und her, ihnen ausweichen (nur durch Timing).
// Fluss: auf einem Baumstamm landen, er trägt dich nach links oder rechts.
// Wer zu lange wartet, wird vom unteren Bildschirmrand eingeholt.
// Game Over: Tippen = nochmal, Halten = Spiel-Auswahl.
// =====================================================================

const int   CR_RING = 20;
const float CR_HOP_T = 0.12f;

CrLane crL[CR_RING];
int crTop = -1, crPrevType = 0, crPrevDir = 1, crRun = 0;
int crRow = 0, crScore = 0, crLog = -1;
float crX = 36, crCam = -1, crHopT = 0, crLogOff = 0, crLogPrevPos = 0;
bool crNewBest = false;

// Linke Kante von Auto / Baumstamm Nummer i auf Spur r, in Pixeln
float crObjPos(int r, int i) {
  const CrLane& L = crL[r % CR_RING];
  float a = fmodf(L.off + i * ((float)L.period / L.n), (float)L.period);
  if (a < 0) a += L.period;
  return a - L.w;
}

int crFindLog(int r, float x) {
  const CrLane& L = crL[r % CR_RING];
  for (int i = 0; i < L.n; i++) {
    float q = fmodf(x - crObjPos(r, i), (float)L.period);   // die Welt wiederholt sich seitlich endlos
    if (q < 0) q += L.period;
    if (q <= L.w + 1.0f || q >= L.period - 1.0f) return i;
  }
  return -1;
}

// Waagerechte Kamera: Das Hühnchen bleibt immer in der Bildschirmmitte, die Welt (0..W) wandert um es herum.
// Verschiebung, mit der Welt-Positionen auf den Bildschirm kommen.
int crOxNow() { return W / 2 - (int)lroundf(crX); }

// Linke Kante von Objekt i auf dem Bildschirm, in 0 .. period-1 (weitere Kopien liegen jeweils eine Periode daneben)
int crScreenX(int r, int i, int ox) {
  int P = crL[r % CR_RING].period;
  int sx = ((int)crObjPos(r, i) + ox) % P;
  return sx < 0 ? sx + P : sx;
}

// Höhe (obere Kante) der Spur r auf dem Bildschirm
int crLaneY(int r) { return 32 - (int)lroundf((r - crCam) * 8.0f); }

// Die Spuren werden mit jeder Reihe etwas schwerer: erst wenige, langsame Autos
// mit großen Lücken, später mehr und schnellere. Flüsse kommen anfangs selten.
void crGenRow(int r) {
  CrLane& L = crL[r % CR_RING];
  int t = 0;
  if (r >= 2) {
    int roll = (int)random(0, 100);
    int riverP = 10 + (r < 40 ? r / 2 : 20);          // 10 % am Anfang, später 30 %
    int grassP = 34;
    t = roll < grassP ? 0 : (roll < 100 - riverP ? 1 : 2);
    if (t != 0 && t == crPrevType && crRun >= 2) t = 0;
  }
  crRun = (t == crPrevType) ? crRun + 1 : 1;
  L.type = t;
  L.dir = (t == crPrevType) ? -crPrevDir : (random(0, 2) ? 1 : -1);
  if (t == 0) L.dir = 1;
  L.off = (float)random(0, 90);
  if (t == 1) {
    L.speed = 11.0f + (float)random(0, 8) + fminf(r * 0.25f, 16.0f);
    int twoP = r * 2 < 60 ? r * 2 : 60;                // Anteil Spuren mit 2 Autos
    L.n = random(0, 100) < twoP ? 2 : 1;
    L.w = 10 + (int)random(0, 3);
    L.period = 100 + (int)random(0, 16);               // Lücke bei 1 Auto: ca. 90 px, bei 2: ca. 40 px
  } else if (t == 2) {
    L.speed = 7.0f + (float)random(0, 6) + fminf(r * 0.15f, 8.0f);
    L.n = 3;
    int shrink = r / 6 < 6 ? r / 6 : 6;
    L.w = 24 - shrink + (int)random(0, 3);            // Stämme anfangs sehr breit
    L.period = 100 + (int)random(0, 13);
  } else {
    L.speed = 0;
    L.n = 0;
    L.w = 0;
    L.period = 100;
  }
  crPrevType = t;
  crPrevDir = L.dir;
}

void crStart() {
  crTop = -1;
  crPrevType = 0;
  crPrevDir = 1;
  crRun = 0;
  for (int k = 0; k < CR_RING; k++) crL[k].type = 0;
  while (crTop < 10) crGenRow(++crTop);
  crRow = 0;
  crScore = 0;
  crLog = -1;
  crX = 36;
  crCam = -1;
  crHopT = 0;
  crNewBest = false;
  setPhase(PH_READY);
}

// Lauf zu Ende. dead = mit kurzer Sterbe-Pause, sonst (Halten) gleich Game Over
void crFinish(bool dead) {
  crNewBest = crScore > bestCrossy;
  if (crNewBest) {
    bestCrossy = crScore;
    prefs.putInt("crR", bestCrossy);
  }
  if (dead) {
    partsSpawn((float)(W / 2), crLaneY(crRow) + 4);
    screenFlash(120);
    blockButton(1000);
    setPhase(PH_DEAD);
  } else {
    blockButton(0);
    setPhase(PH_OVER);
  }
}

// Auf einer Fluss-Spur: Baumstamm unter dem Hühnchen suchen
bool crBoardLog() {
  crLog = crFindLog(crRow, crX);
  if (crLog < 0) return false;
  crLogPrevPos = crObjPos(crRow, crLog);
  return true;
}

void crHop() {
  int nr = crRow + 1;
  while (crTop < nr + 1) crGenRow(++crTop);
  crRow = nr;
  crHopT = CR_HOP_T;
  if (crRow > crScore) crScore = crRow;
  if (crL[crRow % CR_RING].type == 2 && !crBoardLog()) crFinish(true);
}

void crUpdate(float dt) {
  if (phase == PH_DEAD) {
    partsUpdate(dt);
    if (phaseMs() > 800) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      crStart();
    }
    return;
  }
  if (phase == PH_READY) {
    if (btn.tap) {
      setPhase(PH_PLAY);
      crHop();
    } else if (btn.longPress) {
      gameExit();
    }
    return;
  }

  if (crHopT > 0) crHopT = fmaxf(0.0f, crHopT - dt);
  for (int k = 0; k < CR_RING; k++) {
    CrLane& L = crL[k];
    if (L.type == 0) continue;
    L.off += L.dir * L.speed * dt;
    if (L.off >= L.period) L.off -= L.period;
    if (L.off < 0) L.off += L.period;
  }

  if (btn.longPress) {
    crFinish(false);
    return;
  }
  if (btn.tap) crHop();
  if (phase != PH_PLAY) return;

  const CrLane& L = crL[crRow % CR_RING];
  if (L.type == 2) {
    float p = crObjPos(crRow, crLog);
    float d = p - crLogPrevPos;                           // Weg des Stamms; beim Umbruch der Spur korrigieren
    if (d > L.period * 0.5f) d -= L.period;
    else if (d < -L.period * 0.5f) d += L.period;
    crLogPrevPos = p;
    crX += d;
  } else if (L.type == 1) {
    for (int i = 0; i < L.n; i++) {
      float q = fmodf(crX - crObjPos(crRow, i), (float)L.period);
      if (q < 0) q += L.period;
      if (q < L.w + 2.5f || q > L.period - 2.5f) {
        crFinish(true);
        return;
      }
    }
  }

  while (crTop < (int)crCam + 8) crGenRow(++crTop);
  float creep = fminf(0.07f + crScore * 0.003f, 0.25f);
  crCam += creep * dt;
  float want = crRow - 1.0f;
  if (crCam < want) crCam += (want - crCam) * fminf(1.0f, dt * 8.0f);
  if (crCam - crRow >= 0.9f) crFinish(true);
}

void crDrawGrass(int r, int y, int ox) {
  int rr = r + 100;
  for (int k = 0; k < 7; k++) {
    int hx = (rr * 37 + k * 53 + 11) % 70;
    int hy = 1 + (rr * 17 + k * 29) % 6;
    int sx = ((hx + ox) % 70 + 70) % 70;                 // Muster wiederholt sich alle 70 Pixel
    pixel(sx, y + hy);
    if (sx + 70 < W) pixel(sx + 70, y + hy);
  }
}

void crDrawLane(int r, int y, int ox) {
  const CrLane& L = crL[r % CR_RING];
  if (L.type == 0) {
    crDrawGrass(r, y, ox);
  } else if (L.type == 1) {
    for (int x = 0; x < W; x++) if (((x - ox) & 1) == 0) pixel(x, y);
    for (int i = 0; i < L.n; i++) {
      int sx = crScreenX(r, i, ox);
      for (int xl = sx - L.period; xl < W; xl += L.period) {
        if (xl + L.w < 0) continue;
        box(xl, y + 1, L.w, 6);
        color(0);
        box(L.dir > 0 ? xl + L.w - 4 : xl + 2, y + 2, 2, 3);
        color(1);
      }
    }
  } else {
    int wv = ((int)(millis() / 250) + r * 3) % 6;
    for (int x = (((wv + ox) % 6) + 6) % 6 - 6; x < W; x += 6) hline(x, y + 3, 2);
    for (int i = 0; i < L.n; i++) {
      int sx = crScreenX(r, i, ox);
      for (int xl = sx - L.period; xl < W; xl += L.period) {
        if (xl + L.w < 0) continue;
        box(xl, y + 1, L.w, 6);
        color(0);
        hline(xl + 2, y + 3, L.w - 4);
        color(1);
      }
    }
  }
}

void crDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("SCORE %d"), crScore);
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestCrossy);
    int medal = crScore >= 50 ? 3 : (crScore >= 25 ? 2 : (crScore >= 10 ? 1 : 0));
    drawOverScreen("GAME OVER", buf, b2, crNewBest, medal);
    return;
  }

  display.clearBuffer();
  int ox = crOxNow();
  int r0 = (int)floorf(crCam) - 1;
  for (int r = r0; r <= r0 + 7; r++) {
    int y = crLaneY(r);
    if (y >= H || y < -8) continue;
    if (r < 0) crDrawGrass(r, y, ox);
    else if (r <= crTop) crDrawLane(r, y, ox);
  }

  if (phase != PH_DEAD) {
    float f = crHopT / CR_HOP_T;
    int py = crLaneY(crRow) + (int)(f * 8.0f) - (int)(sinf(f * 3.1416f) * 3.0f);
    int px = W / 2;
    box(px - 2, py + 2, 5, 5);
    pixel(px, py + 1);
    pixel(px + 3, py + 3);
    color(0);
    pixel(px + 1, py + 3);
    color(1);
  } else {
    partsDraw();
  }

  font(FONT_SMALL);
  if (phase == PH_READY) {
    txtBoxC(8, "TAP = HOP");
    txtBoxC(16, "HOLD = MENU");
  } else {
    snprintf(buf, sizeof(buf), "%d", crScore);
    txtBoxR(6, buf);
    if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
  }
  present();
}
