// =====================================================================
// SPIELE ZU ZWEIT, Teil 2 (Tabelle LG[] steht in m7_linkgames.ino)
//
//  1 TIC TAC TOE  und  2 FOUR IN A ROW   -> abwechselnd ziehen ("TB_..."), Pakete: S1/S0 Start, M<Nr> Zug
//  3 DART, 4 TAP RACE, 5 STOP 5.0         -> beide spielen gleichzeitig, jeder schickt sein Ergebnis ("SX_..."),
//                                            Pakete: S Start, R<Zahl> Ergebnis
//  6 PONG                                 -> Echtzeit: der Host (höhere MAC-Adresse) rechnet den Ball und schickt
//                                            ca. 30 Mal pro Sekunde "B<x>,<y>,<Schläger>,<Punkte>,<Punkte>" ohne
//                                            Bestätigung (Funktyp LK_STREAM), der Gast antwortet mit "P<y>".
// Siege/Niederlagen: lgWins[Nr] / lgLosses[Nr]. Zurück zur Liste: linkToGames("...").
// =====================================================================

const int LG_TTT = 1, LG_C4 = 2, LG_DART = 3, LG_TAP = 4, LG_STOP = 5;

// In diesen Spielen zeichnen die Spiele ihre Hinweise selbst (kein Halten-Balken von LINK)
bool lgNoHoldBar() { return lkState == LS_PLAY && lkGame >= 1; }

// Ergebnis-Bildschirm für Spiele zu zweit. cmp: 1 gewonnen, -1 verloren, 0 remis
void lgResultScreen(int cmp, const char* l1, const char* l2) {
  font(FONT_BIG);
  txtC(12, cmp == 0 ? "DRAW" : (cmp > 0 ? "YOU WIN!" : "YOU LOSE"));
  font(FONT_SMALL);
  if (l1 && l1[0]) txtC(21, l1);
  if (l2 && l2[0]) txtC(28, l2);
  char b[20];
  snprintf(b, sizeof(b), tr("SCORE %d:%d"), lgWins[lkGame], lgLosses[lkGame]);
  txtC(34, b);
  drawOverHint(39, "TAP = AGAIN");
}

// ---------------------------------------------------------------------
// Abwechselnd ziehen: TIC TAC TOE (9 Felder) und FOUR IN A ROW (7 x 6)
// tbB[]: 0 leer, 1 / 2 = Marke. Marke 1 beginnt. tbMine = meine Marke, tbTurn = wer ist dran.
// Start-Paket: "S1" = der Sender beginnt, "S0" = der Empfänger beginnt (bei "nochmal" wechselt es).
// ---------------------------------------------------------------------

const int TB_START = 0, TB_PLAY = 1, TB_DEAD = 2, TB_OVER = 3;
const int C4_COLS = 7, C4_ROWS = 6, C4_X = 2, C4_Y = 8, C4_S = 5;

int tbPh = TB_START, tbMine = 1, tbTurn = 1, tbResult = 0, tbCur = 0;
bool tbIBegan = true;
int8_t tbB[42];
int8_t tbWin[4];
uint32_t tbEndAt = 0;
bool fallOn = false;
int fallCell = -1;
float fallY = 0, fallTo = 0;

int c4Winner() {
  static const int8_t D[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};      // Zeile, Spalte
  for (int r = 0; r < C4_ROWS; r++) {
    for (int c = 0; c < C4_COLS; c++) {
      int m = tbB[r * C4_COLS + c];
      if (!m) continue;
      for (int d = 0; d < 4; d++) {
        int er = r + 3 * D[d][0], ec = c + 3 * D[d][1];
        if (er < 0 || er >= C4_ROWS || ec < 0 || ec >= C4_COLS) continue;
        bool ok = true;
        for (int k = 1; k < 4; k++) {
          if (tbB[(r + k * D[d][0]) * C4_COLS + c + k * D[d][1]] != m) {
            ok = false;
            break;
          }
        }
        if (ok) {
          for (int k = 0; k < 4; k++) tbWin[k] = (int8_t)((r + k * D[d][0]) * C4_COLS + c + k * D[d][1]);
          return m;
        }
      }
    }
  }
  return 0;
}

bool c4Full() {
  for (int c = 0; c < C4_COLS; c++) if (tbB[c] == 0) return false;
  return true;
}

void tbReset() {
  for (int i = 0; i < 42; i++) tbB[i] = 0;
  for (int k = 0; k < 4; k++) tbWin[k] = -1;
  tbResult = 0;
  tbCur = lkGame == LG_TTT ? 4 : 3;
  fallOn = false;
  fallCell = -1;
}

bool tbValid(int idx) {
  if (lkGame == LG_TTT) return idx >= 0 && idx < 9 && tbB[idx] == 0;
  return idx >= 0 && idx < C4_COLS && tbB[idx] == 0;
}

int tbNext(int cur) {
  int n = lkGame == LG_TTT ? 9 : C4_COLS;
  for (int k = 1; k <= n; k++) {
    int i = (cur + k) % n;
    if (tbB[i] == 0) return i;
  }
  return cur;
}

void tbBegin(bool meFirst) {
  tbReset();
  tbIBegan = meFirst;
  tbMine = meFirst ? 1 : 2;
  tbTurn = 1;
  tbPh = TB_PLAY;
  lkState = LS_PLAY;
  blockButton(0);
}

void tbStartSend(bool iBegin) {
  tbReset();
  tbIBegan = iBegin;
  lkState = LS_PLAY;
  tbPh = TB_START;
  linkSendGame(iBegin ? "S1" : "S0");
  blockButton(0);
}

void tbStart() { tbStartSend(true); }

bool tbAccept(const char* t) {
  if (t[0] == 'S') {
    if (lkState == LS_MENU || lkState == LS_GAMES) return true;
    if (lkState == LS_PLAY && tbPh == TB_OVER) return true;
    if (lkState == LS_PLAY && tbPh == TB_START && memcmp(lkMyMac, lkPeer, 6) > 0) {
      lkPending = false;                               // beide starten zugleich: die höhere Adresse folgt
      return true;
    }
    return false;
  }
  if (t[0] == 'M') return lkState == LS_PLAY && tbPh == TB_PLAY && tbTurn != tbMine;
  return false;
}

// Zug ausführen (für mich und für den anderen)
void tbMove(int idx, int mark) {
  int cell = idx;
  if (lkGame == LG_C4) {
    cell = -1;
    for (int r = C4_ROWS - 1; r >= 0; r--) {
      if (tbB[r * C4_COLS + idx] == 0) {
        cell = r * C4_COLS + idx;
        break;
      }
    }
    if (cell < 0) return;
    fallOn = true;
    fallCell = cell;
    fallY = 2;
    fallTo = C4_Y + (cell / C4_COLS) * C4_S + 2;
  } else if (cell < 0 || cell > 8 || tbB[cell] != 0) {
    return;
  }
  tbB[cell] = (int8_t)mark;
  int w = lkGame == LG_TTT ? ttWinner(tbB) : c4Winner();
  bool full = lkGame == LG_TTT ? ttFull(tbB) : c4Full();
  if (w) tbResult = w;
  else if (full) tbResult = 3;
  if (tbResult) {
    tbPh = TB_DEAD;
    tbEndAt = millis() + 1100;
    if (tbResult != 3) {
      if (tbResult == tbMine) lgWins[lkGame]++;
      else lgLosses[lkGame]++;
    }
    screenFlash(100);
  } else {
    tbTurn = 3 - mark;
    if (!tbValid(tbCur)) tbCur = tbNext(tbCur);
  }
}

void tbPacket(const char* t) {
  if (t[0] == 'S') {
    tbBegin(t[1] == '0');                              // "S0": der Sender will, dass ich beginne
  } else if (t[0] == 'M' && tbPh == TB_PLAY && tbTurn != tbMine) {
    tbMove(atoi(t + 1), 3 - tbMine);
  }
}

void tbAck() {
  if (tbPh == TB_START) tbBegin(tbIBegan);
}

void tbUpdate(float dt) {
  uint32_t now = millis();
  if (tbPh == TB_START) {
    if (!lkPending) {
      linkToGames("NO REPLY");
    } else if (btn.tap || btn.longPress) {
      blockButton(0);
      lkPending = false;
      linkToGames(NULL);
    }
    return;
  }
  if (fallOn) {
    fallY += 110.0f * dt;
    if (fallY >= fallTo) fallOn = false;
  }
  if (tbPh == TB_DEAD) {
    if (!fallOn && (int32_t)(now - tbEndAt) >= 0) {
      tbPh = TB_OVER;
      blockButton(0);
    }
    return;
  }
  if (tbPh == TB_OVER) {
    if (btn.longPress) {
      blockButton(0);
      linkToGames(NULL);
    } else if (btn.tap && !lkPending) {
      tbStartSend(!tbIBegan);
    }
    return;
  }
  if (tbTurn != tbMine) return;
  if (btn.tap) tbCur = tbNext(tbCur);
  if (btn.longPress) {
    blockButton(0);
    if (lkPending || !tbValid(tbCur)) return;
    char t[8];
    snprintf(t, sizeof(t), "M%d", tbCur);
    linkSendGame(t);
    tbMove(tbCur, tbMine);
  }
}

void tbDrawTtt() {
  vline(TT_X0 + TT_C, TT_Y0, 3 * TT_C);
  vline(TT_X0 + 2 * TT_C, TT_Y0, 3 * TT_C);
  hline(TT_X0, TT_Y0 + TT_C, 3 * TT_C);
  hline(TT_X0, TT_Y0 + 2 * TT_C, 3 * TT_C);
  for (int i = 0; i < 9; i++) if (tbB[i]) ttDrawMark(i, tbB[i]);
  bool myTurn = tbPh == TB_PLAY && tbTurn == tbMine;
  if (myTurn && blink(300)) frame(TT_X0 + (tbCur % 3) * TT_C + 1, TT_Y0 + (tbCur / 3) * TT_C + 1, TT_C - 1, TT_C - 1);
  font(FONT_SMALL);
  txt(44, 8, tbMine == 1 ? "YOU = X" : "YOU = O");
  if (tbPh == TB_PLAY) {
    txt(44, 16, myTurn ? "YOUR GO" : "WAIT...");
    if (myTurn) {
      txt(44, 28, "TAP=NEXT");
      txt(44, 36, "HOLD=SET");
    }
  }
}

void tbDrawC4() {
  frame(C4_X - 1, C4_Y - 1, C4_COLS * C4_S + 2, C4_ROWS * C4_S + 2);
  bool endFlash = (tbPh == TB_DEAD || tbPh == TB_OVER) && tbResult != 3 && tbWin[0] >= 0;
  for (int i = 0; i < C4_COLS * C4_ROWS; i++) {
    if (!tbB[i] || (fallOn && i == fallCell)) continue;
    if (endFlash && blink(250)) {
      bool inWin = false;
      for (int k = 0; k < 4; k++) if (tbWin[k] == i) inWin = true;
      if (inWin) continue;
    }
    int cx = C4_X + (i % C4_COLS) * C4_S + 2, cy = C4_Y + (i / C4_COLS) * C4_S + 2;
    if (tbB[i] == tbMine) disc(cx, cy, 2);
    else circle(cx, cy, 2);
  }
  if (fallOn) {
    int cx = C4_X + (fallCell % C4_COLS) * C4_S + 2;
    int mark = tbB[fallCell];
    if (mark == tbMine) disc(cx, (int)fallY, 2);
    else circle(cx, (int)fallY, 2);
  }
  bool myTurn = tbPh == TB_PLAY && tbTurn == tbMine;
  if (myTurn && blink(300)) {                           // Pfeil über der gewählten Spalte
    int cx = C4_X + tbCur * C4_S + 2;
    hline(cx - 2, 2, 5);
    hline(cx - 1, 3, 3);
    pixel(cx, 4);
  }
  font(FONT_SMALL);
  disc(42, 4, 2);
  txt(48, 7, "YOU");
  if (tbPh == TB_PLAY) {
    txt(40, 18, myTurn ? "YOUR GO" : "WAIT...");
    if (myTurn) {
      txt(40, 30, "TAP=NEXT");
      txt(40, 37, "HOLD=SET");
    }
  }
}

void tbDraw() {
  if (tbPh == TB_START) {
    font(FONT_MID);
    txtC(25, "ASKING...");
    return;
  }
  if (tbPh == TB_OVER) {
    lgResultScreen(tbResult == 3 ? 0 : (tbResult == tbMine ? 1 : -1), "", "");
    return;
  }
  if (lkGame == LG_TTT) tbDrawTtt();
  else tbDrawC4();
}

// ---------------------------------------------------------------------
// Gleichzeitig spielen: DART (3 Pfeile), TAP RACE (5 s tippen), STOP 5.0 (bei 5,00 s stoppen)
// Nach "3, 2, 1" misst jeder selbst und schickt "R<Zahl>". Dart/Tap: mehr ist besser, Stop: weniger Abweichung.
// ---------------------------------------------------------------------

const int SX_START = 0, SX_COUNT = 1, SX_RUN = 2, SX_SENT = 3, SX_RES = 4;
const int SX_NONE = -1;
const int SD_THROWS = 3;

int sxPh = SX_START, sxMine = SX_NONE, sxOpp = SX_NONE;
uint32_t sxAt = 0, sxSentAt = 0;

// Dart
float sdPh = 0, sdLX = 0, sdLY = 0;
int sdStage = 0, sdN = 0, sdTotal = 0, sdLast = 0;
int8_t sdHX[SD_THROWS], sdHY[SD_THROWS];
uint32_t sdResultAt = 0;
// Tap Race
int trTaps = 0;
// Stop 5.0
int spShown = 0;

int sxCmp() {
  if (sxMine == sxOpp) return 0;
  bool lowerWins = lkGame == LG_STOP;
  return ((sxMine < sxOpp) == lowerWins) ? 1 : -1;
}

void sxCheck() {
  if (sxPh != SX_SENT || sxMine < 0 || sxOpp < 0) return;
  sxPh = SX_RES;
  int c = sxCmp();
  if (c > 0) lgWins[lkGame]++;
  else if (c < 0) lgLosses[lkGame]++;
}

void sxFinish(int v) {
  char t[12];
  sxMine = v;
  sxPh = SX_SENT;
  sxSentAt = millis();
  snprintf(t, sizeof(t), "R%d", v);
  linkSendGame(t);
  sxCheck();
  blockButton(0);
}

void sxBegin() {
  lkState = LS_PLAY;
  sxMine = SX_NONE;
  sxOpp = SX_NONE;
  sxPh = SX_COUNT;
  sxAt = millis();
  blockButton(0);
}

void sxStart() {
  lkState = LS_PLAY;
  sxPh = SX_START;
  sxMine = SX_NONE;
  sxOpp = SX_NONE;
  linkSendGame("S");
  blockButton(0);
}

bool sxAccept(const char* t) {
  if (t[0] == 'S') {
    if (lkState == LS_MENU || lkState == LS_GAMES) return true;
    if (lkState == LS_PLAY && (sxPh == SX_RES || sxPh == SX_SENT)) return true;
    if (lkState == LS_PLAY && sxPh == SX_START && memcmp(lkMyMac, lkPeer, 6) > 0) {
      lkPending = false;
      return true;
    }
    return false;
  }
  if (t[0] == 'R') return lkState == LS_PLAY && sxPh != SX_START;
  return false;
}

void sxPacket(const char* t) {
  if (t[0] == 'S') {
    sxBegin();
  } else {
    sxOpp = atoi(t + 1);
    sxCheck();
  }
}

void sxAck() {
  if (sxPh == SX_START) sxBegin();
}

// --- Start der eigentlichen Runde: Spiel vorbereiten
void sxRunInit() {
  if (lkGame == LG_DART) {
    sdN = 0;
    sdTotal = 0;
    sdLast = 0;
    sdStage = 0;
    sdPh = random(0, 628) / 100.0f;
  } else if (lkGame == LG_TAP) {
    trTaps = 0;
  } else {
    spShown = 0;
  }
}

// --- Eine Runde rechnen. Rückgabe: Ergebnis (>= 0) oder -1 solange das Spiel noch läuft
int sxRunStep(float dt) {
  uint32_t now = millis();
  if (lkGame == LG_DART) {
    if (sdStage == 2) {
      if (now - sdResultAt > 900) {
        if (sdN >= SD_THROWS) return sdTotal;
        sdStage = 0;
        sdPh = random(0, 628) / 100.0f;
      }
      return -1;
    }
    sdPh += (1.6f + sdN * 0.3f) * dt;
    if (btn.pressed) {
      if (sdStage == 0) {
        sdLX = DT_CX + sinf(sdPh) * 26.0f;
        sdStage = 1;
        sdPh = random(0, 628) / 100.0f;
      } else {
        sdLY = DT_CY + sinf(sdPh) * 20.0f;
        sdLast = dtScoreAt(sdLX, sdLY);
        sdTotal += sdLast;
        sdHX[sdN] = (int8_t)lroundf(sdLX);
        sdHY[sdN] = (int8_t)lroundf(sdLY);
        sdN++;
        sdStage = 2;
        sdResultAt = now;
        if (sdLast >= 30) screenFlash(60);
      }
    }
    return -1;
  }
  if (lkGame == LG_TAP) {
    if (btn.pressed) trTaps++;
    if (now - sxAt >= 5000) return trTaps;
    return -1;
  }
  // STOP 5.0
  uint32_t t = now - sxAt;
  spShown = (int)t;
  if (btn.pressed) {
    int dev = abs((int)t - 5000);
    return dev > 9999 ? 9999 : dev;
  }
  if (t > 9000) return 9999;
  return -1;
}

void sxUpdate(float dt) {
  uint32_t now = millis();
  if (sxPh == SX_START) {
    if (!lkPending) {
      linkToGames("NO REPLY");
    } else if (btn.tap || btn.longPress) {
      blockButton(0);
      lkPending = false;
      linkToGames(NULL);
    }
  } else if (sxPh == SX_COUNT) {
    if (now - sxAt >= 3000) {
      sxPh = SX_RUN;
      sxAt = now;
      sxRunInit();
      blockButton(0);
    }
  } else if (sxPh == SX_RUN) {
    int v = sxRunStep(dt);
    if (v >= 0) sxFinish(v);
  } else if (sxPh == SX_SENT) {
    if (now - sxSentAt > 40000UL) linkToGames("NO REPLY");
  } else {
    if (btn.longPress) {
      blockButton(0);
      linkToGames(NULL);
    } else if (btn.tap && !lkPending) {
      sxStart();
    }
  }
}

void sxValueText(const char* who, int v, char* out, int n) {
  bool me = who[0] == 'M';
  if (lkGame == LG_STOP) snprintf(out, n, tr(me ? "ME %d MS" : "HIM %d MS"), v);
  else snprintf(out, n, tr(me ? "ME %d" : "HIM %d"), v);
}

void sxDrawRun() {
  char b[24];
  uint32_t now = millis();
  if (lkGame == LG_DART) {
    for (int i = 0; i < 5; i++) circle(DT_CX, DT_CY, DT_RINGS[i]);
    disc(DT_CX, DT_CY, 1);
    for (int i = 0; i < sdN; i++) {
      pixel(sdHX[i], sdHY[i]);
      pixel(sdHX[i] - 1, sdHY[i]);
      pixel(sdHX[i] + 1, sdHY[i]);
      pixel(sdHX[i], sdHY[i] - 1);
      pixel(sdHX[i], sdHY[i] + 1);
    }
    if (sdStage == 0) {
      vline((int)lroundf(DT_CX + sinf(sdPh) * 26.0f), 0, 40);
    } else if (sdStage == 1) {
      int lx = (int)lroundf(sdLX);
      for (int y = 0; y < 40; y += 3) pixel(lx, y);
      hline(0, (int)lroundf(DT_CY + sinf(sdPh) * 20.0f), 72);
    }
    font(FONT_SMALL);
    snprintf(b, sizeof(b), "%d", sdTotal);
    txt(1, 6, b);
    snprintf(b, sizeof(b), "%d/%d", sdN, SD_THROWS);
    txtBoxR(6, b);
    if (sdStage == 2) {
      snprintf(b, sizeof(b), "+%d", sdLast);
      font(FONT_BIG);
      txtBoxC(24, sdLast > 0 ? b : "MISS");
    }
  } else if (lkGame == LG_TAP) {
    font(FONT_SMALL);
    txtC(8, "TAP!");
    font(FONT_BIG);
    snprintf(b, sizeof(b), "%d", trTaps);
    txtC(27, b);
    int left = 5000 - (int)(now - sxAt);
    if (left < 0) left = 0;
    box(0, 35, left * W / 5000, 4);
  } else {
    font(FONT_SMALL);
    txtC(8, "STOP AT 5.00");
    font(FONT_BIG);
    if (spShown < 2000) snprintf(b, sizeof(b), "%d.%02d", spShown / 1000, (spShown % 1000) / 10);
    else strcpy(b, blink(400) ? "?.??" : "");
    txtC(28, b);
  }
}

void sxDraw() {
  char b[24];
  if (sxPh == SX_START) {
    font(FONT_MID);
    txtC(25, "ASKING...");
    return;
  }
  if (sxPh == SX_COUNT) {
    int n = 3 - (int)((millis() - sxAt) / 1000);
    if (n < 1) n = 1;
    font(FONT_SMALL);
    txtC(8, LG[lkGame].name);
    hline(0, 10, W);
    font(FONT_BIG);
    snprintf(b, sizeof(b), "%d", n);
    txtC(31, b);
    return;
  }
  if (sxPh == SX_RUN) {
    sxDrawRun();
    return;
  }
  if (sxPh == SX_SENT) {
    sxValueText("ME", sxMine, b, sizeof(b));
    font(FONT_MID);
    txtC(20, b);
    font(FONT_SMALL);
    txtC(33, "WAITING...");
    return;
  }
  char m[24], h[24];
  sxValueText("ME", sxMine, m, sizeof(m));
  sxValueText("HIM", sxOpp, h, sizeof(h));
  lgResultScreen(sxCmp(), m, h);
}

// ---------------------------------------------------------------------
// PONG (Echtzeit). Host = Gerät mit der höheren MAC-Adresse. Jeder steuert seinen Schläger (Halten = hoch,
// Loslassen = runter). Der Host rechnet den Ball und schickt den Stand ohne Bestätigung. Auf dem Gast ist das
// Bild gespiegelt, damit der eigene Schläger auch dort links steht. Wer zuerst LP_WIN Punkte hat, gewinnt.
// ---------------------------------------------------------------------

const int LP_START = 0, LP_PLAY = 1, LP_OVER = 2;
const int LP_WIN = 5;

int lpPh = LP_START;
bool lpHost = false, lpCounted = false;
float lpMyY = 15, lpOppY = 15;
float lpBX = 36, lpBY = 19, lpVX = 0, lpVY = 0, lpSpeed = 52, lpServeT = 0;   // Host
float lpRBX = 36, lpRBY = 19, lpDX = 36, lpDY = 19;                            // Gast: empfangen / gezeichnet
int lpA = 0, lpB = 0;                      // Punkte: A = Host, B = Gast
uint32_t lpSendAt = 0;

int lpMyScore() { return lpHost ? lpA : lpB; }
int lpOppScore() { return lpHost ? lpB : lpA; }

void lpServe(int dir) {
  lpBX = 36;
  lpBY = 19;
  lpSpeed = PG_SERVE;
  float a = ((int)random(0, 81) - 40) / 100.0f;
  lpVX = dir * lpSpeed * cosf(a);
  lpVY = lpSpeed * sinf(a);
  lpServeT = 0.8f;
}

void lpBegin() {
  lkState = LS_PLAY;
  lpHost = memcmp(lkMyMac, lkPeer, 6) > 0;
  lpPh = LP_PLAY;
  lpA = 0;
  lpB = 0;
  lpMyY = 15;
  lpOppY = 15;
  lpRBX = lpDX = 36;
  lpRBY = lpDY = 19;
  lpCounted = false;
  lpSendAt = 0;
  if (lpHost) lpServe(random(0, 2) ? 1 : -1);
  else lpServeT = 0;
  blockButton(0);
}

void lpEnd() {
  if (lpPh == LP_OVER) return;
  lpPh = LP_OVER;
  if (!lpCounted) {
    lpCounted = true;
    if (lpMyScore() > lpOppScore()) lgWins[LG_PONG]++;
    else lgLosses[LG_PONG]++;
  }
  screenFlash(100);
  blockButton(0);
  lpSendAt = 0;
}

void lpStart() {
  lkState = LS_PLAY;
  lpPh = LP_START;
  linkSendGame("S");
  blockButton(0);
}

bool lpAccept(const char* t) {
  if (t[0] != 'S') return false;
  if (lkState == LS_MENU || lkState == LS_GAMES) return true;
  if (lkState == LS_PLAY && lpPh == LP_OVER) return true;
  if (lkState == LS_PLAY && lpPh == LP_START && memcmp(lkMyMac, lkPeer, 6) > 0) {
    lkPending = false;
    return true;
  }
  return false;
}

void lpPacket(const char* t) {
  if (t[0] == 'S') lpBegin();
}

void lpAck() {
  if (lpPh == LP_START) lpBegin();
}

// Paket ohne Bestätigung vom Partner (Funktyp LK_STREAM, Aufruf aus m6_link.ino)
void pongStream(const char* t) {
  if (t[0] == 'P') {
    if (lpHost && lpPh != LP_START) lpOppY = clampf((float)atoi(t + 1), 0.0f, 30.0f);
    return;
  }
  if (t[0] == 'B' && !lpHost && lpPh == LP_PLAY) {
    int bx, by, hy, a, b;
    if (sscanf(t + 1, "%d,%d,%d,%d,%d", &bx, &by, &hy, &a, &b) == 5) {
      lpRBX = (float)bx;
      lpRBY = (float)by;
      lpOppY = (float)hy;
      lpA = a;
      lpB = b;
      if (a >= LP_WIN || b >= LP_WIN) lpEnd();
    }
  }
}

void lpHit(bool left) {
  float py = left ? lpMyY : lpOppY;
  float off = ((lpBY + 1.0f) - (py + PG_PH / 2.0f)) / (PG_PH / 2.0f);
  off = clampf(off, -1.0f, 1.0f);
  lpSpeed = fminf(lpSpeed + 4.0f, PG_MAXV);
  float a = off * 0.9f;
  lpVX = (left ? 1.0f : -1.0f) * lpSpeed * cosf(a);
  lpVY = lpSpeed * sinf(a);
  lpBX = left ? 6 : 64;
}

void lpHostStep(float dt) {
  if (lpServeT > 0) {
    lpServeT -= dt;
    return;
  }
  lpBX += lpVX * dt;
  lpBY += lpVY * dt;
  if (lpBY < 0) {
    lpBY = 0;
    lpVY = fabsf(lpVY);
  }
  if (lpBY > 38) {
    lpBY = 38;
    lpVY = -fabsf(lpVY);
  }
  if (lpVX < 0 && lpBX <= 5.0f && lpBX >= 1.0f && lpBY + 2 >= lpMyY && lpBY <= lpMyY + PG_PH) lpHit(true);
  if (lpVX > 0 && lpBX + 2 >= 67.0f && lpBX + 2 <= 71.0f && lpBY + 2 >= lpOppY && lpBY <= lpOppY + PG_PH) lpHit(false);
  if (lpBX < -3) {
    lpB++;
    if (lpB >= LP_WIN) lpEnd();
    else lpServe(-1);
  } else if (lpBX > 74) {
    lpA++;
    if (lpA >= LP_WIN) lpEnd();
    else lpServe(1);
  }
}

void lpUpdate(float dt) {
  uint32_t now = millis();
  if (lpPh == LP_START) {
    if (!lkPending) {
      linkToGames("NO REPLY");
    } else if (btn.tap || btn.longPress) {
      blockButton(0);
      lkPending = false;
      linkToGames(NULL);
    }
    return;
  }
  char t[24];
  if (lpPh == LP_OVER) {
    if (lpHost && now - lpSendAt >= 100) {              // Endstand weiter melden, damit der Gast ihn sicher bekommt
      lpSendAt = now;
      snprintf(t, sizeof(t), "B%d,%d,%d,%d,%d", (int)lpBX, (int)lpBY, (int)lpMyY, lpA, lpB);
      linkSendStream(t);
    }
    if (btn.longPress) {
      blockButton(0);
      linkToGames(NULL);
    } else if (btn.tap && !lkPending) {
      lpStart();
    }
    return;
  }
  lpMyY += (held() ? -PG_SPEED : PG_SPEED) * dt;
  lpMyY = clampf(lpMyY, 0.0f, 40.0f - PG_PH);
  if (lpHost) {
    lpHostStep(dt);
    if (lpPh == LP_PLAY && now - lpSendAt >= 33) {
      lpSendAt = now;
      snprintf(t, sizeof(t), "B%d,%d,%d,%d,%d", (int)lpBX, (int)lpBY, (int)lpMyY, lpA, lpB);
      linkSendStream(t);
    }
  } else {
    lpDX += (lpRBX - lpDX) * 0.5f;                       // Ball weich nachziehen
    lpDY += (lpRBY - lpDY) * 0.5f;
    if (now - lpSendAt >= 33) {
      lpSendAt = now;
      snprintf(t, sizeof(t), "P%d", (int)lpMyY);
      linkSendStream(t);
    }
  }
}

void lpDraw() {
  char b[20];
  if (lpPh == LP_START) {
    font(FONT_MID);
    txtC(25, "ASKING...");
    return;
  }
  if (lpPh == LP_OVER) {
    int cmp = lpMyScore() > lpOppScore() ? 1 : -1;
    snprintf(b, sizeof(b), "%d : %d", lpMyScore(), lpOppScore());
    lgResultScreen(cmp, b, "");
    return;
  }
  for (int y = 0; y < 40; y += 4) vline(36, y, 2);
  box(3, (int)lpMyY, 2, (int)PG_PH);
  box(67, (int)lpOppY, 2, (int)PG_PH);
  if (lpHost) box((int)lpBX, (int)lpBY, 2, 2);
  else box(70 - (int)lpDX, (int)lpDY, 2, 2);          // Gast: Bild gespiegelt
  font(FONT_BIG);
  snprintf(b, sizeof(b), "%d", lpMyScore());
  txt(22, 10, b);
  snprintf(b, sizeof(b), "%d", lpOppScore());
  txt(43, 10, b);
}

// ---------------------------------------------------------------------
// Vorschaubilder für die Spieleliste (nur bis y = 35)
// ---------------------------------------------------------------------

void iconC4(int ox) {
  frame(ox + 17, 4, 38, 31);
  static const uint8_t P[5][6] = {{0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0}, {0, 0, 0, 1, 0, 0}, {0, 0, 2, 2, 1, 0}, {0, 1, 2, 1, 2, 2}};
  for (int r = 0; r < 5; r++) {
    for (int c = 0; c < 6; c++) {
      int v = P[r][c];
      int cx = ox + 20 + c * 6, cy = 8 + r * 6;
      if (v == 1) disc(cx, cy, 2);
      else if (v == 2) circle(cx, cy, 2);
    }
  }
  int k = (int)((millis() / 70) % 22);                  // fallender Stein in Spalte 4
  if (k < 14) disc(ox + 20 + 3 * 6, 6 + k * 2 > 20 ? 20 : 6 + k * 2, 2);
}

void iconTap(int ox) {
  bool down = (millis() / 220) % 2 == 0;
  circle(ox + 36, 18, 11);
  if (down) disc(ox + 36, 18, 7);
  else circle(ox + 36, 18, 6);
  if (down) {
    line(ox + 20, 8, ox + 23, 11);
    line(ox + 52, 8, ox + 49, 11);
    line(ox + 18, 18, ox + 22, 18);
    line(ox + 50, 18, ox + 54, 18);
  }
}

void iconStop5(int ox) {
  circle(ox + 36, 20, 12);
  box(ox + 33, 4, 6, 3);
  float a = millis() / 600.0f;
  line(ox + 36, 20, ox + 36 + (int)lroundf(sinf(a) * 9), 20 - (int)lroundf(cosf(a) * 9));
  disc(ox + 36, 20, 1);
  for (int i = 0; i < 4; i++) {
    float t = i * 1.5708f;
    pixel(ox + 36 + (int)lroundf(sinf(t) * 10), 20 - (int)lroundf(cosf(t) * 10));
  }
}
