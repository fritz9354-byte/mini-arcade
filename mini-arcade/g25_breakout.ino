// =====================================================================
// BREAKOUT
// Knopf halten = der Schläger fährt nach rechts, loslassen = nach links.
// Der Ball zerstört die Steine. Vor dem Aufschlag: Tippen = Ball starten.
// 3 Leben. Ist die Wand weg, geht es schneller weiter.
// =====================================================================

const int   BR_COLS = 9;
const int   BR_ROWS = 4;
const int   BR_PW = 14;              // Schlägerbreite
const int   BR_PY = 37;              // Schläger-Höhe
const float BR_PSPEED = 56.0f;

uint8_t brB[BR_ROWS][BR_COLS];
float brPX = 29, brX = 36, brY = 34, brVX = 0, brVY = 0, brSpeed = 52;
int brLives = 3, brScore = 0, brLevel = 0, brLeft = 0;
bool brStuck = true, brNewBest = false;

void brFill() {
  brLeft = 0;
  for (int r = 0; r < BR_ROWS; r++) {
    for (int c = 0; c < BR_COLS; c++) {
      brB[r][c] = 1;
      brLeft++;
    }
  }
}

void brServe() {
  brStuck = true;
  brSpeed = 52.0f + brLevel * 6.0f;
}

void brStart() {
  brLives = 3;
  brScore = 0;
  brLevel = 0;
  brPX = 29;
  brNewBest = false;
  brFill();
  brServe();
  setPhase(PH_READY);
}

void brDie() {
  brNewBest = brScore > bestBreak;
  if (brNewBest) {
    bestBreak = brScore;
    prefs.putInt("brS", bestBreak);
  }
  screenFlash(120);
  blockButton(1000);
  setPhase(PH_DEAD);
}

void brUpdate(float dt) {
  if (phase == PH_DEAD) {
    if (phaseMs() > 900) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      brStart();
    }
    return;
  }
  if (phase == PH_READY) {
    if (btn.pressed) setPhase(PH_PLAY);
    return;
  }

  brPX += (held() ? BR_PSPEED : -BR_PSPEED) * dt;
  brPX = clampf(brPX, 0.0f, (float)(W - BR_PW));

  if (brStuck) {
    brX = brPX + BR_PW / 2.0f - 1.0f;
    brY = BR_PY - 3.0f;
    if (btn.pressed) {
      float a = ((int)random(-30, 31)) / 100.0f;
      brVX = brSpeed * sinf(a);
      brVY = -brSpeed * cosf(a);
      brStuck = false;
    }
    return;
  }

  float ox = brX, oy = brY;
  brX += brVX * dt;
  brY += brVY * dt;
  if (brX < 0) {
    brX = 0;
    brVX = fabsf(brVX);
  }
  if (brX > W - 2) {
    brX = W - 2;
    brVX = -fabsf(brVX);
  }
  if (brY < 0) {
    brY = 0;
    brVY = fabsf(brVY);
  }

  // Schläger
  if (brVY > 0 && brY + 2 >= BR_PY && oy + 2 <= BR_PY + 2 && brX + 2 >= brPX && brX <= brPX + BR_PW) {
    float off = ((brX + 1.0f) - (brPX + BR_PW / 2.0f)) / (BR_PW / 2.0f);
    off = clampf(off, -1.0f, 1.0f);
    float a = off * 1.0f;
    brVX = brSpeed * sinf(a);
    brVY = -brSpeed * cosf(a);
    brY = BR_PY - 2.0f;
  }

  // Steine (7 x 3 Pixel, Raster 8 x 4, ab y = 9): Feld unter der Ballmitte
  int c = (int)floorf((brX + 1.0f) / 8.0f);
  int r = (int)floorf((brY + 1.0f - 9.0f) / 4.0f);
  if (c >= 0 && c < BR_COLS && r >= 0 && r < BR_ROWS && brB[r][c]) {
    brB[r][c] = 0;
    brLeft--;
    brScore += BR_ROWS - r;
    int pc = (int)floorf((ox + 1.0f) / 8.0f);
    int pr = (int)floorf((oy + 1.0f - 9.0f) / 4.0f);
    if (pr != r) brVY = -brVY;
    if (pc != c) brVX = -brVX;
    if (pr == r && pc == c) brVY = -brVY;
    brSpeed = fminf(brSpeed + 0.6f, 110.0f);
    float n = sqrtf(brVX * brVX + brVY * brVY);
    if (n > 0.01f) {
      brVX *= brSpeed / n;
      brVY *= brSpeed / n;
    }
    if (brLeft <= 0) {
      brLevel++;
      brFill();
      brServe();
      screenFlash(80);
      return;
    }
  }

  if (brY > 41) {
    brLives--;
    if (brLives <= 0) brDie();
    else brServe();
  }
}

void brDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("SCORE %d"), brScore);
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestBreak);
    int medal = brScore >= 150 ? 3 : (brScore >= 80 ? 2 : (brScore >= 30 ? 1 : 0));
    drawOverScreen("GAME OVER", buf, b2, brNewBest, medal);
    return;
  }

  display.clearBuffer();
  for (int r = 0; r < BR_ROWS; r++) {
    for (int c = 0; c < BR_COLS; c++) {
      if (brB[r][c]) box(c * 8, 9 + r * 4, 7, 3);
    }
  }
  box((int)brPX, BR_PY, BR_PW, 2);
  if (phase != PH_DEAD) box((int)brX, (int)brY, 2, 2);

  font(FONT_SMALL);
  snprintf(buf, sizeof(buf), "%d", brScore);
  txt(1, 5, buf);
  for (int i = 0; i < brLives; i++) pixel(69 - i * 3, 2);
  if (phase == PH_READY || brStuck) {
    if (blink(400)) txtBoxC(26, phase == PH_READY ? "HOLD = RIGHT" : "TAP = GO");
  }
  present();
}
