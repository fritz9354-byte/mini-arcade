// =====================================================================
// ROPE SWING
// Halten = einhaken, Loslassen = loslassen
// =====================================================================

const float HK_GRAVITY = 70.0f;
const float HK_RANGE   = 44.0f;
const float HK_REEL    = 40.0f;     // so schnell wird ein zu langes Seil eingezogen
const float HK_MAX_V   = 80.0f;
const float HK_PAD     = -58.0f;
const float HK_LEDGE_W = 18.0f;
const int   HK_LEDGE_Y = 30;
const int   HK_EA      = 8;         // Anker im Endlos-Modus
const int   HK_EP      = 5;         // Jump Pads im Endlos-Modus
const int   HK_MODES   = 4;         // 3 Level + Endlos

// Level-Daten in Pixeln: Anker {x, y}, Jump Pads {x, y, Breite}
const HkAnchor HK_A1[] = {
  {40, 6}, {78, 5}, {116, 7}, {154, 5}, {192, 6}, {230, 4},
  {268, 7}, {306, 5}, {344, 6}, {382, 5}, {420, 6}
};
const HkPad HK_P1[] = { {58, 30, 12}, {172, 30, 12}, {286, 30, 12}, {362, 30, 12} };

const HkAnchor HK_A2[] = {
  {42, 5}, {84, 8}, {126, 4}, {170, 9}, {212, 5}, {256, 8}, {300, 4},
  {344, 9}, {388, 5}, {432, 7}, {476, 4}, {520, 8}, {560, 6}
};
const HkPad HK_P2[] = { {104, 31, 10}, {234, 31, 10}, {366, 31, 10}, {496, 31, 10} };

const HkAnchor HK_A3[] = {
  {44, 4}, {90, 10}, {134, 3}, {180, 9}, {224, 4}, {270, 11}, {314, 3}, {360, 8},
  {404, 4}, {450, 10}, {494, 3}, {540, 8}, {584, 4}, {630, 9}, {674, 5}, {708, 6}
};
const HkPad HK_P3[] = { {158, 32, 8}, {338, 32, 8}, {518, 32, 8} };

const HkLevel HK_LEVELS[3] = {
  {HK_A1, sizeof(HK_A1) / sizeof(HK_A1[0]), HK_P1, sizeof(HK_P1) / sizeof(HK_P1[0]), 400},
  {HK_A2, sizeof(HK_A2) / sizeof(HK_A2[0]), HK_P2, sizeof(HK_P2) / sizeof(HK_P2[0]), 540},
  {HK_A3, sizeof(HK_A3) / sizeof(HK_A3[0]), HK_P3, sizeof(HK_P3) / sizeof(HK_P3[0]), 690},
};

HkAnchor hkEA[HK_EA];
HkPad hkEP[HK_EP];
float hkGenX = 0;
int hkPadRing = 0;

const HkAnchor* hkA = HK_A1;
int hkAN = 0;
const HkPad* hkP = HK_P1;
int hkPN = 0;

int hkMode = 0;
float hkX = 9, hkY = 24, hkVX = 0, hkVY = 0, hkCam = 0, hkRope = 0, hkTime = 0;
int hkAnchor = -1, hkCand = -1, hkAttempt = 1, hkResult = 0;
bool hkStanding = true, hkNewBest = false;

float hkLength() { return hkMode < 3 ? HK_LEVELS[hkMode].length : 1.0e9f; }

void hkGenAnchor(int i) {
  hkEA[i].x = hkGenX;
  hkEA[i].y = (float)random(3, 12);
  if (random(100) < 40) {
    hkEP[hkPadRing].x = hkGenX + random(10, 24);
    hkEP[hkPadRing].y = (float)random(27, 32);
    hkEP[hkPadRing].w = 10;
    hkPadRing = (hkPadRing + 1) % HK_EP;
  }
  hkGenX += random(30, 47);
}

void hkSetupMode() {
  if (hkMode < 3) {
    hkA = HK_LEVELS[hkMode].anchors;
    hkAN = HK_LEVELS[hkMode].anchorCount;
    hkP = HK_LEVELS[hkMode].pads;
    hkPN = HK_LEVELS[hkMode].padCount;
  } else {
    hkGenX = 44;
    hkPadRing = 0;
    for (int i = 0; i < HK_EP; i++) {
      hkEP[i].x = -1000;
      hkEP[i].y = 30;
      hkEP[i].w = 10;
    }
    for (int i = 0; i < HK_EA; i++) hkGenAnchor(i);
    hkA = hkEA;
    hkAN = HK_EA;
    hkP = hkEP;
    hkPN = HK_EP;
  }
}

void hkReset() {
  hkSetupMode();
  hkX = 9;
  hkY = HK_LEDGE_Y - 6;
  hkVX = 0;
  hkVY = 0;
  hkCam = 0;
  hkRope = 0;
  hkTime = 0;
  hkAnchor = -1;
  hkCand = -1;
  hkStanding = true;
}

// Aus dem Menü: Levelauswahl
void hkStart() {
  hkReset();
  setPhase(PH_READY);
}

void hkBegin() {
  hkAttempt = 1;
  hkNewBest = false;
  hkReset();
  setPhase(PH_PLAY);
}

// Bester Anker in Reichweite: muss über dem Spieler liegen,
// Anker vor dem Spieler werden bevorzugt.
int hkFindAnchor() {
  int best = -1;
  float bestScore = 1.0e9f;
  for (int i = 0; i < hkAN; i++) {
    float dx = hkA[i].x - hkX;
    float dy = hkA[i].y - hkY;
    if (dx < -10 || dx > HK_RANGE || dy > -4) continue;
    float d = sqrtf(dx * dx + dy * dy);
    if (d > HK_RANGE) continue;
    float score = d + (dx < 0 ? 14.0f : 0.0f);
    if (score < bestScore) {
      bestScore = score;
      best = i;
    }
  }
  return best;
}

void hkDie() {
  if (hkMode == 3) {
    hkResult = (int)(hkX / 10);
    hkNewBest = hkResult > bestHookE;
    if (hkNewBest) {
      bestHookE = hkResult;
      prefs.putInt("hookE", bestHookE);
    }
  } else {
    hkResult = clampi((int)(hkX * 100.0f / hkLength()), 0, 99);
  }
  screenFlash(100);
  blockButton(0);             // erst ein neuer Druck zählt (Halten = Menü)
  setPhase(PH_DEAD);
}

void hkWin() {
  hkResult = (int)(hkTime * 100.0f);
  hkNewBest = bestHookT[hkMode] == 0 || hkResult < bestHookT[hkMode];
  if (hkNewBest) {
    bestHookT[hkMode] = hkResult;
    prefs.putInt(HOOK_KEYS[hkMode], hkResult);
  }
  screenFlash(150);
  blockButton(OVER_LOCK_MS);
  setPhase(PH_WIN);
}

// Zwei kleine Teilschritte pro Frame machen das Pendeln stabiler
void hkPhysics(float dt) {
  for (int s = 0; s < 2; s++) {
    float h = dt * 0.5f;

    if (hkAnchor >= 0) {
      // Seil so weit einziehen, dass man unten nicht aus dem Bild schwingt
      float lmax = 32.0f - hkA[hkAnchor].y;
      if (hkRope > lmax) hkRope = fmaxf(lmax, hkRope - HK_REEL * h);
    }

    float prevY = hkY;
    hkVY += HK_GRAVITY * h;
    hkX += hkVX * h;
    hkY += hkVY * h;

    if (hkAnchor >= 0) {
      float ax = hkA[hkAnchor].x;
      float ay = hkA[hkAnchor].y;
      float dx = hkX - ax;
      float dy = hkY - ay;
      float d = sqrtf(dx * dx + dy * dy);
      if (d > hkRope && d > 0.001f) {
        float nx = dx / d;
        float ny = dy / d;
        hkX = ax + nx * hkRope;
        hkY = ay + ny * hkRope;
        float radial = hkVX * nx + hkVY * ny;
        if (radial > 0) {
          hkVX -= radial * nx;
          hkVY -= radial * ny;
        }
      }
    } else if (hkVY > 0) {
      for (int i = 0; i < hkPN; i++) {
        float pl = hkP[i].x;
        float pr = pl + hkP[i].w;
        float py = hkP[i].y;
        if (hkX + 2 > pl && hkX - 2 < pr && prevY + 6 <= py && hkY + 6 >= py) {
          hkY = py - 6;
          hkVY = HK_PAD;
          if (hkVX < 22) hkVX = 22;
        }
      }
      // Zurück auf die Startplattform
      if (hkX < HK_LEDGE_W && prevY + 6 <= HK_LEDGE_Y && hkY + 6 >= HK_LEDGE_Y) {
        hkY = HK_LEDGE_Y - 6;
        hkVX = 0;
        hkVY = 0;
        hkStanding = true;
        return;
      }
    }

    if (hkX < 4) {
      hkX = 4;
      if (hkVX < 0) hkVX = -hkVX * 0.5f;
    }
  }

  float sp = sqrtf(hkVX * hkVX + hkVY * hkVY);
  if (sp > HK_MAX_V) {
    hkVX *= HK_MAX_V / sp;
    hkVY *= HK_MAX_V / sp;
  }
  hkVX *= 1.0f - 0.03f * dt;
}

void hkUpdate(float dt) {
  switch (phase) {
    case PH_READY:
      if (btn.tap) hkMode = (hkMode + 1) % HK_MODES;
      if (btn.longPress) {
        blockButton(0);
        hkBegin();
      }
      return;
    case PH_DEAD:
      // Halten = zurück zur Spiel-Auswahl, Neustart wartet solange
      if (btn.longPress) {
        gameExit();
        return;
      }
      if (phaseMs() > 1000 && !held()) {
        if (hkMode == 3) {
          blockButton(OVER_LOCK_MS);
          setPhase(PH_OVER);
        } else {
          hkAttempt++;
          hkNewBest = false;
          hkReset();
          setPhase(PH_PLAY);
        }
      }
      return;
    case PH_OVER:
    case PH_WIN:
      if (btn.pressed) {
        blockButton(0);
        if (phase == PH_WIN) hkMode = (hkMode + 1) % 3;
        hkStart();
      }
      return;
    default:
      break;
  }

  // PH_PLAY
  if (hkStanding) {
    hkCand = hkFindAnchor();
    if (!btn.pressed) return;
    hkStanding = false;
    hkVX = 30;
    hkVY = -36;
  }

  hkTime += dt;
  if (hkAnchor < 0) {
    hkCand = hkFindAnchor();
    if (held() && hkCand >= 0) {
      float dx = hkX - hkA[hkCand].x;
      float dy = hkY - hkA[hkCand].y;
      hkRope = fmaxf(6.0f, sqrtf(dx * dx + dy * dy));
      hkAnchor = hkCand;
    }
  } else if (!held()) {
    hkAnchor = -1;
  }

  hkPhysics(dt);

  float target = hkX - 22;
  hkCam += (target - hkCam) * fminf(1.0f, dt * 8.0f);
  if (hkCam < 0) hkCam = 0;

  if (hkMode == 3) {
    for (int i = 0; i < HK_EA; i++) {
      if (hkEA[i].x < hkCam - 30 && i != hkAnchor) hkGenAnchor(i);
    }
  }

  if (hkY - 8 > H) {
    hkDie();
    return;
  }
  if (hkX >= hkLength()) hkWin();
}

void hkDrawStickman(int x, int y) {
  circle(x, y - 4, 2);
  line(x, y - 2, x, y + 2);
  if (hkAnchor >= 0) {
    int ax = (int)(hkA[hkAnchor].x - hkCam);
    int ay = (int)hkA[hkAnchor].y;
    float dx = ax - x;
    float dy = ay - (y - 1);
    float d = sqrtf(dx * dx + dy * dy);
    if (d < 1) d = 1;
    int hx = x + (int)(dx / d * 4);
    int hy = y - 1 + (int)(dy / d * 4);
    line(x, y - 1, hx, hy);
    line(hx, hy, ax, ay);
  } else if (hkStanding) {
    line(x, y - 1, x - 2, y + 1);
    line(x, y - 1, x + 2, y + 1);
  } else {
    line(x, y - 1, x - 3, y - 3);
    line(x, y - 1, x + 3, y - 2);
  }
  if (hkStanding) {
    line(x, y + 2, x - 2, y + 5);
    line(x, y + 2, x + 2, y + 5);
  } else {
    int k = (millis() / 120) % 2;
    line(x, y + 2, x - 2, y + 5 - k);
    line(x, y + 2, x + 2 + k, y + 4);
  }
}

void hkDrawWorld() {
  int cam = (int)hkCam;

  frame(-cam, HK_LEDGE_Y, (int)HK_LEDGE_W, H - HK_LEDGE_Y + 1);

  if (hkMode < 3) {
    int fx = (int)hkLength() - cam;
    if (fx > -8 && fx < W + 2) {
      vline(fx, 8, 28);
      frame(fx + 1, 8, 6, 6);
      for (int r = 0; r < 3; r++) {
        for (int c = 0; c < 3; c++) {
          if ((r + c) % 2 == 0) box(fx + 1 + c * 2, 8 + r * 2, 2, 2);
        }
      }
    }
  }

  for (int i = 0; i < hkPN; i++) {
    int sx = (int)hkP[i].x - cam;
    int w = hkP[i].w;
    if (sx > W || sx + w < 0) continue;
    int y = (int)hkP[i].y;
    hline(sx, y, w);
    hline(sx + 1, y + 1, w - 2);
    pixel(sx + 2, y + 2);
    pixel(sx + w - 3, y + 2);
    hline(sx + 2, y + 3, w - 4);
  }

  for (int i = 0; i < hkAN; i++) {
    int sx = (int)hkA[i].x - cam;
    if (sx < -4 || sx > W + 4) continue;
    int ay = (int)hkA[i].y;
    if (i == hkCand && hkAnchor < 0 && blink(150)) {
      disc(sx, ay, 2);
    } else {
      circle(sx, ay, 2);
      pixel(sx, ay);
    }
  }

  int px = (int)(hkX - hkCam);
  int py = (int)hkY;
  hkDrawStickman(px, py);

  // Pfeil, wenn der Stickman oben aus dem Bild ist
  if (py < 2) {
    pixel(px, 2);
    hline(px - 1, 3, 3);
    hline(px - 2, 4, 5);
  }
}

void hkTimeText(char* buf, int len, const char* label, int t) {
  if (t <= 0) snprintf(buf, len, "%s --", tr(label));
  else snprintf(buf, len, "%s %d.%02ds", tr(label), t / 100, t % 100);
}

void hkDraw() {
  char buf[24];

  if (phase == PH_READY) {
    display.clearBuffer();
    font(FONT_MID);
    txtC(8, "ROPE SWING");
    hline(0, 10, W);
    font(FONT_BIG);
    if (hkMode < 3) snprintf(buf, sizeof(buf), "LEVEL %d", hkMode + 1);
    else snprintf(buf, sizeof(buf), tr("ENDLESS"));
    txtC(22, buf);
    font(FONT_SMALL);
    if (hkMode < 3) hkTimeText(buf, sizeof(buf), "BEST", bestHookT[hkMode]);
    else snprintf(buf, sizeof(buf), tr("BEST %dm"), bestHookE);
    txtC(30, buf);
    if (held()) drawHoldBar(LONG_PRESS_MS);
    else txtC(39, "TAP:LEVEL HOLD:GO");
    present();
    return;
  }

  if (phase == PH_WIN) {
    display.clearBuffer();
    font(FONT_BIG);
    txtC(10, "LEVEL CLEAR");
    font(FONT_MID);
    hkTimeText(buf, sizeof(buf), "TIME", hkResult);
    txtC(21, buf);
    if (hkNewBest) {
      if (blink(250)) txtC(30, "NEW BEST!");
    } else {
      hkTimeText(buf, sizeof(buf), "BEST", bestHookT[hkMode]);
      txtC(30, buf);
    }
    drawOverHint(39, "TAP = NEXT");
    present();
    return;
  }

  if (phase == PH_OVER) {
    char b2[24];
    snprintf(buf, sizeof(buf), tr("DIST %dm"), hkResult);
    snprintf(b2, sizeof(b2), tr("BEST %dm"), bestHookE);
    drawOverScreen("GAME OVER", buf, b2, hkNewBest, 0);
    return;
  }

  display.clearBuffer();
  hkDrawWorld();

  if (hkMode < 3) {
    hline(0, 0, (int)(W * clampf(hkX / hkLength(), 0.0f, 1.0f)));
  } else {
    font(FONT_SMALL);
    snprintf(buf, sizeof(buf), "%dm", (int)(hkX / 10));
    txt(W - textWidth(buf) - 1, 39, buf);
  }

  if (phase == PH_PLAY && hkStanding && blink(500)) {
    font(FONT_SMALL);
    txtC(39, "HOLD = HOOK");
  }

  if (phase == PH_DEAD) {
    font(FONT_BIG);
    if (hkMode < 3) snprintf(buf, sizeof(buf), "%d%%", hkResult);
    else snprintf(buf, sizeof(buf), "%dm", hkResult);
    txtBoxC(22, buf);
    drawDeadHint();
  }
  present();
}
