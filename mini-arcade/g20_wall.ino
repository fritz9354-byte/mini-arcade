// =====================================================================
// WALLKICKERS (hochkant)
// Das Männchen klebt an einer Wand und rutscht langsam nach unten.
// Tippen = von der Wand abstoßen, quer zur anderen Wand springen und
// dabei ein Stück höher kommen. Stacheln an den Wänden meiden.
// Der Bildschirm schiebt nach oben nach: wer zu tief rutscht, verliert.
// =====================================================================

const float WK_G = 300.0f;
const float WK_VX = 70.0f;           // Absprung quer
const float WK_VY = 100.0f;          // Absprung nach oben
const float WK_SLIDE = 10.0f;        // Rutschtempo an der Wand
const int   WK_XL = 10;              // linke Wand (rechte Kante)
const int   WK_XR = 30;              // rechte Wand (linke Kante)
const int   WK_N = 16;
const float WK_START_Y = 50.0f;

WkSpike wkSp[WK_N];
int wkCount = 0, wkSide = 0, wkRun = 0, wkPlayer = 0;     // wkPlayer: 0 links, 1 rechts
float wkNextY = -6.0f;
float wkX = 0, wkY = 0, wkVX = 0, wkVY = 0, wkCam = 0, wkBest = 0;
bool wkFly = false, wkNewBest = false, wkSpiked = false;

int wkScore() { return (int)((WK_START_Y - wkBest) / 10.0f); }

// Nächsten Stachel weiter oben erzeugen. Abstand und Länge wachsen mit der Höhe.
void wkGen() {
  float score = (WK_START_Y - wkNextY) / 10.0f;
  float gap = 44.0f + (float)random(0, 17) - fminf(score * 0.15f, 8.0f);
  if (gap < 36.0f) gap = 36.0f;
  wkNextY -= gap;
  if (wkRun >= 2 || random(0, 100) < 50) {
    wkSide = 1 - wkSide;
    wkRun = 1;
  } else {
    wkRun++;
  }
  WkSpike& s = wkSp[wkCount % WK_N];
  wkCount++;
  s.y = wkNextY;
  s.side = wkSide;
  s.len = 5 + (int)fminf(score / 30.0f, 2.0f);
}

void wkStart() {
  for (int i = 0; i < WK_N; i++) wkSp[i].len = 0;
  wkCount = 0;
  wkNextY = WK_START_Y - 56.0f;
  wkSide = (int)random(0, 2);
  wkRun = 0;
  wkCam = 0;
  wkPlayer = 0;
  wkX = WK_XL;
  wkY = WK_START_Y;
  wkBest = WK_START_Y;
  wkVX = 0;
  wkVY = 0;
  wkFly = false;
  wkNewBest = false;
  wkSpiked = false;
  while (wkNextY > wkCam - 90.0f) wkGen();
  setPhase(PH_READY);
}

bool wkSpikeHit() {
  for (int i = 0; i < WK_N; i++) {
    const WkSpike& s = wkSp[i];
    if (s.len == 0) continue;
    if (wkY + 4 <= s.y || wkY >= s.y + s.len) continue;
    if (s.side == 0) {
      if (wkX < WK_XL + 3 && wkX + 4 > WK_XL) return true;
    } else {
      if (wkX + 4 > WK_XR - 3 && wkX < WK_XR) return true;
    }
  }
  return false;
}

void wkDie(bool spiked) {
  wkSpiked = spiked;
  wkNewBest = wkScore() > bestWall;
  if (wkNewBest) {
    bestWall = wkScore();
    prefs.putInt("wkH", bestWall);
  }
  partsSpawn(wkX + 2, wkY - wkCam + 2);
  screenFlash(120);
  blockButton(1000);
  setPhase(PH_DEAD);
}

void wkUpdate(float dt) {
  if (phase == PH_DEAD) {
    partsUpdate(dt);
    if (phaseMs() > 800) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      wkStart();
    }
    return;
  }
  if (phase == PH_READY) {
    if (btn.pressed) setPhase(PH_PLAY);
    return;
  }

  float s = fminf(3.0f + wkScore() * 0.04f, 10.0f);
  if (!wkFly && btn.pressed) {
    wkFly = true;
    wkVX = wkPlayer == 0 ? WK_VX : -WK_VX;
    wkVY = -WK_VY;
  }
  if (wkFly) {
    wkVY += WK_G * dt;
    wkX += wkVX * dt;
    wkY += wkVY * dt;
    if (wkPlayer == 0 && wkX + 4 >= WK_XR) {
      wkX = WK_XR - 4;
      wkFly = false;
      wkPlayer = 1;
    } else if (wkPlayer == 1 && wkX <= WK_XL) {
      wkX = WK_XL;
      wkFly = false;
      wkPlayer = 0;
    }
  } else {
    wkY += WK_SLIDE * dt;
  }
  wkCam -= s * dt;
  if (wkY - wkCam < 26.0f) wkCam = wkY - 26.0f;
  if (wkY < wkBest) wkBest = wkY;
  while (wkNextY > wkCam - 90.0f) wkGen();

  if (wkSpikeHit()) wkDie(true);
  else if (wkY - wkCam + 4 >= 70.0f) wkDie(false);
}

void wkDrawWalls() {
  int base = (int)floorf(wkCam / 4.0f) * 4;
  for (int wy = base; wy < wkCam + 76; wy += 4) {
    int sy = (int)lroundf(wy - wkCam);
    int k = (wy / 4) & 1;
    pixel(3 + k * 3, sy);
    pixel(33 + k * 3, sy);
    hline(1, sy + 2, 3 + k);
    hline(36 - k, sy + 2, 3 + k);
  }
  vline(WK_XL - 1, 0, scrH);
  vline(WK_XR, 0, scrH);
}

void wkDrawSpike(int side, int sy, int len) {
  for (int i = 0; i < len; i++) {
    float t = fabsf(i - (len - 1) / 2.0f) / (len / 2.0f);
    int w = (int)(3.0f * (1.0f - t) + 0.5f);
    if (w < 1) w = 1;
    if (side == 0) hline(WK_XL, sy + i, w);
    else hline(WK_XR - w, sy + i, w);
  }
}

void wkDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    drawOverPortrait("GAME", "OVER", wkScore(), wkSpiked ? "SPIKES" : "FELL", bestWall, wkNewBest);
    return;
  }

  display.clearBuffer();
  wkDrawWalls();
  for (int i = 0; i < WK_N; i++) {
    const WkSpike& s = wkSp[i];
    if (s.len == 0) continue;
    int sy = (int)lroundf(s.y - wkCam);
    if (sy > scrH || sy + s.len < 0) continue;
    wkDrawSpike(s.side, sy, s.len);
  }

  if (phase != PH_DEAD) {
    int px = (int)lroundf(wkX), py = (int)lroundf(wkY - wkCam);
    box(px, py, 4, 4);
    color(0);
    pixel(wkPlayer == 0 ? px + 2 : px + 1, py + 1);
    color(1);
  } else {
    partsDraw();
  }

  font(FONT_SMALL);
  if (phase == PH_READY) {
    txtBoxC(14, "TAP=KICK");
    txtBoxC(22, "AVOID");
    txtBoxC(30, "SPIKES");
  } else {
    snprintf(buf, sizeof(buf), "%d", wkScore());
    txtBoxR(6, buf);
  }
  present();
}
