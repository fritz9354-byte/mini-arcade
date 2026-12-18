// =====================================================================
// SNAKE
// Kurz tippen = rechts abbiegen, etwas länger drücken = links abbiegen
// (immer aus Sicht der Schlange). Wand oder eigener Körper = Game Over.
// =====================================================================

const int      SN_CELL     = 3;
const int      SN_COLS     = 22;
const int      SN_ROWS     = 12;
const int      SN_X0       = 3;                  // Spielfeld: x 3..68
const int      SN_Y0       = 2;                  //            y 2..37
const int      SN_MAX      = SN_COLS * SN_ROWS;
const uint32_t SN_LEFT_MS  = 220;                // ab so langem Drücken: links
const float    SN_SPEED0   = 6.0f;               // Schritte pro Sekunde am Anfang
const float    SN_SPEEDMAX = 13.0f;

// Körper als Ringpuffer, snHead = Index des Kopfes
uint8_t snX[SN_MAX], snY[SN_MAX];
int snHead = 0;
int snLen = 0;
int snDir = 0;                 // 0 rechts, 1 runter, 2 links, 3 hoch
int snQueue[2];                // vorgemerkte Richtungen
int snQueued = 0;
int snFoodX = 0, snFoodY = 0;
float snTimer = 0, snSpeed = SN_SPEED0;
int snScore = 0;
bool snNewBest = false;
bool snWon = false;
bool snTurnedLeft = false;     // in diesem Druck schon links abgebogen
uint32_t snEatAt = 0;

const int8_t SN_DX[4] = {1, 0, -1, 0};
const int8_t SN_DY[4] = {0, 1, 0, -1};

int snIdx(int i) { return (snHead - i + SN_MAX) % SN_MAX; }   // i = 0 ist der Kopf

bool snOnBody(int x, int y, int count) {
  for (int i = 0; i < count; i++) {
    int k = snIdx(i);
    if (snX[k] == x && snY[k] == y) return true;
  }
  return false;
}

// Futter auf ein zufälliges freies Feld. false = kein Platz mehr (gewonnen)
bool snSpawnFood() {
  int freeCells = SN_MAX - snLen;
  if (freeCells <= 0) return false;
  int r = random(0, freeCells);
  for (int y = 0; y < SN_ROWS; y++) {
    for (int x = 0; x < SN_COLS; x++) {
      if (snOnBody(x, y, snLen)) continue;
      if (r == 0) {
        snFoodX = x;
        snFoodY = y;
        return true;
      }
      r--;
    }
  }
  return false;
}

void snStart() {
  snLen = 4;
  for (int i = 0; i < snLen; i++) {
    snX[i] = 5 + i;
    snY[i] = 6;
  }
  snHead = snLen - 1;
  snDir = 0;
  snQueued = 0;
  snTimer = 0;
  snSpeed = SN_SPEED0;
  snScore = 0;
  snNewBest = false;
  snWon = false;
  snTurnedLeft = false;
  snEatAt = 0;
  snSpawnFood();
  setPhase(PH_READY);
}

void snTurn(bool right) {
  if (snQueued >= 2) return;
  int base = snQueued > 0 ? snQueue[snQueued - 1] : snDir;
  snQueue[snQueued++] = right ? (base + 1) & 3 : (base + 3) & 3;
}

void snDie() {
  snNewBest = snScore > bestSnake;
  if (snNewBest) {
    bestSnake = snScore;
    prefs.putInt("snake", bestSnake);
  }
  screenFlash(120);
  blockButton(1000);
  setPhase(PH_DEAD);
}

// Ein Feld weiter. false = Spiel vorbei
bool snStep() {
  if (snQueued > 0) {
    snDir = snQueue[0];
    snQueue[0] = snQueue[1];
    snQueued--;
  }
  int hx = snX[snHead] + SN_DX[snDir];
  int hy = snY[snHead] + SN_DY[snDir];
  if (hx < 0 || hy < 0 || hx >= SN_COLS || hy >= SN_ROWS) {
    snDie();
    return false;
  }
  bool eat = hx == snFoodX && hy == snFoodY;
  // Das Schwanzende rückt mit, außer die Schlange frisst gerade
  if (snOnBody(hx, hy, eat ? snLen : snLen - 1)) {
    snDie();
    return false;
  }
  snHead = (snHead + 1) % SN_MAX;
  snX[snHead] = hx;
  snY[snHead] = hy;
  if (eat) {
    snLen++;
    snScore++;
    snEatAt = millis();
    snSpeed = fminf(SN_SPEED0 + snScore * 0.25f, SN_SPEEDMAX);
    if (!snSpawnFood()) {
      snWon = true;
      snDie();
      return false;
    }
  }
  return true;
}

void snUpdate(float dt) {
  if (phase == PH_READY) {
    if (btn.pressed) {
      blockButton(0);           // das Loslassen zählt nicht als Abbiegen
      snTimer = 0;
      setPhase(PH_PLAY);
    }
    return;
  }

  if (phase == PH_DEAD) {
    if (phaseMs() > 900) setPhase(PH_OVER);
    return;
  }

  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      snStart();
    }
    return;
  }

  // PH_PLAY: links schon beim Halten, rechts beim Loslassen
  if (btn.pressed) snTurnedLeft = false;
  if (held() && !snTurnedLeft && holdMs() >= SN_LEFT_MS) {
    snTurnedLeft = true;
    snTurn(false);
  }
  if (btn.released) {
    if (!snTurnedLeft) snTurn(millis() - btn.downSince < SN_LEFT_MS);
    snTurnedLeft = false;
  }

  snTimer += dt * snSpeed;
  while (snTimer >= 1.0f) {
    snTimer -= 1.0f;
    if (!snStep()) return;
  }
}

// Ein Körperteil (2 x 2) plus Verbindung zum Nachbarn (dx, dy)
void snDrawSeg(int px, int py, int dx, int dy) {
  box(px, py, 2, 2);
  if (dx == 1) box(px + 2, py, 1, 2);
  else if (dx == -1) box(px - 1, py, 1, 2);
  else if (dy == 1) box(px, py + 2, 2, 1);
  else if (dy == -1) box(px, py - 1, 2, 1);
}

void snDrawFood(int px, int py) {
  pixel(px + 1, py);
  pixel(px, py + 1);
  pixel(px + 2, py + 1);
  pixel(px + 1, py + 2);
}

void snDrawField() {
  frame(1, 0, 70, 40);
  snDrawFood(SN_X0 + snFoodX * SN_CELL, SN_Y0 + snFoodY * SN_CELL);
  bool show = phase != PH_DEAD || blink(120);
  if (!show) return;
  for (int i = 0; i < snLen; i++) {
    int k = snIdx(i);
    int dx = 0, dy = 0;
    if (i < snLen - 1) {
      int n = snIdx(i + 1);
      dx = snX[n] - snX[k];
      dy = snY[n] - snY[k];
    }
    snDrawSeg(SN_X0 + snX[k] * SN_CELL, SN_Y0 + snY[k] * SN_CELL, dx, dy);
  }
}

void snDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("SCORE %d"), snScore);
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestSnake);
    int medal = snScore >= 30 ? 3 : (snScore >= 20 ? 2 : (snScore >= 10 ? 1 : 0));
    drawOverScreen(snWon ? "YOU WIN!" : "GAME OVER", buf, b2, snNewBest, medal);
    return;
  }

  display.clearBuffer();
  snDrawField();

  if (phase == PH_READY) {
    font(FONT_SMALL);
    txtBoxC(9, "TAP = RIGHT");
    txtBoxC(17, "HOLD = LEFT");
    if (blink(400)) txtBoxC(32, "TAP = START");
  } else if (snEatAt > 0 && millis() - snEatAt < 700) {
    font(FONT_MID);
    snprintf(buf, sizeof(buf), "%d", snScore);
    txtBoxC(9, buf);
  }
  present();
}
