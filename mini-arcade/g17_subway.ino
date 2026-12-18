// =====================================================================
// TRAIN RUN (2 Schienen)
// Du rennst auf einer von zwei Schienen. Tippen = Schiene wechseln.
// Züge und Sperren kommen entgegen. Münzen geben Extra-Punkte.
// =====================================================================

const int SB_FLOOR[2] = {16, 34};     // Boden-Höhe der oberen und unteren Schiene
const int SB_RX = 14;                 // Läufer-Position (x)
const int SB_N = 12;

SbObs sbO[SB_N];
int sbLane = 1;                       // 0 oben, 1 unten
float sbY = 34, sbScroll = 0, sbDist = 0, sbNeed = 50, sbMeters = 0;
int sbCoins = 0;
bool sbNewBest = false;

int sbScore() { return (int)sbMeters + sbCoins * 3; }

void sbStart() {
  for (int i = 0; i < SB_N; i++) sbO[i].on = false;
  sbLane = 1;
  sbY = SB_FLOOR[1];
  sbScroll = 0;
  sbDist = 0;
  sbNeed = 50;
  sbMeters = 0;
  sbCoins = 0;
  sbNewBest = false;
  setPhase(PH_READY);
}

void sbAdd(int lane, int type, int w, float x) {
  for (int i = 0; i < SB_N; i++) {
    if (sbO[i].on) continue;
    sbO[i].on = true;
    sbO[i].lane = lane;
    sbO[i].type = type;
    sbO[i].w = w;
    sbO[i].x = x;
    return;
  }
}

void sbDie() {
  sbNewBest = sbScore() > bestSubway;
  if (sbNewBest) {
    bestSubway = sbScore();
    prefs.putInt("sbS", bestSubway);
  }
  partsSpawn(SB_RX + 2, sbY - 4);
  screenFlash(120);
  blockButton(1000);
  setPhase(PH_DEAD);
}

float sbSpeed() { return 38.0f + fminf(sbMeters * 0.5f, 40.0f); }

void sbSpawn(float spd) {
  int lane = (int)random(0, 2);
  bool train = random(0, 100) < 55;
  int w = train ? 14 + (int)random(0, 17) : 5;
  sbAdd(lane, train ? 0 : 1, w, W + 2);
  if (random(0, 100) < 50) sbAdd(1 - lane, 2, 3, W + 2 + w / 2);
  // Abstand bis zum nächsten Hindernis: genug Zeit zum Wechseln
  sbNeed = w + 16.0f + spd * 0.4f + (float)random(0, 20);
}

void sbUpdate(float dt) {
  if (phase == PH_DEAD) {
    partsUpdate(dt);
    if (phaseMs() > 800) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      sbStart();
    }
    return;
  }
  if (phase == PH_READY) {
    if (btn.pressed) setPhase(PH_PLAY);
    return;
  }

  float spd = sbSpeed();
  sbScroll += spd * dt;
  sbMeters += spd * dt / 10.0f;
  if (btn.pressed) sbLane = 1 - sbLane;
  sbY += (SB_FLOOR[sbLane] - sbY) * fminf(1.0f, dt * 18.0f);

  sbDist += spd * dt;
  if (sbDist >= sbNeed) {
    sbDist = 0;
    sbSpawn(spd);
  }

  for (int i = 0; i < SB_N; i++) {
    if (!sbO[i].on) continue;
    sbO[i].x -= spd * dt;
    if (sbO[i].x + sbO[i].w < -2) {
      sbO[i].on = false;
      continue;
    }
    if (sbO[i].lane != sbLane) continue;
    if (sbO[i].x < SB_RX + 4 && sbO[i].x + sbO[i].w > SB_RX) {
      if (sbO[i].type == 2) {
        sbO[i].on = false;
        sbCoins++;
      } else {
        sbDie();
        return;
      }
    }
  }
}

void sbDrawRunner(int x, int feet, int step) {
  int y = feet - 8;
  box(x + 1, y, 3, 3);
  vline(x + 2, y + 3, 3);
  pixel(x + 1, y + 3);
  pixel(x + 3, y + 4);
  if (step) {
    line(x + 2, y + 6, x, y + 8);
    line(x + 2, y + 6, x + 4, y + 7);
  } else {
    line(x + 2, y + 6, x + 4, y + 8);
    line(x + 2, y + 6, x + 1, y + 7);
  }
}

void sbDrawTrain(int x, int floorY, int w) {
  box(x, floorY - 10, w, 10);
  color(0);
  for (int wx = x + 3; wx + 3 < x + w; wx += 6) box(wx, floorY - 8, 3, 3);
  hline(x, floorY - 3, w);
  color(1);
}

void sbDrawBarrier(int x, int floorY) {
  box(x, floorY - 6, 5, 6);
  color(0);
  line(x, floorY - 1, x + 4, floorY - 5);
  color(1);
}

void sbDrawRails(float scroll) {
  int s = ((int)scroll) % 8;
  for (int lane = 0; lane < 2; lane++) {
    int y = SB_FLOOR[lane];
    hline(0, y + 1, W);
    for (int x = -s; x < W; x += 8) {
      pixel(x + 2, y + 3);
      pixel(x + 3, y + 3);
    }
  }
}

void sbDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("SCORE %d"), sbScore());
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestSubway);
    int s = sbScore();
    int medal = s >= 300 ? 3 : (s >= 150 ? 2 : (s >= 60 ? 1 : 0));
    drawOverScreen("CRASH!", buf, b2, sbNewBest, medal);
    return;
  }

  display.clearBuffer();
  sbDrawRails(sbScroll);

  for (int i = 0; i < SB_N; i++) {
    if (!sbO[i].on) continue;
    int fy = SB_FLOOR[sbO[i].lane];
    int x = (int)sbO[i].x;
    if (sbO[i].type == 0) sbDrawTrain(x, fy, sbO[i].w);
    else if (sbO[i].type == 1) sbDrawBarrier(x, fy);
    else circle(x + 1, fy - 6, 2);
  }

  if (phase != PH_DEAD) sbDrawRunner(SB_RX, (int)lroundf(sbY), (int)(sbScroll / 5.0f) % 2);
  else partsDraw();

  if (phase == PH_READY) {
    font(FONT_SMALL);
    txtBoxC(9, "TAP = SWITCH");
    if (blink(400)) txtBoxC(25, "TAP = START");
  } else {
    font(FONT_SMALL);
    snprintf(buf, sizeof(buf), "%d", sbScore());
    txtBoxR(6, buf);
  }
  present();
}
