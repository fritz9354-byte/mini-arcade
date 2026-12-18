// =====================================================================
// SPIELE ZU ZWEIT (über LINK, Funk und Menü: m6_link.ino)
//
// Jedes Spiel hat einen Eintrag in LG[] (Typ LinkGameDef in mini-arcade.ino):
//   icon      Vorschaubild, nur bis y = 35 (Beschriftung und Punkte zeichnet das Menü)
//   start     ich fange an und schicke dem Partner den Start (linkSendGame)
//   update    jeden Frame, solange das Spiel läuft (Zustand LS_PLAY)
//   draw      Bildschirm (display.clearBuffer ist schon passiert)
//   accept    darf dieses Paket vom Partner jetzt angenommen werden? (sonst keine Bestätigung)
//   onPacket  neues Paket (Doppelte werden vorher aussortiert)
//   onAck     mein Paket wurde bestätigt
// Neues Spiel: Funktionen hier schreiben, in LG[] eintragen, LG_COUNT in mini-arcade.ino erhöhen.
// Ende eines Spiels: linkToGames("...") bringt beide zurück zur Spieleliste.
// Siege/Niederlagen: lgWins[Nr], lgLosses[Nr] (gelten nur für die laufende Verbindung).
// =====================================================================

// ---------------------------------------------------------------------
// 0: Western-Duell: nach einer zufälligen Pause kommt FIRE, wer schneller drückt, gewinnt.
// Wer zu früh drückt, verliert. Jeder misst selbst und schickt seine Zeit.
// Pakete: "S<ms>" Start (Wartezeit), "R<ms>" Ergebnis, "RF" zu früh.
// ---------------------------------------------------------------------

void iconDuel(int ox) {
  uint32_t t = millis() % 1600;
  for (int s = 0; s < 2; s++) {
    int x = s == 0 ? ox + 14 : ox + 58;
    int d = s == 0 ? 1 : -1;
    circle(x, 12, 2);
    vline(x, 15, 8);
    line(x, 23, x - 3, 28);
    line(x, 23, x + 3, 28);
    hline(d > 0 ? x : x - 6, 18, 7);
  }
  if (t < 800) {
    for (int i = 0; i < (int)(t / 270) + 1; i++) pixel(ox + 32 + i * 4, 10);
  } else if (t < 1300) {
    box(ox + 22 + (int)((t - 800) * 28 / 500), 17, 3, 2);
  }
}

bool duInvited = false;      // true = ich wurde zum Duell eingeladen (nur dieses Geraet startet neue Runden)

void duelRun(uint32_t delayMs) {
  lkState = LS_PLAY;
  duPhase = DP_WAIT;
  duMine = DU_NONE;
  duOpp = DU_NONE;
  duGoAt = millis() + delayMs;
  blockButton(0);
}

void duelRound() {
  uint32_t d = random(2000, 6001);
  char t[12];
  snprintf(t, sizeof(t), "S%lu", (unsigned long)d);
  lkState = LS_PLAY;
  duPhase = DP_START;
  duMine = DU_NONE;
  duOpp = DU_NONE;
  duGoAt = d;
  linkSendGame(t);
}

void duelStart() {                                     // erste Runde: ich habe eingeladen
  duInvited = false;
  duelRound();
}

void duelCheck() {
  if (duPhase != DP_SENT || duMine == DU_NONE || duOpp == DU_NONE) return;
  duPhase = DP_RESULT;
  if (duMine == DU_FALSE && duOpp == DU_FALSE) return;
  if (duOpp == DU_FALSE || (duMine != DU_FALSE && duMine < duOpp)) lgWins[0]++;
  else if (duMine == DU_FALSE || duMine > duOpp) lgLosses[0]++;
}

void duelFinish(int ms) {
  char t[12];
  duMine = ms;
  duPhase = DP_SENT;
  duSentAt = millis();
  if (ms == DU_FALSE) strcpy(t, "RF");
  else snprintf(t, sizeof(t), "R%d", ms);
  linkSendGame(t);
  duelCheck();
  blockButton(0);
}

bool duelAccept(const char* text) {
  char c = text[0];
  if (c == 'S') {
    if (lkState == LS_MENU || lkState == LS_GAMES) return true;
    if (lkState == LS_PLAY && (duPhase == DP_RESULT || duPhase == DP_SENT)) return true;
    if (lkState == LS_PLAY && duPhase == DP_START && memcmp(lkMyMac, lkPeer, 6) > 0) {
      lkPending = false;                             // beide starten zugleich: die höhere Adresse folgt
      return true;
    }
    return false;
  }
  if (c == 'R') return lkState == LS_PLAY && duPhase != DP_START;
  return false;
}

void duelPacket(const char* text) {
  if (text[0] == 'S') {
    if (lkState != LS_PLAY) duInvited = true;            // erste Runde vom anderen: ich bin eingeladen
    duelRun((uint32_t)atol(text + 1));
  } else {
    duOpp = text[1] == 'F' ? DU_FALSE : atoi(text + 1);
    duelCheck();
  }
}

void duelAck() {
  if (duPhase == DP_START) duelRun(duGoAt);
}

void duelUpdate(float dt) {
  uint32_t now = millis();
  if (duPhase == DP_START) {
    if (!lkPending) {                                // keine Antwort
      linkToGames("NO REPLY");
    } else if (btn.tap || btn.longPress) {
      blockButton(0);
      lkPending = false;
      linkToGames(NULL);
    }
  } else if (duPhase == DP_WAIT) {
    if (btn.pressed) duelFinish(DU_FALSE);
    else if ((int32_t)(now - duGoAt) >= 0) {
      duPhase = DP_FIRE;
      screenFlash(120);
    }
  } else if (duPhase == DP_FIRE) {
    if (btn.pressed) duelFinish(clampi((int)(now - duGoAt), 1, 9999));
    else if (now - duGoAt > 3000) duelFinish(9999);
  } else if (duPhase == DP_SENT) {
    if (now - duSentAt > 8000) linkToGames("NO REPLY");
  } else {
    if (btn.longPress) {
      blockButton(0);
      linkToGames(NULL);
    } else if (btn.tap && !lkPending && duInvited) {
      duelRound();
    }
  }
}

void duelDraw() {
  char buf[24];
  if (duPhase == DP_FIRE) {
    box(0, 0, W, H);
    color(0);
    font(FONT_BIG);
    txtC(24, "FIRE!");
    color(1);
    return;
  }
  font(FONT_SMALL);
  snprintf(buf, sizeof(buf), tr("DUEL %d:%d"), lgWins[0], lgLosses[0]);
  txtC(7, buf);
  hline(0, 9, W);
  if (duPhase == DP_START) {
    font(FONT_MID);
    txtC(25, "ASKING...");
  } else if (duPhase == DP_WAIT) {
    font(FONT_BIG);
    txtC(23, "READY");
    font(FONT_SMALL);
    txtC(34, "WAIT FOR FIRE");
  } else if (duPhase == DP_SENT) {
    font(FONT_MID);
    if (duMine == DU_FALSE) strcpy(buf, tr("TOO EARLY!"));
    else snprintf(buf, sizeof(buf), "%d MS", duMine);
    txtC(22, buf);
    font(FONT_SMALL);
    txtC(33, "WAITING...");
  } else {
    bool draw = duMine == duOpp && duMine == DU_FALSE;
    bool win = !draw && (duOpp == DU_FALSE || (duMine != DU_FALSE && duMine < duOpp));
    if (duMine != DU_FALSE && duMine == duOpp) draw = true;
    font(FONT_BIG);
    txtC(19, draw ? "DRAW" : (win ? "YOU WIN!" : "YOU LOSE"));
    font(FONT_SMALL);
    if (duMine == DU_FALSE) strcpy(buf, tr("ME TOO EARLY"));
    else snprintf(buf, sizeof(buf), tr("ME %d MS"), duMine);
    txtC(26, buf);
    if (duOpp == DU_FALSE) strcpy(buf, tr("HIM TOO EARLY"));
    else snprintf(buf, sizeof(buf), tr("HIM %d MS"), duOpp);
    txtC(32, buf);
    txtC(38, duInvited ? "TAP = AGAIN" : "WAITING...");
  }
}

// ---------------------------------------------------------------------
// Tabelle der Spiele (Reihenfolge = Reihenfolge im Menü, Nummer = Index)
// ---------------------------------------------------------------------

const LinkGameDef LG[] = {
  {"DUEL", iconDuel, duelStart, duelUpdate, duelDraw, duelAccept, duelPacket, duelAck},
  {"TIC TAC TOE", iconTtt, tbStart, tbUpdate, tbDraw, tbAccept, tbPacket, tbAck},
  {"FOUR IN A ROW", iconC4, tbStart, tbUpdate, tbDraw, tbAccept, tbPacket, tbAck},
  {"DART", iconDart, sxStart, sxUpdate, sxDraw, sxAccept, sxPacket, sxAck},
  {"TAP RACE", iconTap, sxStart, sxUpdate, sxDraw, sxAccept, sxPacket, sxAck},
  {"STOP 5.0", iconStop5, sxStart, sxUpdate, sxDraw, sxAccept, sxPacket, sxAck},
  {"PONG", iconPong, lpStart, lpUpdate, lpDraw, lpAccept, lpPacket, lpAck},
  {"HANGMAN", iconHangman2, hgStart, hgUpdate, hgDraw, hgAccept, hgPacket, hgAck},
};

static_assert(sizeof(LG) / sizeof(LG[0]) == LG_COUNT, "LG_COUNT in mini-arcade.ino passt nicht zu LG[]");
