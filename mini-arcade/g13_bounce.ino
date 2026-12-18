// =====================================================================
// ONE BUTTON BOUNCE
// Eine Figur läuft ständig hin und her und prallt an Wänden ab.
// Tippen = springen. Über Lücken und Stacheln springen, auf Stufen
// hoch, bis zum Portal (G). Fällst du oder berührst Stacheln, beginnt
// das Level von vorn. Vor dem Start: Tippen = Level wählen, Halten = los.
// Jedes Level steht auf einem Bildschirm (18 x 10 Felder à 4 Pixel).
// Alle Level wurden mit einer Simulation auf Lösbarkeit geprüft.
// =====================================================================

const int   BN_LV   = 9;
const int   BN_COLS = 18;
const int   BN_ROWS = 10;
const int   BN_T    = 4;             // Feldgröße in Pixeln
const float BN_PW   = 3.0f;          // Figur: 3 x 4 Pixel
const float BN_PH   = 4.0f;
const float BN_RUN  = 20.0f;         // Lauftempo (px/s)
const float BN_G    = 300.0f;        // Schwerkraft
const float BN_JV   = 90.0f;         // Absprung-Tempo (ca. 13 px hoch)
const float BN_MAXF = 170.0f;        // höchstes Fall-Tempo
const float BN_BUF  = 0.10f;         // Druck kurz vor der Landung wird gemerkt

// '#' Wand, '^' Stachel, 'G' Portal, 'P' Start (läuft nach rechts), 'Q' Start (läuft nach links)
const char* const BN_MAP[BN_LV][BN_ROWS] = {
  {
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    ".P..............G.",
    "###########..#####"
  },
  {
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..........#.......",
    ".P........#.....G.",
    "##################"
  },
  {
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    ".P....^....^...G..",
    "##################"
  },
  {
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..............G...",
    "............####..",
    "........####......",
    ".P...###..........",
    "##################"
  },
  {
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    ".P..........G.....",
    "#####..##..#######"
  },
  {
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "...............G..",
    "..........#######.",
    ".P....^.........#.",
    "##################"
  },
  {
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "...........G......",
    "..........####....",
    ".P...##...........",
    "#######..#########"
  },
  {
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    "..................",
    ".P...^..^..^..G...",
    "##################"
  },
  {
    "..................",
    "..................",
    "..................",
    "..................",
    "G.................",
    "####..............",
    "..................",
    "..........####....",
    ".P...###..........",
    "#########..#######"
  }
};

float bnX = 0, bnY = 0, bnVy = 0, bnBuf = 0;
int bnDir = 1;
bool bnGround = false;
int bnLvl = 0;
bool bnNewBest = false;
uint32_t bnLevelAt = 0;

int bnUnlocked() { return clampi(bestBounce + 1, 1, BN_LV); }

void bnLoad(int lvl) {
  bnLvl = lvl;
  for (int r = 0; r < BN_ROWS; r++) {
    for (int c = 0; c < BN_COLS; c++) {
      char ch = BN_MAP[lvl][r][c];
      if (ch == 'P' || ch == 'Q') {
        bnX = c * BN_T + 0.5f;
        bnY = r * BN_T;
        bnDir = ch == 'P' ? 1 : -1;
      }
    }
  }
  bnVy = 0;
  bnBuf = 0;
  bnGround = false;
  bnLevelAt = millis();
}

void bnStart() {
  bnNewBest = false;
  bnLoad(bnUnlocked() - 1);
  setPhase(PH_READY);
}

bool bnSolid(int tx, int ty) {
  if (tx < 0 || tx >= BN_COLS) return true;
  if (ty < 0 || ty >= BN_ROWS) return false;
  return BN_MAP[bnLvl][ty][tx] == '#';
}

bool bnHit(float x, float y) {
  int x0 = (int)floorf(x / BN_T), x1 = (int)floorf((x + BN_PW - 0.001f) / BN_T);
  int y0 = (int)floorf(y / BN_T), y1 = (int)floorf((y + BN_PH - 0.001f) / BN_T);
  for (int ty = y0; ty <= y1; ty++) {
    for (int tx = x0; tx <= x1; tx++) {
      if (bnSolid(tx, ty)) return true;
    }
  }
  return false;
}

// 0 = nichts, 1 = Stachel, 2 = Portal
int bnSpecial() {
  int x0 = (int)floorf(bnX / BN_T), x1 = (int)floorf((bnX + BN_PW - 0.001f) / BN_T);
  int y0 = (int)floorf(bnY / BN_T), y1 = (int)floorf((bnY + BN_PH - 0.001f) / BN_T);
  int res = 0;
  for (int ty = y0 > 0 ? y0 : 0; ty <= y1 && ty < BN_ROWS; ty++) {
    for (int tx = x0 > 0 ? x0 : 0; tx <= x1 && tx < BN_COLS; tx++) {
      char ch = BN_MAP[bnLvl][ty][tx];
      if (ch == 'G') return 2;
      if (ch == '^') {
        float sx = tx * BN_T, sy = ty * BN_T + 2;
        if (bnX < sx + BN_T && bnX + BN_PW > sx && bnY < sy + 2 && bnY + BN_PH > sy) res = 1;
      }
    }
  }
  return res;
}

void bnJump() {
  bnVy = -BN_JV;
  bnGround = false;
  bnBuf = 0;
}

// Ein Schritt der Figur (1/60 s). Diese Reihenfolge entspricht der Simulation.
void bnMove(bool press, float dt) {
  if (press) bnBuf = BN_BUF;

  float nx = bnX + bnDir * BN_RUN * dt;
  if (bnHit(nx, bnY)) bnDir = -bnDir;
  else bnX = nx;

  if (bnBuf > 0 && bnGround) bnJump();
  else if (bnBuf > 0) bnBuf -= dt;

  bnVy = fminf(bnVy + BN_G * dt, BN_MAXF);
  float ny = bnY + bnVy * dt;
  if (bnHit(bnX, ny)) {
    if (bnVy > 0) {
      int row = (int)floorf((ny + BN_PH - 0.001f) / BN_T);
      bnY = row * BN_T - BN_PH;
      bnGround = true;
    } else {
      int row = (int)floorf(ny / BN_T);
      bnY = (row + 1) * BN_T;
      bnGround = false;
    }
    bnVy = 0;
  } else {
    bnY = ny;
    bnGround = false;
  }
  if (bnBuf > 0 && bnGround) bnJump();
}

void bnDie() {
  partsSpawn(bnX + 1, bnY + 2);
  screenFlash(100);
  blockButton(0);               // erst ein neuer Druck zählt (Halten = Menü)
  setPhase(PH_DEAD);
}

void bnSolved() {
  if (bnLvl + 1 > bestBounce) {
    bestBounce = bnLvl + 1;
    prefs.putInt("bnLv", bestBounce);
  }
  screenFlash(120);
  if (bnLvl + 1 >= BN_LV) {
    setPhase(PH_WIN);
    return;
  }
  bnLoad(bnLvl + 1);
}

void bnUpdate(float dt) {
  switch (phase) {
    case PH_READY:
      if (btn.tap) bnLoad((bnLvl + 1) % bnUnlocked());
      if (btn.longPress) {
        blockButton(0);
        bnLoad(bnLvl);
        setPhase(PH_PLAY);
      }
      break;
    case PH_PLAY: {
      bnMove(btn.pressed, dt);
      if (bnY > BN_ROWS * BN_T) {
        bnDie();
        break;
      }
      int sp = bnSpecial();
      if (sp == 1) bnDie();
      else if (sp == 2) bnSolved();
      break;
    }
    case PH_DEAD:
      partsUpdate(dt);
      if (btn.longPress) {
        gameExit();
        return;
      }
      if (phaseMs() > 700 && !held()) {
        bnLoad(bnLvl);
        setPhase(PH_PLAY);
      }
      break;
    case PH_WIN:
      if (btn.pressed) {
        blockButton(0);
        bnStart();
      }
      break;
    default:
      break;
  }
}

void bnDrawMap() {
  for (int r = 0; r < BN_ROWS; r++) {
    for (int c = 0; c < BN_COLS; c++) {
      char ch = BN_MAP[bnLvl][r][c];
      int x = c * BN_T, y = r * BN_T;
      if (ch == '#') {
        box(x, y, BN_T, BN_T);
        color(0);
        pixel(x + 1, y + 1);
        color(1);
      } else if (ch == '^') {
        hline(x, y + 3, 4);
        hline(x + 1, y + 2, 2);
      } else if (ch == 'G') {
        frame(x, y, BN_T, BN_T);
        if (blink(200)) box(x + 1, y + 1, 2, 2);
      }
    }
  }
}

void bnDraw() {
  char buf[20];
  if (phase == PH_WIN) {
    drawOverScreen("YOU WIN!", "ALL LEVELS", "DONE!", false, 3);
    return;
  }

  display.clearBuffer();
  bnDrawMap();

  bool show = phase != PH_DEAD || blink(120);
  if (show) {
    int x = (int)bnX, y = (int)bnY;
    box(x, y, 3, 4);
    color(0);
    pixel(bnDir > 0 ? x + 2 : x, y + 1);
    color(1);
  }

  font(FONT_SMALL);
  if (phase == PH_READY) {
    snprintf(buf, sizeof(buf), "LEVEL %d/%d", bnLvl + 1, BN_LV);
    txtBoxC(10, buf);
    if (blink(500)) txtBoxC(18, bnUnlocked() > 1 ? "TAP=LEVEL HOLD=GO" : "HOLD = GO");
  } else if (phase == PH_DEAD) {
    partsDraw();
    drawDeadHint();
  } else if (millis() - bnLevelAt < 1200) {
    snprintf(buf, sizeof(buf), "LEVEL %d", bnLvl + 1);
    txtBoxC(10, buf);
  }
  if (held() && holdMs() > 60 && phase == PH_READY) drawHoldBar(LONG_PRESS_MS);
  present();
}
