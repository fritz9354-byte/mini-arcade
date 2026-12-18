// =====================================================================
// ROOFTOP RUN (Dach-Lauf-Spiel)
// Über Dächer rennen. Tippen = Sprung, Halten = weiter springen.
// Kisten auf den Dächern bremsen dich.
// =====================================================================

const int   CB_X         = 12;
const int   CB_W         = 4;        // Breite des Läufers (Kollision)
const float CB_GRAVITY   = 230.0f;
const float CB_HOLD_GRAV = 90.0f;    // weniger Schwerkraft, solange man hält
const float CB_HOLD_TIME = 0.22f;
const float CB_JUMP      = -72.0f;
const float CB_BUFFER    = 0.12f;    // Druck kurz vor der Landung zählt
const float CB_COYOTE    = 0.08f;    // kurz nach der Kante darf man noch springen
const float CB_SPEED_MIN = 40.0f;
const float CB_SPEED_MAX = 76.0f;
const float CB_ACCEL     = 2.2f;
const int   CB_BLD       = 4;

CbBuilding cbB[CB_BLD];
float cbY = 26, cbV = 0, cbDist = 0, cbSpeed = CB_SPEED_MIN;
float cbJumpTime = 1, cbBuffer = 0, cbCoyote = 0, cbGenX = 0, cbPartT = 0;
int cbLastRoof = 26, cbScore = 0;
bool cbAir = false, cbNewBest = false;

void cbGen(int i, bool first) {
  CbBuilding& b = cbB[i];
  int gap = 0;
  int roof = 26;
  if (!first) {
    // Lücken wachsen mit dem Tempo, bleiben aber immer schaffbar
    int maxGap = clampi((int)(cbSpeed * 0.46f), 12, 34);
    gap = (int)random(8, maxGap + 1);
    roof = cbLastRoof + (int)random(-8, 11);
    if (gap > 22 && roof < cbLastRoof) roof = cbLastRoof;   // weite Lücke: nicht höher
    roof = clampi(roof, 18, 34);
  }
  b.x = cbGenX + gap;
  // Bei hohem Tempo längere Dächer, sonst fliegt man über sie hinweg
  int minW = 36 + (int)(cbSpeed * 0.35f);
  b.w = first ? 110 : (int)random(minW, minW + 75);
  b.roof = roof;
  // Kisten nie kurz vor der Kante: ein Hüpfer darüber darf nicht in die Lücke führen
  b.crate = (!first && b.w > 76 && random(100) < 55) ? (int)random(16, b.w - 58) : -1;
  b.crateHit = false;
  cbGenX = b.x + b.w;
  cbLastRoof = roof;
}

void cbStart() {
  cbSpeed = CB_SPEED_MIN;
  cbGenX = -10;
  cbGen(0, true);
  for (int i = 1; i < CB_BLD; i++) cbGen(i, false);
  cbY = cbB[0].roof;
  cbV = 0;
  cbDist = 0;
  cbAir = false;
  cbJumpTime = 1;
  cbBuffer = 0;
  cbCoyote = 0;
  cbPartT = 0;
  cbScore = 0;
  cbNewBest = false;
  setPhase(PH_READY);
}

// Dachhöhe unter dem Läufer, -1 = Lücke
int cbRoofAt(float rx) {
  for (int i = 0; i < CB_BLD; i++) {
    if (rx + CB_W > cbB[i].x && rx < cbB[i].x + cbB[i].w) return cbB[i].roof;
  }
  return -1;
}

void cbJump() {
  cbV = CB_JUMP;
  cbAir = true;
  cbJumpTime = 0;
  cbBuffer = 0;
  cbCoyote = 0;
}

void cbDie(bool crash) {
  cbScore = (int)(cbDist / 8);
  cbNewBest = cbScore > bestCana;
  if (cbNewBest) {
    bestCana = cbScore;
    prefs.putInt("cana", bestCana);
  }
  if (crash) {
    cbV = 0;
    partsSpawn(CB_X + 2, cbY - 4);
    cbPartT = 1.0f;
  }
  screenFlash(120);
  blockButton(1000);
  setPhase(PH_DEAD);
}

void cbUpdate(float dt) {
  if (cbPartT > 0) {
    cbPartT -= dt;
    partsUpdate(dt);
  }
  if (phase == PH_READY) {
    if (btn.pressed) setPhase(PH_PLAY);
    return;
  }
  if (phase == PH_DEAD) {
    cbV = fminf(cbV + CB_GRAVITY * dt, 160.0f);
    cbY += cbV * dt;
    if (phaseMs() > 900) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      cbStart();
    }
    return;
  }

  // PH_PLAY
  cbSpeed = fminf(cbSpeed + CB_ACCEL * dt, CB_SPEED_MAX);
  float move = cbSpeed * dt;
  cbDist += move;
  for (int i = 0; i < PART_COUNT; i++) parts[i].x -= move;
  float rx = cbDist + CB_X;

  if (btn.pressed) {
    if (!cbAir || cbCoyote > 0) cbJump();
    else cbBuffer = CB_BUFFER;
  }
  if (cbBuffer > 0) cbBuffer -= dt;

  int roof = cbRoofAt(rx);
  if (!cbAir) {
    if (roof < 0) {
      cbAir = true;
      cbV = 0;
      cbJumpTime = 1;
      cbCoyote = CB_COYOTE;
    }
  } else {
    if (cbCoyote > 0) cbCoyote -= dt;
    cbJumpTime += dt;
    bool boost = held() && cbV < 0 && cbJumpTime < CB_HOLD_TIME;
    cbV = fminf(cbV + (boost ? CB_HOLD_GRAV : CB_GRAVITY) * dt, 160.0f);
    cbY += cbV * dt;
    if (roof >= 0) {
      if (cbV >= 0 && cbY >= roof && cbY <= roof + 3) {
        cbY = roof;
        cbV = 0;
        cbAir = false;
        if (cbBuffer > 0) cbJump();
      } else if (cbY > roof + 3) {
        cbDie(true);   // gegen die Hauswand
        return;
      }
    }
  }

  for (int i = 0; i < CB_BLD; i++) {
    CbBuilding& b = cbB[i];
    if (b.crate < 0 || b.crateHit) continue;
    float cx = b.x + b.crate;
    if (rectHit((int)rx, (int)cbY - 8, CB_W, 8, (int)cx, b.roof - 4, 4, 4)) {
      b.crateHit = true;
      cbSpeed = fmaxf(CB_SPEED_MIN * 0.85f, cbSpeed * 0.8f);
      partsSpawn(cx - cbDist + 2, b.roof - 2);
      cbPartT = 0.8f;
    }
  }

  for (int i = 0; i < CB_BLD; i++) {
    if (cbB[i].x + cbB[i].w < cbDist - 8) cbGen(i, false);
  }

  if (cbY > H + 8) cbDie(false);
}

void cbDrawRunner(int x, int y) {
  // y = Füße
  box(x + 2, y - 9, 2, 2);
  line(x + 3, y - 7, x + 2, y - 4);
  if (cbAir || phase == PH_DEAD) {
    line(x + 3, y - 6, x + 5, y - 8);
    line(x + 3, y - 6, x, y - 7);
    line(x + 2, y - 4, x + 4, y - 3);
    pixel(x + 4, y - 2);
    line(x + 2, y - 4, x, y - 2);
    return;
  }
  if (phase == PH_READY) {
    line(x + 3, y - 6, x + 2, y - 4);
    line(x + 2, y - 4, x + 1, y - 1);
    line(x + 2, y - 4, x + 3, y - 1);
    return;
  }
  int k = ((int)(cbDist / 5)) % 2;
  if (k == 0) {
    line(x + 3, y - 6, x + 5, y - 5);
    line(x + 3, y - 6, x + 1, y - 5);
    line(x + 2, y - 4, x + 4, y - 1);
    line(x + 2, y - 4, x, y - 1);
  } else {
    line(x + 3, y - 6, x + 4, y - 4);
    line(x + 2, y - 4, x + 2, y - 1);
    line(x + 2, y - 4, x + 4, y - 2);
  }
}

void cbDrawBuilding(const CbBuilding& b) {
  int sx = (int)(b.x - cbDist);
  if (sx > W || sx + b.w < 0) return;
  int h = H - b.roof;
  color(0);
  box(sx, b.roof, b.w, h);
  color(1);
  hline(sx, b.roof, b.w);
  vline(sx, b.roof, h);
  vline(sx + b.w - 1, b.roof, h);
  for (int y = b.roof + 4; y < H; y += 4) {
    for (int x = 3; x < b.w - 3; x += 4) pixel(sx + x, y);
  }
  if (b.w > 70) {
    int ax = sx + b.w - 12;
    vline(ax, b.roof - 4, 4);
    hline(ax - 1, b.roof - 4, 3);
  }
  if (b.crate >= 0 && !b.crateHit) {
    int cx = sx + b.crate;
    frame(cx, b.roof - 4, 4, 4);
    pixel(cx + 1, b.roof - 3);
    pixel(cx + 2, b.roof - 2);
  }
}

void cbDrawSkyline() {
  int off = (int)(cbDist * 0.25f);
  int first = off / 16;
  for (int k = first; k < first + 6; k++) {
    int sx = k * 16 - off;
    int top = 10 + (int)((k * 37u) % 13);
    for (int x = sx; x < sx + 13; x += 3) pixel(x, top);
    for (int y = top + 3; y < H; y += 3) {
      pixel(sx, y);
      pixel(sx + 12, y);
    }
  }
  circle(7, 6, 3);
}

void cbDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("DIST %dm"), cbScore);
    snprintf(b2, sizeof(b2), tr("BEST %dm"), bestCana);
    int medal = cbScore >= 1000 ? 3 : (cbScore >= 600 ? 2 : (cbScore >= 300 ? 1 : 0));
    drawOverScreen("GAME OVER", buf, b2, cbNewBest, medal);
    return;
  }

  display.clearBuffer();
  cbDrawSkyline();
  for (int i = 0; i < CB_BLD; i++) cbDrawBuilding(cbB[i]);
  cbDrawRunner(CB_X, (int)(cbY + 0.5f));
  if (cbPartT > 0) partsDraw();

  font(FONT_SMALL);
  if (phase == PH_READY) {
    snprintf(buf, sizeof(buf), tr("BEST %dm"), bestCana);
    txtBoxC(7, buf);
    if (blink(500)) {
      txtBoxC(14, "TAP = JUMP");
      txtBoxC(21, "HOLD = FAR");
    }
  } else {
    snprintf(buf, sizeof(buf), "%dm", (int)(cbDist / 8));
    txtBoxR(6, buf);
  }
  present();
}
