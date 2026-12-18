// =====================================================================
// STACK (hochkant)
// Tippen = Block absetzen. Was übersteht, fällt ab.
// 3x perfekt hintereinander = Block wird wieder breiter.
// =====================================================================

const int   ST_BH     = 4;        // Blockhöhe inkl. 1 Pixel Fuge
const int   ST_BASE_W = 24;
const int   ST_FLOOR  = 64;       // Oberkante des Sockels
const int   ST_RING   = 24;
const float ST_FALL_G = 160.0f;

StBlock stB[ST_RING];
int stLevel = 0, stCombo = 0, stMW = ST_BASE_W, stDW = 0;
float stMX = 0, stMV = 0, stCam = 0, stPerfT = 0;
float stDX = 0, stDY = 0, stDV = 0;
bool stDOn = false, stNewBest = false;

int stLevelY(int lv) { return ST_FLOOR - (lv + 1) * ST_BH; }

void stSpawn() {
  float sp = fminf(24.0f + stLevel * 1.1f, 62.0f);
  if (stLevel % 2 == 0) {
    stMX = -stMW / 2;
    stMV = sp;
  } else {
    stMX = scrW - stMW / 2;
    stMV = -sp;
  }
}

void stStart() {
  stLevel = 0;
  stCombo = 0;
  stMW = ST_BASE_W;
  stB[0].x = (40 - ST_BASE_W) / 2;
  stB[0].w = ST_BASE_W;
  stCam = 0;
  stPerfT = 0;
  stDOn = false;
  stNewBest = false;
  stSpawn();
  setPhase(PH_READY);
}

void stDebris(int x, int w) {
  stDX = x;
  stDW = w;
  stDY = stLevelY(stLevel + 1);
  stDV = 0;
  stDOn = true;
}

void stPlace() {
  StBlock top = stB[stLevel % ST_RING];
  int mx = (int)lroundf(stMX);
  int nx, nw;
  if (abs(mx - top.x) <= 1) {
    nx = top.x;
    nw = stMW;
    stCombo++;
    if (stCombo >= 3 && nw < ST_BASE_W) {
      nx -= 1;
      nw += 2;
    }
    stPerfT = 0.35f;
  } else {
    stCombo = 0;
    int l = mx > top.x ? mx : top.x;
    int r = (mx + stMW) < (top.x + top.w) ? (mx + stMW) : (top.x + top.w);
    if (r - l <= 0) {
      // ganz daneben
      stDebris(mx, stMW);
      stNewBest = stLevel > bestStack;
      if (stNewBest) {
        bestStack = stLevel;
        prefs.putInt("stack", bestStack);
      }
      screenFlash(120);
      blockButton(1000);
      setPhase(PH_DEAD);
      return;
    }
    if (mx < top.x) stDebris(mx, top.x - mx);
    else stDebris(top.x + top.w, mx + stMW - (top.x + top.w));
    nx = l;
    nw = r - l;
  }
  stLevel++;
  stB[stLevel % ST_RING].x = nx;
  stB[stLevel % ST_RING].w = nw;
  stMW = nw;
  stSpawn();
}

void stUpdate(float dt) {
  if (stDOn) {
    stDV += ST_FALL_G * dt;
    stDY += stDV * dt;
    if (stDY + stCam > scrH + 4) stDOn = false;
  }
  if (stPerfT > 0) stPerfT -= dt;
  float target = fmaxf(0.0f, (float)((stLevel + 2) * ST_BH - 34));
  stCam += (target - stCam) * fminf(1.0f, dt * 6.0f);

  if (phase == PH_READY) {
    if (btn.pressed) setPhase(PH_PLAY);
    return;
  }
  if (phase == PH_DEAD) {
    if (phaseMs() > 1000) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      stStart();
    }
    return;
  }

  // PH_PLAY
  stMX += stMV * dt;
  float lo = -stMW / 2;
  float hi = scrW - stMW / 2;
  if (stMX < lo) { stMX = lo; stMV = -stMV; }
  if (stMX > hi) { stMX = hi; stMV = -stMV; }
  if (btn.pressed) stPlace();
}

void stDraw() {
  char buf[12];
  if (phase == PH_OVER) {
    drawOverPortrait("GAME", "OVER", stLevel, NULL, bestStack, stNewBest);
    return;
  }

  display.clearBuffer();
  int cam = (int)(stCam + 0.5f);

  // Sockel
  int fy = ST_FLOOR + cam;
  if (fy < scrH) {
    hline(0, fy, scrW);
    for (int y = fy + 2; y < scrH; y++) {
      for (int x = (y % 4); x < scrW; x += 4) pixel(x, y);
    }
  }

  int lowest = stLevel - ST_RING + 1;
  if (lowest < 0) lowest = 0;
  for (int lv = lowest; lv <= stLevel; lv++) {
    int y = stLevelY(lv) + cam;
    if (y > scrH || y < -4) continue;
    const StBlock& b = stB[lv % ST_RING];
    box(b.x, y, b.w, ST_BH - 1);
  }

  if (stPerfT > 0) {
    const StBlock& b = stB[stLevel % ST_RING];
    int e = 1 + (int)((0.35f - stPerfT) * 10);
    frame(b.x - e, stLevelY(stLevel) + cam - e, b.w + 2 * e, ST_BH - 1 + 2 * e);
  }

  if (phase == PH_PLAY) {
    box((int)lroundf(stMX), stLevelY(stLevel + 1) + cam, stMW, ST_BH - 1);
  }
  if (stDOn) box((int)stDX, (int)(stDY + cam), stDW, ST_BH - 1);

  if (phase == PH_READY) {
    font(FONT_BIG);
    txtC(12, "STACK");
    font(FONT_SMALL);
    snprintf(buf, sizeof(buf), tr("BEST %d"), bestStack);
    txtC(22, buf);
    if (blink(500)) txtC(34, "TAP");
  } else {
    font(FONT_BIG);
    snprintf(buf, sizeof(buf), "%d", stLevel);
    txtBoxC(10, buf);
    if (stPerfT > 0 && stCombo >= 2) {
      font(FONT_SMALL);
      snprintf(buf, sizeof(buf), tr("PERFECT x%d"), stCombo);
      txtBoxC(18, buf);
    }
  }
  present();
}
