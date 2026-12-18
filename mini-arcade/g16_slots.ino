// =====================================================================
// SLOT MACHINE
// Tippen = drehen (kostet 1 Credit). Dann tippen = Walze anhalten
// (links, Mitte, rechts). Wer nichts tippt, dem halten sie von selbst an.
// Drei gleiche Symbole gewinnen, zwei Kirschen auch.
// Halten (wenn nichts dreht) = zurück zur Spiel-Auswahl.
// Sind alle Credits weg, ist das Spiel vorbei.
// =====================================================================

// Symbole: 0 Kirsche, 1 Zitrone, 2 Glocke, 3 Stern, 4 BAR, 5 Sieben
const uint8_t SM_STRIP[12] = {0, 1, 2, 0, 3, 1, 4, 0, 5, 1, 2, 3};
const int     SM_PAY[6] = {6, 8, 20, 15, 40, 100};
const float   SM_SPEED = 15.0f;       // Symbole pro Sekunde
const int     SM_START = 20;

float smPos[3] = {0, 0, 0};
float smTarget[3] = {0, 0, 0};
uint8_t smState[3] = {0, 0, 0};       // 0 steht, 1 dreht, 2 bremst
int smCredits = SM_START, smPeak = SM_START, smWin = 0;
bool smSpinning = false, smNewBest = false;
uint32_t smSpinAt = 0, smMsgAt = 0;

void smStart() {
  smCredits = SM_START;
  smPeak = SM_START;
  smWin = 0;
  smSpinning = false;
  smNewBest = false;
  for (int i = 0; i < 3; i++) {
    smPos[i] = (float)random(0, 12);
    smState[i] = 0;
  }
  setPhase(PH_PLAY);
}

void smSaveBest() {
  if (smPeak > bestSlots) {
    smNewBest = true;
    bestSlots = smPeak;
    prefs.putInt("smP", bestSlots);
  }
}

void smStopReel(int i) {
  smTarget[i] = floorf(smPos[i]) + 2.0f;
  smState[i] = 2;
}

void smEvaluate() {
  int a = SM_STRIP[((int)lroundf(smPos[0])) % 12];
  int b = SM_STRIP[((int)lroundf(smPos[1])) % 12];
  int c = SM_STRIP[((int)lroundf(smPos[2])) % 12];
  int pay = 0;
  if (a == b && b == c) {
    pay = SM_PAY[a];
  } else if ((a == 0) + (b == 0) + (c == 0) == 2) {
    pay = 3;
  }
  smWin = pay;
  smMsgAt = millis();
  smCredits += pay;
  if (smCredits > smPeak) {
    smPeak = smCredits;
    smSaveBest();
  }
  if (pay >= 15) screenFlash(150);
  else if (pay > 0) screenFlash(60);
  smSpinning = false;
  if (smCredits <= 0) {
    smSaveBest();
    setPhase(PH_DEAD);
  }
}

void smUpdate(float dt) {
  if (phase == PH_DEAD) {
    if (phaseMs() > 1500) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      smStart();
    }
    return;
  }

  if (!smSpinning) {
    if (btn.longPress) {
      smSaveBest();
      gameExit();
      return;
    }
    if (btn.tap && smCredits > 0) {
      smCredits--;
      smSpinning = true;
      smSpinAt = millis();
      smWin = 0;
      for (int i = 0; i < 3; i++) smState[i] = 1;
    }
    return;
  }

  // Walzen anhalten: per Tippen der Reihe nach, sonst nach einer Weile von selbst
  uint32_t t = millis() - smSpinAt;
  if (btn.tap) {
    for (int i = 0; i < 3; i++) {
      if (smState[i] == 1) {
        smStopReel(i);
        break;
      }
    }
  }
  for (int i = 0; i < 3; i++) {
    if (smState[i] == 1 && t > 2500UL + 600UL * i) smStopReel(i);
  }

  bool allStopped = true;
  for (int i = 0; i < 3; i++) {
    if (smState[i] == 1) {
      smPos[i] += SM_SPEED * (1.0f + 0.15f * i) * dt;
      if (smPos[i] >= 12.0f) smPos[i] -= 12.0f;
    } else if (smState[i] == 2) {
      float d = smTarget[i] - smPos[i];
      float v = fmaxf(3.0f, d * 8.0f);
      smPos[i] += v * dt;
      if (smPos[i] >= smTarget[i]) {
        smPos[i] = fmodf(smTarget[i], 12.0f);
        smState[i] = 0;
      }
    }
    if (smState[i] != 0) allStopped = false;
  }
  if (allStopped) smEvaluate();
}

// Ein Symbol, mittig bei (cx, cy), etwa 12 x 12 Pixel
void smDrawSym(int id, int cx, int cy) {
  switch (id) {
    case 0:   // Kirsche
      disc(cx - 3, cy + 3, 2);
      disc(cx + 3, cy + 3, 2);
      line(cx - 3, cy + 1, cx, cy - 5);
      line(cx + 3, cy + 1, cx, cy - 5);
      hline(cx, cy - 5, 3);
      break;
    case 1:   // Zitrone
      disc(cx - 2, cy, 3);
      disc(cx + 2, cy, 3);
      box(cx - 2, cy - 3, 5, 7);
      pixel(cx - 6, cy);
      pixel(cx + 6, cy);
      color(0);
      pixel(cx - 2, cy - 1);
      pixel(cx - 1, cy - 1);
      color(1);
      break;
    case 2:   // Glocke
      disc(cx, cy - 1, 4);
      box(cx - 4, cy - 1, 9, 4);
      hline(cx - 5, cy + 3, 11);
      disc(cx, cy + 5, 1);
      pixel(cx, cy - 6);
      break;
    case 3:   // Stern
      {
        int px[5], py[5];
        for (int k = 0; k < 5; k++) {
          float a = -1.5708f + k * 1.2566f;
          px[k] = cx + (int)lroundf(cosf(a) * 6.0f);
          py[k] = cy + (int)lroundf(sinf(a) * 6.0f);
        }
        for (int k = 0; k < 5; k++) line(px[k], py[k], px[(k + 2) % 5], py[(k + 2) % 5]);
      }
      break;
    case 4:   // BAR
      box(cx - 7, cy - 3, 14, 7);
      color(0);
      font(FONT_SMALL);
      txt(cx - 6, cy + 2, "BAR");
      color(1);
      break;
    default:  // Sieben
      hline(cx - 4, cy - 5, 9);
      hline(cx - 4, cy - 4, 9);
      line(cx + 4, cy - 3, cx - 1, cy + 5);
      line(cx + 3, cy - 3, cx - 2, cy + 5);
      break;
  }
}

// Eine Walze, x = linke Kante (20 Pixel breit). pos = Streifen-Nummer in der Mitte
void smDrawReel(int x, float pos) {
  int base = (int)floorf(pos);
  for (int m = base - 2; m <= base + 2; m++) {
    int cy = 15 - (int)lroundf((m - pos) * 14.0f);
    int id = SM_STRIP[((m % 12) + 12) % 12];
    smDrawSym(id, x + 10, cy);
  }
  color(0);
  box(x, 0, 20, 2);
  box(x, 28, 20, H - 28);     // bis zum unteren Bildrand abdecken (sonst ragen Symbole unten heraus)
  color(1);
  frame(x, 2, 20, 26);
}

void smDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("PEAK %d"), smPeak);
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestSlots);
    int medal = smPeak >= 100 ? 3 : (smPeak >= 50 ? 2 : (smPeak >= 30 ? 1 : 0));
    drawOverScreen("BROKE!", buf, b2, smNewBest, medal);
    return;
  }

  display.clearBuffer();
  for (int i = 0; i < 3; i++) smDrawReel(4 + i * 22, smPos[i]);
  box(0, 14, 2, 3);
  box(70, 14, 2, 3);

  font(FONT_SMALL);
  snprintf(buf, sizeof(buf), tr("CR %d"), smCredits);
  txt(1, 36, buf);
  if (held() && holdMs() > 60 && !smSpinning) {
    drawHoldBar(LONG_PRESS_MS);
  } else if (smSpinning) {
    txt(39, 36, "TAP=STOP");
  } else if (smWin > 0 && millis() - smMsgAt < 2000UL) {
    if (blink(200)) {
      snprintf(buf, sizeof(buf), tr("WIN +%d"), smWin);
      txt(39, 36, buf);
    }
  } else if (smCredits > 0) {
    txt(39, 36, "TAP=SPIN");
  }
  present();
}
