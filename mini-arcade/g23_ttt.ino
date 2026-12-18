// =====================================================================
// TIC-TAC-TOE
// Gegen den Bot oder zu zweit auf einem Gerät (abwechselnd).
// Vor dem Start: Tippen = Modus wechseln, Halten = los.
// Im Spiel: Tippen = nächstes freies Feld, Halten = Zeichen setzen.
// Der Bot spielt meist klug, macht aber ab und zu Fehler.
// Rekord = Anzahl Siege gegen den Bot.
// =====================================================================

const int TT_X0 = 3;                 // linke Kante des Spielfelds
const int TT_Y0 = 2;
const int TT_C = 12;                 // Feldgröße
const int TT_SMART = 78;             // Wahrscheinlichkeit (%), dass der Bot klug zieht

int8_t ttB[9];
bool ttTwo = false, ttBotFirst = false, ttPlayerWon = false;
int ttCur = 0, ttTurn = 1, ttResult = 0, ttBotMark = 2;
uint32_t ttBotAt = 0;

int ttWinner(const int8_t* b) {
  static const uint8_t L[8][3] = {{0, 1, 2}, {3, 4, 5}, {6, 7, 8}, {0, 3, 6}, {1, 4, 7}, {2, 5, 8}, {0, 4, 8}, {2, 4, 6}};
  for (int i = 0; i < 8; i++) {
    int a = b[L[i][0]];
    if (a != 0 && a == b[L[i][1]] && a == b[L[i][2]]) return a;
  }
  return 0;
}

bool ttFull(const int8_t* b) {
  for (int i = 0; i < 9; i++) if (b[i] == 0) return false;
  return true;
}

// Ergebnis für Spieler "me", wenn "turn" am Zug ist: 1 gewinnt, 0 remis, -1 verliert
int ttMinimax(int8_t* b, int turn, int me) {
  int w = ttWinner(b);
  if (w) return w == me ? 1 : -1;
  if (ttFull(b)) return 0;
  int best = turn == me ? -2 : 2;
  for (int i = 0; i < 9; i++) {
    if (b[i] != 0) continue;
    b[i] = turn;
    int v = ttMinimax(b, 3 - turn, me);
    b[i] = 0;
    if (turn == me ? v > best : v < best) best = v;
  }
  return best;
}

int ttNextFree(int from) {
  for (int k = 1; k <= 9; k++) {
    int i = (from + k) % 9;
    if (ttB[i] == 0) return i;
  }
  return from;
}

int ttBotMove() {
  int cand[9], n = 0;
  if (random(0, 100) < TT_SMART) {
    int best = -2;
    for (int i = 0; i < 9; i++) {
      if (ttB[i] != 0) continue;
      ttB[i] = ttBotMark;
      int v = ttMinimax(ttB, 3 - ttBotMark, ttBotMark);
      ttB[i] = 0;
      if (v > best) {
        best = v;
        n = 0;
      }
      if (v == best) cand[n++] = i;
    }
  } else {
    for (int i = 0; i < 9; i++) if (ttB[i] == 0) cand[n++] = i;
  }
  return cand[random(0, n)];
}

void ttStart() {
  for (int i = 0; i < 9; i++) ttB[i] = 0;
  ttResult = 0;
  ttTurn = 1;
  ttCur = 4;
  ttPlayerWon = false;
  setPhase(PH_READY);
}

void ttBegin() {
  ttBotFirst = !ttTwo && random(0, 2);
  ttBotMark = ttBotFirst ? 1 : 2;
  ttTurn = 1;
  ttCur = 4;
  ttBotAt = millis() + 600;
  setPhase(PH_PLAY);
}

void ttPlace(int cell) {
  ttB[cell] = ttTurn;
  int w = ttWinner(ttB);
  if (w) {
    ttResult = w;
  } else if (ttFull(ttB)) {
    ttResult = 3;
  } else {
    ttTurn = 3 - ttTurn;
    ttCur = ttNextFree(cell);
    ttBotAt = millis() + 600;
    return;
  }
  ttPlayerWon = !ttTwo && ttResult != 3 && ttResult != ttBotMark;
  if (ttPlayerWon) {
    bestTtt++;
    prefs.putInt("ttW", bestTtt);
  }
  screenFlash(100);
  blockButton(0);
  setPhase(PH_DEAD);
}

void ttUpdate(float dt) {
  (void)dt;
  if (phase == PH_DEAD) {
    if (phaseMs() > 1100) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      ttStart();
    }
    return;
  }
  if (phase == PH_READY) {
    if (btn.tap) ttTwo = !ttTwo;
    if (btn.longPress) {
      blockButton(0);
      ttBegin();
    }
    return;
  }

  if (!ttTwo && ttTurn == ttBotMark) {
    if ((int32_t)(millis() - ttBotAt) >= 0) ttPlace(ttBotMove());
    return;
  }
  if (btn.tap) ttCur = ttNextFree(ttCur);
  if (btn.longPress) {
    blockButton(0);
    ttPlace(ttCur);
  }
}

void ttDrawMark(int cell, int mark) {
  int cx = TT_X0 + (cell % 3) * TT_C + TT_C / 2;
  int cy = TT_Y0 + (cell / 3) * TT_C + TT_C / 2;
  if (mark == 1) {
    line(cx - 3, cy - 3, cx + 3, cy + 3);
    line(cx - 3, cy + 3, cx + 3, cy - 3);
  } else {
    circle(cx, cy, 3);
  }
}

void ttDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    const char* title;
    if (ttResult == 3) title = "DRAW";
    else if (ttTwo) title = ttResult == 1 ? "X WINS" : "O WINS";
    else title = ttPlayerWon ? "YOU WIN!" : "BOT WINS";
    snprintf(buf, sizeof(buf), "%s", tr(ttTwo ? "2 PLAYERS" : "VS BOT"));
    snprintf(b2, sizeof(b2), tr("WINS %d"), bestTtt);
    drawOverScreen(title, buf, b2, ttPlayerWon, ttPlayerWon ? 2 : 0);
    return;
  }

  display.clearBuffer();
  vline(TT_X0 + TT_C, TT_Y0, 3 * TT_C);
  vline(TT_X0 + 2 * TT_C, TT_Y0, 3 * TT_C);
  hline(TT_X0, TT_Y0 + TT_C, 3 * TT_C);
  hline(TT_X0, TT_Y0 + 2 * TT_C, 3 * TT_C);
  for (int i = 0; i < 9; i++) if (ttB[i]) ttDrawMark(i, ttB[i]);

  if (phase == PH_PLAY && !(ttTwo == false && ttTurn == ttBotMark) && blink(300)) {
    frame(TT_X0 + (ttCur % 3) * TT_C + 1, TT_Y0 + (ttCur / 3) * TT_C + 1, TT_C - 1, TT_C - 1);
  }

  font(FONT_SMALL);
  if (phase == PH_READY) {
    txt(44, 8, ttTwo ? "2 PLAYERS" : "VS BOT");
    txt(44, 20, "TAP=MODE");
    txt(44, 28, "HOLD=GO");
  } else if (phase == PH_PLAY) {
    if (ttTwo) {
      txt(44, 8, ttTurn == 1 ? "X TURN" : "O TURN");
    } else {
      txt(44, 8, ttTurn == ttBotMark ? "BOT..." : "YOUR TURN");
      txt(44, 16, ttBotMark == 2 ? "YOU = X" : "YOU = O");
    }
    txt(44, 28, "TAP=NEXT");
    txt(44, 36, "HOLD=SET");
  }
  present();
}
