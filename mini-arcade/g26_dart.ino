// =====================================================================
// DART
// Erst wandert ein Fadenkreuz hin und her: Tippen hält es waagerecht an.
// Dann wandert es auf und ab: Tippen hält es senkrecht an. Dort landet der
// Pfeil. Je näher an der Mitte, desto mehr Punkte. 10 Pfeile, es wird
// mit jedem Wurf etwas schneller.
// =====================================================================

const int   DT_CX = 36;
const int   DT_CY = 20;
const int   DT_R = 18;               // Radius der Scheibe
const int   DT_THROWS = 10;
const int   DT_RINGS[5] = {2, 5, 9, 13, 18};
const int   DT_POINTS[5] = {50, 30, 20, 10, 5};

float dtPh = 0, dtLockX = 0, dtLockY = 0;
int dtStage = 0;                      // 0 waagerecht, 1 senkrecht, 2 Ergebnis
int dtN = 0, dtTotal = 0, dtLastPts = 0;
int8_t dtHX[DT_THROWS], dtHY[DT_THROWS];
uint32_t dtResultAt = 0;
bool dtNewBest = false;

float dtSpeed() { return 1.6f + dtN * 0.15f; }
float dtPosX() { return DT_CX + sinf(dtPh) * 26.0f; }
float dtPosY() { return DT_CY + sinf(dtPh) * 20.0f; }

void dtStart() {
  dtN = 0;
  dtTotal = 0;
  dtLastPts = 0;
  dtStage = 0;
  dtPh = 0;
  dtNewBest = false;
  setPhase(PH_READY);
}

int dtScoreAt(float x, float y) {
  float dx = x - DT_CX, dy = y - DT_CY;
  float d = sqrtf(dx * dx + dy * dy);
  for (int i = 0; i < 5; i++) {
    if (d <= DT_RINGS[i]) return DT_POINTS[i];
  }
  return 0;
}

void dtUpdate(float dt) {
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      dtStart();
    }
    return;
  }
  if (phase == PH_READY) {
    if (btn.pressed) setPhase(PH_PLAY);
    return;
  }

  if (dtStage == 2) {
    if (millis() - dtResultAt > 900) {
      if (dtN >= DT_THROWS) {
        dtNewBest = dtTotal > bestDart;
        if (dtNewBest) {
          bestDart = dtTotal;
          prefs.putInt("dtS", bestDart);
        }
        screenFlash(100);
        setPhase(PH_OVER);
      } else {
        dtStage = 0;
        dtPh = random(0, 628) / 100.0f;
      }
    }
    return;
  }

  dtPh += dtSpeed() * dt;
  if (btn.pressed) {
    if (dtStage == 0) {
      dtLockX = dtPosX();
      dtStage = 1;
      dtPh = random(0, 628) / 100.0f;
    } else {
      dtLockY = dtPosY();
      dtLastPts = dtScoreAt(dtLockX, dtLockY);
      dtTotal += dtLastPts;
      dtHX[dtN] = (int8_t)lroundf(dtLockX);
      dtHY[dtN] = (int8_t)lroundf(dtLockY);
      dtN++;
      dtStage = 2;
      dtResultAt = millis();
      if (dtLastPts >= 30) screenFlash(60);
    }
  }
}

void dtDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("TOTAL %d"), dtTotal);
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestDart);
    int medal = dtTotal >= 250 ? 3 : (dtTotal >= 150 ? 2 : (dtTotal >= 80 ? 1 : 0));
    drawOverScreen("DONE!", buf, b2, dtNewBest, medal);
    return;
  }

  display.clearBuffer();
  for (int i = 0; i < 5; i++) circle(DT_CX, DT_CY, DT_RINGS[i]);
  disc(DT_CX, DT_CY, 1);

  // Bisherige Treffer als kleine Kreuze
  for (int i = 0; i < dtN; i++) {
    pixel(dtHX[i], dtHY[i]);
    pixel(dtHX[i] - 1, dtHY[i]);
    pixel(dtHX[i] + 1, dtHY[i]);
    pixel(dtHX[i], dtHY[i] - 1);
    pixel(dtHX[i], dtHY[i] + 1);
  }

  if (phase == PH_PLAY && dtStage == 0) {
    int x = (int)lroundf(dtPosX());
    vline(x, 0, 40);
  } else if (phase == PH_PLAY && dtStage == 1) {
    int lx = (int)lroundf(dtLockX);
    for (int y = 0; y < 40; y += 3) pixel(lx, y);
    hline(0, (int)lroundf(dtPosY()), 72);
  }

  font(FONT_SMALL);
  snprintf(buf, sizeof(buf), "%d", dtTotal);
  txt(1, 6, buf);
  snprintf(buf, sizeof(buf), "%d/%d", dtN, DT_THROWS);
  txtBoxR(6, buf);
  if (phase == PH_READY) {
    txtBoxC(8, "TAP = STOP");
    txtBoxC(34, "10 DARTS");
  } else if (dtStage == 2) {
    snprintf(buf, sizeof(buf), "+%d", dtLastPts);
    font(FONT_BIG);
    txtBoxC(24, dtLastPts > 0 ? buf : "MISS");
  }
  present();
}
