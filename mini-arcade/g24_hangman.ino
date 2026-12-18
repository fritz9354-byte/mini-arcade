// =====================================================================
// HANGMAN (Galgenmännchen)
// Ein Wort wird gesucht. Tippen = nächster Buchstabe, Halten = raten.
// Sechs Fehler und das Männchen hängt. Rekord = meiste Wörter in Folge.
// Nach einem gelösten Wort: Tippen = nächstes Wort.
// =====================================================================

const char* const HM_WORDS[] = {
  "ROBOTER", "ARCADE", "KATZE", "HUND", "SCHULE", "COMPUTER", "SPIEL", "TASTE", "SCHNELL", "DRACHE",
  "PIRAT", "RAKETE", "WOLKE", "BANANE", "GITARRE", "FUSSBALL", "PINGUIN", "ZAUBERER", "SCHLOSS", "BLITZ",
  "MONSTER", "PIZZA", "KUCHEN", "FENSTER", "LAMPE", "ELEFANT", "SCHATZ", "MUSIK", "TRAUM", "SONNE",
  "GEIST", "MASCHINE", "TIGER", "WALD", "STERN", "KAKTUS", "RUTSCHE", "SCHOKOLADE", "FERIEN", "PAPAGEI"
};
const int HM_COUNT = sizeof(HM_WORDS) / sizeof(HM_WORDS[0]);
const int HM_MAX_MISS = 6;

const char* hmWord = "";
bool hmUsed[26];
int hmSel = 0, hmMiss = 0, hmStreak = 0, hmLast = -1;
bool hmNewBest = false;

bool hmSolved() {
  for (const char* p = hmWord; *p; p++) {
    if (!hmUsed[*p - 'A']) return false;
  }
  return true;
}

int hmNextFree(int from) {
  for (int k = 1; k <= 26; k++) {
    int i = (from + k) % 26;
    if (!hmUsed[i]) return i;
  }
  return from;
}

void hmNewWord() {
  int i;
  do {
    i = (int)random(0, HM_COUNT);
  } while (i == hmLast);
  hmLast = i;
  hmWord = HM_WORDS[i];
  for (int k = 0; k < 26; k++) hmUsed[k] = false;
  hmMiss = 0;
  hmSel = 0;
  setPhase(PH_PLAY);
}

void hmStart() {
  hmStreak = 0;
  hmNewBest = false;
  hmNewWord();
}

void hmGuess(int letter) {
  hmUsed[letter] = true;
  bool hit = false;
  for (const char* p = hmWord; *p; p++) if (*p - 'A' == letter) hit = true;
  if (!hit) hmMiss++;
  if (hmSolved()) {
    hmStreak++;
    hmNewBest = hmStreak > bestHang;
    if (hmNewBest) {
      bestHang = hmStreak;
      prefs.putInt("hmS", bestHang);
    }
    screenFlash(100);
    setPhase(PH_WIN);
  } else if (hmMiss >= HM_MAX_MISS) {
    screenFlash(120);
    setPhase(PH_OVER);
  } else {
    hmSel = hmNextFree(letter);
  }
}

void hmUpdate(float dt) {
  (void)dt;
  if (phase == PH_WIN) {                // nächstes Wort, Serie bleibt
    if (btn.pressed) {
      blockButton(0);
      hmNewWord();
    }
    return;
  }
  if (phase == PH_OVER) {               // verloren: Serie beginnt neu
    if (btn.pressed) {
      blockButton(0);
      hmStart();
    }
    return;
  }
  if (btn.tap) hmSel = hmNextFree(hmSel);
  if (btn.longPress) {
    blockButton(0);
    hmGuess(hmSel);
  }
}

void hmDrawGallows(int misses) {
  hline(50, 37, 20);
  if (misses >= 0) {
    vline(54, 6, 31);
    hline(54, 6, 13);
    vline(66, 6, 4);
  }
  if (misses >= 1) circle(66, 13, 3);
  if (misses >= 2) vline(66, 16, 8);
  if (misses >= 3) line(66, 18, 62, 22);
  if (misses >= 4) line(66, 18, 70, 22);
  if (misses >= 5) line(66, 24, 62, 30);
  if (misses >= 6) line(66, 24, 70, 30);
}

void hmDraw() {
  char buf[24];
  if (phase == PH_WIN || phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), "%s", hmWord);
    if (phase == PH_WIN) {
      snprintf(b2, sizeof(b2), tr("STREAK %d"), hmStreak);
      drawOverScreen("SOLVED!", buf, b2, hmNewBest, hmStreak >= 5 ? 3 : (hmStreak >= 3 ? 2 : 1));
    } else {
      snprintf(b2, sizeof(b2), tr("BEST %d"), bestHang);
      drawOverScreen("HANGED!", buf, b2, false, 0);
    }
    return;
  }

  display.clearBuffer();
  hmDrawGallows(hmMiss);

  // Wort: Buchstaben oder Striche
  font(FONT_MID);
  int n = strlen(hmWord);
  for (int i = 0; i < n; i++) {
    char c = hmWord[i];
    int x = 1 + i * 5;
    if (hmUsed[c - 'A']) {
      char s[2] = {c, 0};
      txt(x, 9, s);
    } else {
      hline(x, 9, 4);
    }
  }

  // Auswahl: aktueller Buchstabe groß, Nachbarn klein
  font(FONT_MID);
  int prev = (hmSel + 25) % 26, next = (hmSel + 1) % 26;
  char s1[2] = {(char)('A' + prev), 0}, s2[2] = {(char)('A' + next), 0};
  txt(8, 25, s1);
  txt(37, 25, s2);
  box(18, 15, 14, 14);
  color(0);
  font(FONT_BIG);
  char s0[2] = {(char)('A' + hmSel), 0};
  txt(22, 26, s0);
  color(1);

  font(FONT_SMALL);
  snprintf(buf, sizeof(buf), tr("MISS %d/%d"), hmMiss, HM_MAX_MISS);
  txt(1, 37, buf);
  present();
}
