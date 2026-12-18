// =====================================================================
// PINBALL (hochkant)
// Knopf halten = beide Flipper schlagen nach oben, loslassen = sie fallen.
// Drei Bumper geben 10 Punkte. Fällt die Kugel unten durch, ist sie weg.
// 3 Kugeln. Die Physik wurde mit einer Simulation geprüft.
// =====================================================================

const float PB_G = 170.0f;
const float PB_R = 2.0f;              // Kugelradius
const float PB_MAXV = 170.0f;
const int   PB_NS = 7;
const int8_t PB_SEG[PB_NS][4] = {     // feste Wände: oben links, oben, oben rechts, links, rechts, Leitbahnen
  {1, 12, 12, 1}, {12, 1, 27, 1}, {27, 1, 38, 12}, {1, 12, 1, 50}, {38, 12, 38, 50}, {1, 50, 9, 62}, {38, 50, 31, 62}
};
const float PB_BX[3] = {13, 27, 20};  // Bumper
const float PB_BY[3] = {22, 22, 34};
const float PB_BR = 4.5f;
const float PB_PIVX[2] = {9, 31};     // Drehpunkte der Flipper
const float PB_PIVY = 62;
const float PB_FL = 9.0f;             // Flipper-Länge
const float PB_REST = 0.45f;          // Ruhewinkel (rad, nach unten)
const float PB_ACT = -0.45f;          // Winkel beim Schlagen (nach oben)
const float PB_FSPD = 14.0f;          // Flipper-Tempo (rad/s)

float pbX = 20, pbY = 8, pbVX = 0, pbVY = 0;
float pbAng[2] = {PB_REST, PB_REST}, pbOm[2] = {0, 0};
float pbStall = 0;
uint32_t pbBumpAt[3] = {0, 0, 0};
int pbScore = 0, pbBalls = 3;
bool pbNewBest = false;

void pbServe() {
  pbX = 14.0f + random(0, 13);
  pbY = 8;
  pbVX = (float)((int)random(-15, 16));
  pbVY = 0;
  pbStall = 0;
}

void pbStart() {
  pbScore = 0;
  pbBalls = 3;
  pbNewBest = false;
  pbAng[0] = pbAng[1] = PB_REST;
  pbOm[0] = pbOm[1] = 0;
  pbServe();
  setPhase(PH_READY);
}

// Kugel gegen eine Strecke. om != 0: bewegte Strecke (Flipper), dreht sich um (px, py), sgn = +1 links, -1 rechts
void pbSeg(float x1, float y1, float x2, float y2, float rest, float px, float py, float om, float sgn) {
  float sx = x2 - x1, sy = y2 - y1;
  float l2 = sx * sx + sy * sy;
  float t = clampf(((pbX - x1) * sx + (pbY - y1) * sy) / l2, 0.0f, 1.0f);
  float cx = x1 + sx * t, cy = y1 + sy * t;
  float dx = pbX - cx, dy = pbY - cy;
  float d = sqrtf(dx * dx + dy * dy);
  if (d >= PB_R) return;
  float nx, ny;
  if (d < 0.0001f) {
    nx = 0;
    ny = -1;
  } else {
    nx = dx / d;
    ny = dy / d;
  }
  pbX = cx + nx * PB_R;
  pbY = cy + ny * PB_R;
  float ux = 0, uy = 0;
  if (om != 0) {
    ux = -sgn * (cy - py) * om;
    uy = sgn * (cx - px) * om;
  }
  float rvx = pbVX - ux, rvy = pbVY - uy;
  float vn = rvx * nx + rvy * ny;
  if (vn < 0) {
    rvx -= (1.0f + rest) * vn * nx;
    rvy -= (1.0f + rest) * vn * ny;
  }
  pbVX = rvx + ux;
  pbVY = rvy + uy;
}

void pbLose() {
  pbBalls--;
  if (pbBalls <= 0) {
    pbNewBest = pbScore > bestPinball;
    if (pbNewBest) {
      bestPinball = pbScore;
      prefs.putInt("pbS", bestPinball);
    }
    screenFlash(120);
    blockButton(1000);
    setPhase(PH_DEAD);
  } else {
    screenFlash(60);
    pbServe();
  }
}

void pbUpdate(float dt) {
  if (phase == PH_DEAD) {
    if (phaseMs() > 800) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      pbStart();
    }
    return;
  }
  if (phase == PH_READY) {
    if (btn.pressed) setPhase(PH_PLAY);
    return;
  }

  bool press = held();
  for (int i = 0; i < 2; i++) {
    float tgt = press ? PB_ACT : PB_REST;
    float old = pbAng[i];
    float stp = PB_FSPD * dt;
    pbAng[i] = old + clampf(tgt - old, -stp, stp);
    pbOm[i] = (pbAng[i] - old) / dt;
  }

  const int SUB = 4;
  float sd = dt / SUB;
  for (int s = 0; s < SUB; s++) {
    pbVY += PB_G * sd;
    pbX += pbVX * sd;
    pbY += pbVY * sd;
    float sp = sqrtf(pbVX * pbVX + pbVY * pbVY);
    if (sp > PB_MAXV) {
      pbVX *= PB_MAXV / sp;
      pbVY *= PB_MAXV / sp;
    }
    for (int k = 0; k < PB_NS; k++) pbSeg(PB_SEG[k][0], PB_SEG[k][1], PB_SEG[k][2], PB_SEG[k][3], 0.55f, 0, 0, 0, 0);
    for (int b = 0; b < 3; b++) {
      float dx = pbX - PB_BX[b], dy = pbY - PB_BY[b];
      float d = sqrtf(dx * dx + dy * dy);
      if (d < PB_R + PB_BR && d > 0.0001f) {
        float nx = dx / d, ny = dy / d;
        pbX = PB_BX[b] + nx * (PB_R + PB_BR);
        pbY = PB_BY[b] + ny * (PB_R + PB_BR);
        float vn = pbVX * nx + pbVY * ny;
        if (vn < 0) {
          pbVX -= 2.0f * vn * nx;
          pbVY -= 2.0f * vn * ny;
        }
        float v = sqrtf(pbVX * pbVX + pbVY * pbVY);
        if (v < 90.0f) {
          pbVX *= 90.0f / fmaxf(v, 1.0f);
          pbVY *= 90.0f / fmaxf(v, 1.0f);
        }
        if (millis() - pbBumpAt[b] > 120) pbScore += 10;
        pbBumpAt[b] = millis();
      }
    }
    for (int i = 0; i < 2; i++) {
      float sg = i == 0 ? 1.0f : -1.0f;
      float x2 = PB_PIVX[i] + sg * cosf(pbAng[i]) * PB_FL;
      float y2 = PB_PIVY + sinf(pbAng[i]) * PB_FL;
      pbSeg(PB_PIVX[i], PB_PIVY, x2, y2, 0.35f, PB_PIVX[i], PB_PIVY, pbOm[i], sg);
    }
  }

  // Kugel bleibt irgendwo liegen: kleiner Stoß
  if (sqrtf(pbVX * pbVX + pbVY * pbVY) < 8.0f && pbY < 60) {
    pbStall += dt;
    if (pbStall > 2.5f) {
      pbVX += (random(0, 2) ? 1 : -1) * 30.0f;
      pbVY -= 30.0f;
      pbStall = 0;
    }
  } else {
    pbStall = 0;
  }

  if (pbY > 74.0f || pbX < -1.0f || pbX > 41.0f || pbY < -3.0f) pbLose();
}

void pbDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    drawOverPortrait("GAME", "OVER", pbScore, NULL, bestPinball, pbNewBest);
    return;
  }

  display.clearBuffer();
  for (int k = 0; k < PB_NS; k++) line(PB_SEG[k][0], PB_SEG[k][1], PB_SEG[k][2], PB_SEG[k][3]);
  for (int b = 0; b < 3; b++) {
    circle((int)PB_BX[b], (int)PB_BY[b], 4);
    if (millis() - pbBumpAt[b] < 120) disc((int)PB_BX[b], (int)PB_BY[b], 3);
    else pixel((int)PB_BX[b], (int)PB_BY[b]);
  }
  for (int i = 0; i < 2; i++) {
    float sg = i == 0 ? 1.0f : -1.0f;
    int x1 = (int)lroundf(PB_PIVX[i]), y1 = (int)lroundf(PB_PIVY);
    int x2 = (int)lroundf(PB_PIVX[i] + sg * cosf(pbAng[i]) * PB_FL);
    int y2 = (int)lroundf(PB_PIVY + sinf(pbAng[i]) * PB_FL);
    line(x1, y1, x2, y2);
    line(x1, y1 + 1, x2, y2 + 1);
  }

  font(FONT_SMALL);
  snprintf(buf, sizeof(buf), "%d", pbScore);
  txt(15, 9, buf);
  snprintf(buf, sizeof(buf), tr("BALL %d"), pbBalls);
  txt(1, 71, buf);

  if (phase != PH_DEAD) disc((int)lroundf(pbX), (int)lroundf(pbY), 2);
  if (phase == PH_READY) {
    txtBoxC(40, "HOLD=FLIP");
    txtBoxC(48, "TAP=START");
  }
  present();
}
