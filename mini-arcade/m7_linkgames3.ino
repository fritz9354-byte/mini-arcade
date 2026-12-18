// =====================================================================
// SPIELE ZU ZWEIT, Teil 3: 7 HANGMAN (einer tippt ein Wort, der andere rät)
// Wort bis 12 Buchstaben (A-Z), 6 Fehler. Nach jeder Runde tauschen die Rollen.
// Pakete (nach der Spiel-Ziffer): "S1" = der Sender tippt das Wort, "S0" = der Empfänger tippt,
//   "W<WORT>" = das Wort (vom Tipper an den Rater), "G<Buchstabe>" = Rater rät, "X" = Tipper bricht ab.
// Der Tipper benutzt die normale Tastatur (m6_keys.ino, KT_HANG), danach ruft keysFinish() hgWordDone() auf.
// =====================================================================

const int LG_HANG = 7;
const int HG_START = 0, HG_TYPE = 1, HG_WAIT = 2, HG_GUESS = 3, HG_OVER = 4;
const int HG_LEN = 12, HG_MAX_MISS = 6;

int hgPh = HG_START;
bool hgTyper = false;               // true = ich habe das Wort getippt
char hgWord[HG_LEN + 1] = "";
bool hgUsed[26];
int hgSel = 0, hgMiss = 0;
bool hgSolvedFlag = false;          // Runde zu Ende: Wort gefunden (sonst gehängt)
bool hgAcked = false;               // Tipper: das Wort ist angekommen
uint32_t hgWaitAt = 0;

void iconHangman2(int ox) {
  int step = (int)((millis() / 500) % 9);               // 0..6 Teile, dann kurz alles, dann leer
  int m = step > 6 ? 6 : step;
  hline(ox + 18, 33, 22);
  vline(ox + 22, 4, 29);
  hline(ox + 22, 4, 14);
  vline(ox + 36, 4, 4);
  if (m >= 1) circle(ox + 36, 11, 3);
  if (m >= 2) vline(ox + 36, 14, 9);
  if (m >= 3) line(ox + 36, 16, ox + 32, 21);
  if (m >= 4) line(ox + 36, 16, ox + 40, 21);
  if (m >= 5) line(ox + 36, 23, ox + 32, 30);
  if (m >= 6) line(ox + 36, 23, ox + 40, 30);
  for (int i = 0; i < 4; i++) hline(ox + 46 + i * 6, 30, 4);
  if (step >= 3) {
    font(FONT_SMALL);
    txt(ox + 53, 24, "A");
  }
}

bool hgIsSolved() {
  for (const char* p = hgWord; *p; p++) {
    if (!hgUsed[*p - 'A']) return false;
  }
  return true;
}

int hgNextFree(int from) {
  for (int k = 1; k <= 26; k++) {
    int i = (from + k) % 26;
    if (!hgUsed[i]) return i;
  }
  return from;
}

void hgReset() {
  hgWord[0] = 0;
  for (int k = 0; k < 26; k++) hgUsed[k] = false;
  hgSel = 0;
  hgMiss = 0;
  hgSolvedFlag = false;
  hgAcked = false;
}

// Runde beginnen, nachdem klar ist, wer tippt
void hgBegin() {
  hgReset();
  lkState = LS_PLAY;
  hgWaitAt = millis();
  blockButton(0);
  if (hgTyper) {
    hgPh = HG_TYPE;
    keysOpen(KT_HANG, "WORD", "", HG_LEN);
  } else {
    hgPh = HG_WAIT;
  }
}

void hgStartSend(bool iType) {
  hgReset();
  hgTyper = iType;
  lkState = LS_PLAY;
  hgPh = HG_START;
  linkSendGame(iType ? "S1" : "S0");
  blockButton(0);
}

void hgStart() { hgStartSend(true); }

bool hgAccept(const char* t) {
  char c = t[0];
  if (c == 'S') {
    if (lkState == LS_MENU || lkState == LS_GAMES) return true;
    if (lkState == LS_PLAY && hgPh == HG_OVER) return true;
    if (lkState == LS_PLAY && hgPh == HG_START && memcmp(lkMyMac, lkPeer, 6) > 0) {
      lkPending = false;                               // beide starten zugleich: die höhere Adresse folgt
      return true;
    }
    return false;
  }
  if (lkState != LS_PLAY) return false;
  if (c == 'W' || c == 'X') return hgPh == HG_WAIT && !hgTyper;
  if (c == 'G') return hgPh == HG_GUESS && hgTyper;
  return false;
}

// Buchstabe ist geraten worden (von mir oder vom Partner)
void hgApplyGuess(int letter) {
  if (letter < 0 || letter > 25 || hgUsed[letter]) return;
  hgUsed[letter] = true;
  bool hit = false;
  for (const char* p = hgWord; *p; p++) if (*p - 'A' == letter) hit = true;
  if (!hit) hgMiss++;
  bool solved = hgIsSolved();
  if (solved || hgMiss >= HG_MAX_MISS) {
    hgSolvedFlag = solved;
    bool guesserWon = solved;
    bool iWon = hgTyper ? !guesserWon : guesserWon;
    if (iWon) lgWins[LG_HANG]++;
    else lgLosses[LG_HANG]++;
    hgPh = HG_OVER;
    screenFlash(120);
    blockButton(0);
  } else {
    hgSel = hgNextFree(letter);
  }
}

void hgPacket(const char* t) {
  char c = t[0];
  if (c == 'S') {
    hgTyper = t[1] == '0';                             // "S0": ich soll tippen
    hgBegin();
  } else if (c == 'W') {
    hgReset();
    int n = 0;
    for (const char* p = t + 1; *p && n < HG_LEN; p++) {
      if (*p >= 'A' && *p <= 'Z') hgWord[n++] = *p;
    }
    hgWord[n] = 0;
    if (n == 0) {
      linkToGames("CANCELLED");
      return;
    }
    hgPh = HG_GUESS;
    blockButton(0);
  } else if (c == 'X') {
    linkToGames("CANCELLED");
  } else if (c == 'G') {
    hgApplyGuess(t[1] - 'A');
  }
}

void hgAck() {
  if (hgPh == HG_START) hgBegin();
  else if (hgTyper) hgAcked = true;
}

// Die Tastatur ist fertig (keysFinish in m6_keys.ino)
void hgWordDone(const char* raw) {
  mode = MODE_LINK;
  setOrientation(false);
  blockButton(0);
  if (!(linkConnected() && lkState == LS_PLAY && lkGame == LG_HANG && hgPh == HG_TYPE)) return;
  int n = 0;
  for (const char* p = raw; *p && n < HG_LEN; p++) {
    char c = *p;
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c >= 'A' && c <= 'Z') hgWord[n++] = c;
  }
  hgWord[n] = 0;
  if (n == 0) {
    linkSendGame("X");
    linkToGames(NULL);
    return;
  }
  char t[20];
  snprintf(t, sizeof(t), "W%s", hgWord);
  hgAcked = false;
  hgPh = HG_GUESS;
  linkSendGame(t);
}

void hgUpdate(float dt) {
  (void)dt;
  if (hgPh == HG_START) {
    if (!lkPending) {
      linkToGames("NO REPLY");
    } else if (btn.tap || btn.longPress) {
      blockButton(0);
      lkPending = false;
      linkToGames(NULL);
    }
  } else if (hgPh == HG_TYPE) {
    // Tastatur ist offen (mode = MODE_KEYS), hier ist nichts zu tun
  } else if (hgPh == HG_WAIT) {
    if (millis() - hgWaitAt > 240000UL) linkToGames("NO REPLY");
  } else if (hgPh == HG_GUESS) {
    if (hgTyper) {
      if (!hgAcked && !lkPending) linkToGames("NO REPLY");     // Wort kam nie an
      return;
    }
    if (btn.tap) hgSel = hgNextFree(hgSel);
    if (btn.longPress) {
      blockButton(0);
      if (lkPending) return;
      char t[4] = {'G', (char)('A' + hgSel), 0, 0};
      linkSendGame(t);
      hgApplyGuess(hgSel);
    }
  } else {                                             // HG_OVER
    if (btn.longPress) {
      blockButton(0);
      linkToGames(NULL);
    } else if (btn.tap && !lkPending) {
      hgStartSend(!hgTyper);                           // Rollentausch
    }
  }
}

void hgDrawWord() {
  int n = strlen(hgWord);
  bool big = n <= 10;
  int pitch = big ? 5 : 4;
  font(big ? FONT_MID : FONT_SMALL);
  int y = big ? 9 : 10;
  for (int i = 0; i < n; i++) {
    int x = 1 + i * pitch;
    bool shown = hgUsed[hgWord[i] - 'A'];
    if (shown || hgTyper) {
      char s[2] = {hgWord[i], 0};
      txtRaw(x, y, s);
    }
    if (!shown) hline(x, y + (big ? 8 : 7), 3);        // noch nicht geraten
  }
}

void hgDraw() {
  char buf[24];
  if (hgPh == HG_START) {
    font(FONT_MID);
    txtC(25, "ASKING...");
    return;
  }
  if (hgPh == HG_TYPE || hgPh == HG_WAIT) {
    font(FONT_SMALL);
    txtC(14, "WAITING FOR");
    txtC(22, "THE WORD...");
    return;
  }
  if (hgPh == HG_OVER) {
    bool guesserWon = hgSolvedFlag;
    bool iWon = hgTyper ? !guesserWon : guesserWon;
    font(FONT_BIG);
    txtC(12, iWon ? "YOU WIN!" : "YOU LOSE");
    font(FONT_SMALL);
    txtCRaw(21, hgWord);
    txtC(28, guesserWon ? "SOLVED!" : "HANGED!");
    snprintf(buf, sizeof(buf), tr("SCORE %d:%d"), lgWins[LG_HANG], lgLosses[LG_HANG]);
    txtC(34, buf);
    drawOverHint(39, "TAP = AGAIN");
    return;
  }
  hmDrawGallows(hgMiss);
  hgDrawWord();
  if (hgTyper) {
    font(FONT_SMALL);
    txtC(26, "GUESSING...");
  } else {
    font(FONT_MID);
    int prev = (hgSel + 25) % 26, next = (hgSel + 1) % 26;
    char s1[2] = {(char)('A' + prev), 0}, s2[2] = {(char)('A' + next), 0};
    txt(8, 25, s1);
    txt(37, 25, s2);
    box(18, 15, 14, 14);
    color(0);
    font(FONT_BIG);
    char s0[2] = {(char)('A' + hgSel), 0};
    txt(22, 26, s0);
    color(1);
  }
  font(FONT_SMALL);
  snprintf(buf, sizeof(buf), tr("MISS %d/%d"), hgMiss, HG_MAX_MISS);
  txt(1, 37, buf);
}
