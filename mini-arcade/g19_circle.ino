// =====================================================================
// CIRCLE RUNNER
// Ein Punkt läuft auf einem Ring (im oder gegen den Uhrzeigersinn).
// Tippen = Laufrichtung umdrehen. Blöcke fliegen von allen Seiten durchs
// Bild: sie dürfen den Punkt nicht treffen. Der Punkt wird mit der Zeit
// schneller. Münzen auf dem Ring geben Extra-Punkte.
// =====================================================================

const int CI_CX = 36;
const int CI_CY = 20;
const int CI_R = 15;
const int CI_N = 8;

CiBlk ciB[CI_N];
float ciAng = 0, ciTime = 0, ciSpawn = 1.0f;
float ciCoinAng = 0, ciCoinLeft = 0, ciCoinWait = 3.0f;
int ciDir = 1, ciCoins = 0;
bool ciCoinOn = false, ciNewBest = false;

int ciScore() { return (int)ciTime + ciCoins * 3; }
float ciOmega() { return fminf(1.5f + ciTime * 0.012f, 2.8f); }       // Drehtempo (rad/s)
float ciSpeed() { return fminf(28.0f + ciTime * 0.4f, 58.0f); }       // Tempo der Blöcke (px/s)
float ciInterval() { return fmaxf(0.8f, 1.6f - ciTime * 0.01f); }     // Zeit zwischen Blöcken
float ciDotX() { return CI_CX + cosf(ciAng) * CI_R; }
float ciDotY() { return CI_CY + sinf(ciAng) * CI_R; }

void ciStart() {
  for (int i = 0; i < CI_N; i++) ciB[i].on = false;
  ciAng = -1.5708f;
  ciDir = 1;
  ciTime = 0;
  ciSpawn = 1.0f;
  ciCoins = 0;
  ciCoinOn = false;
  ciCoinWait = 3.0f;
  ciNewBest = false;
  setPhase(PH_READY);
}

void ciSpawnBlock() {
  for (int i = 0; i < CI_N; i++) {
    if (ciB[i].on) continue;
    int side = (int)random(0, 4);
    float v = ciSpeed();
    int len = 8 + (int)random(0, 5) + (ciTime > 30 ? (int)random(0, 4) : 0);
    int th = 4 + (int)random(0, 3);
    CiBlk& b = ciB[i];
    b.on = true;
    if (side == 0) {                 // von links nach rechts
      b.w = len; b.h = th; b.x = -len; b.y = (float)random(2, 38 - th); b.vx = v; b.vy = 0;
    } else if (side == 1) {          // von rechts nach links
      b.w = len; b.h = th; b.x = W; b.y = (float)random(2, 38 - th); b.vx = -v; b.vy = 0;
    } else if (side == 2) {          // von oben nach unten
      b.w = th; b.h = len; b.x = (float)random(17, 56 - th); b.y = -len; b.vx = 0; b.vy = v;
    } else {                         // von unten nach oben
      b.w = th; b.h = len; b.x = (float)random(17, 56 - th); b.y = H; b.vx = 0; b.vy = -v;
    }
    return;
  }
}

void ciDie() {
  ciNewBest = ciScore() > bestCircle;
  if (ciNewBest) {
    bestCircle = ciScore();
    prefs.putInt("ciR", bestCircle);
  }
  partsSpawn(ciDotX(), ciDotY());
  screenFlash(120);
  blockButton(1000);
  setPhase(PH_DEAD);
}

void ciUpdate(float dt) {
  if (phase == PH_DEAD) {
    partsUpdate(dt);
    if (phaseMs() > 800) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      ciStart();
    }
    return;
  }
  if (phase == PH_READY) {
    if (btn.pressed) setPhase(PH_PLAY);
    return;
  }

  ciTime += dt;
  if (btn.pressed) ciDir = -ciDir;
  ciAng += ciDir * ciOmega() * dt;

  ciSpawn -= dt;
  if (ciSpawn <= 0) {
    ciSpawnBlock();
    ciSpawn = ciInterval() * (0.8f + random(0, 41) / 100.0f);
  }

  float px = ciDotX(), py = ciDotY();
  for (int i = 0; i < CI_N; i++) {
    CiBlk& b = ciB[i];
    if (!b.on) continue;
    b.x += b.vx * dt;
    b.y += b.vy * dt;
    if (b.x < -30 || b.x > 100 || b.y < -30 || b.y > 70) {
      b.on = false;
      continue;
    }
    if (px + 1.5f > b.x && px - 1.5f < b.x + b.w && py + 1.5f > b.y && py - 1.5f < b.y + b.h) {
      ciDie();
      return;
    }
  }

  if (!ciCoinOn) {
    ciCoinWait -= dt;
    if (ciCoinWait <= 0) {
      ciCoinOn = true;
      ciCoinLeft = 5.0f;
      ciCoinAng = ciAng + (random(0, 2) ? 1.0f : -1.0f) * (1.2f + random(0, 200) / 100.0f);
    }
  } else {
    ciCoinLeft -= dt;
    float cx = CI_CX + cosf(ciCoinAng) * CI_R, cy = CI_CY + sinf(ciCoinAng) * CI_R;
    if (fabsf(px - cx) < 4.0f && fabsf(py - cy) < 4.0f) {
      ciCoins++;
      ciCoinOn = false;
      ciCoinWait = 2.0f + random(0, 300) / 100.0f;
      screenFlash(40);
    } else if (ciCoinLeft <= 0) {
      ciCoinOn = false;
      ciCoinWait = 2.0f;
    }
  }
}

void ciDrawRing() {
  circle(CI_CX, CI_CY, CI_R);
}

void ciDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("SCORE %d"), ciScore());
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestCircle);
    int s = ciScore();
    int medal = s >= 100 ? 3 : (s >= 60 ? 2 : (s >= 30 ? 1 : 0));
    drawOverScreen("CRASH!", buf, b2, ciNewBest, medal);
    return;
  }

  display.clearBuffer();
  ciDrawRing();

  if (ciCoinOn && (ciCoinLeft > 1.5f || blink(100))) {
    int cx = CI_CX + (int)lroundf(cosf(ciCoinAng) * CI_R);
    int cy = CI_CY + (int)lroundf(sinf(ciCoinAng) * CI_R);
    disc(cx, cy, 2);
    color(0);
    pixel(cx, cy);
    color(1);
  }

  for (int i = 0; i < CI_N; i++) {
    if (ciB[i].on) box((int)ciB[i].x, (int)ciB[i].y, ciB[i].w, ciB[i].h);
  }

  if (phase != PH_DEAD) {
    int px = (int)lroundf(ciDotX()), py = (int)lroundf(ciDotY());
    for (int k = 1; k <= 3; k++) {
      float a = ciAng - ciDir * k * 0.13f;
      pixel(CI_CX + (int)lroundf(cosf(a) * CI_R), CI_CY + (int)lroundf(sinf(a) * CI_R));
    }
    disc(px, py, 2);
    color(0);
    pixel(px, py);
    color(1);
  } else {
    partsDraw();
  }

  if (phase == PH_READY) {
    font(FONT_SMALL);
    txtBoxC(17, "TAP = TURN");
    txtBoxC(25, "DODGE!");
  } else {
    font(FONT_BIG);
    snprintf(buf, sizeof(buf), "%d", ciScore());
    txtBoxC(24, buf);
  }
  present();
}
