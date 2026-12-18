// =====================================================================
// MORSE (eigener Punkt im Hauptmenü, nicht mehr in der Arcade)
//
// Eingabe: kurz drücken = Punkt, lang drücken (ab 0,25 s) = Strich.
// Nach einer Pause (0,8 s) ist das Zeichen fertig. Sehr lang halten (1,5 s) = abbrechen/zurück.
//
// Untermenü (Tippen = weiter, Halten = auswählen):
//   LEARN    Lektionen wie bei Duolingo (12 Stück, je 3-4 Zeichen). Pro Lektion:
//            1. Vorstellen: Zeichen wird mit Code gezeigt, du morst es 2 Mal nach.
//            2. Quiz mit 10 Aufgaben: "Morse es" (Zeichen steht da, Code erst versteckt)
//               und "Welcher Buchstabe?" (Code steht da, 3 Möglichkeiten: Tippen = nächste, Halten = wählen).
//            3 Herzen: 3 Fehler = Lektion nicht geschafft. 0 Fehler = 3 Sterne, 1 = 2, 2 = 1.
//            Geschafft = nächste Lektion frei. Fortschritt wird gespeichert.
//   TRAINER  endloses Üben mit den gelernten Zeichen (3 Fehler = vorbei), Rekord wird gespeichert.
//   WRITE    freies Schreiben, Pause = Buchstabe, lange Pause = Leerzeichen.
//   RESET    Fortschritt löschen (3 Sekunden halten).
//   BACK     zurück ins Hauptmenü.
// Reihenfolge der Zeichen = MO_ORDER (leicht zuerst); Lektion n = Zeichen MO_END[n-1] ... MO_END[n]-1.
// =====================================================================

const char* const MO_CODE[36] = {
  ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---", "-.-", ".-..", "--",
  "-.", "---", ".--.", "--.-", ".-.", "...", "-", "..-", "...-", ".--", "-..-", "-.--", "--..",
  "-----", ".----", "..---", "...--", "....-", ".....", "-....", "--...", "---..", "----."
};
const char MO_ORDER[] = "ETIANMSURWDKGOHVFLPJBXCYZQ0123456789";   // leicht zuerst
const int MO_LESSONS = 12;
const uint8_t MO_END[MO_LESSONS] = {3, 6, 9, 12, 15, 18, 21, 24, 26, 29, 32, 36};   // Ende der Lektion (Anzahl Zeichen bis dahin)
const int MO_QUIZ_N = 10;
const uint32_t MO_DASH_MS = 250;
const uint32_t MO_LETTER_MS = 800;
const uint32_t MO_SPACE_MS = 2200;
const uint32_t MO_EXIT_MS = 1500;

// Zustände des Morse-Bereichs
const int MS_HUB = 0, MS_LIST = 1, MS_LESSON = 2, MS_TRAINER = 3, MS_WRITE = 4;
const int MO_HUB_PAGES = 5;                 // LEARN, TRAINER, WRITE, RESET, BACK

int moState = MS_HUB, moHubSel = 0, moListSel = 0;
float moSlide = 0;
int moDone = 0;                              // geschaffte Lektionen (0..12)
uint8_t moStars[MO_LESSONS];                 // Sterne pro Lektion (0..3)

bool moNewBest = false;
char moSym[8];                               // eingegebene Punkte und Striche
int moSymLen = 0, moTarget = 0, moScore = 0, moLives = 3;
char moText[40];
int moTextLen = 0;
uint32_t moLastAt = 0, moMsgAt = 0;
bool moGood = false;

// Lektion läuft
int moLesson = 0;                            // 0..11
int moStep = 0;                              // 0 Vorstellen, 1 Quiz, 2 geschafft, 3 nicht geschafft
int moIntroIdx = 0, moIntroRep = 0;
int moQ = 0, moQType = 0, moMistakes = 0;    // moQType: 0 = Morse es, 1 = Welcher Buchstabe?
bool moShowCode = true;
int moOpt[3], moOptSel = 0, moOptCorrect = 0;
uint32_t moFeedAt = 0;

int moIndexOf(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  return 26 + (c - '0');
}

char moCharOf(int idx) { return idx < 26 ? 'A' + idx : '0' + (idx - 26); }

int moLessonStart(int l) { return l > 0 ? MO_END[l - 1] : 0; }

// Anzahl Zeichen, die man schon kann (mindestens die ersten 6 zum Üben)
int moLearnedCount() { return moDone > 0 ? MO_END[moDone - 1] : 6; }

void moClearSym() {
  moSymLen = 0;
  moSym[0] = 0;
}

// ---------------------------------------------------------------------
// Fortschritt speichern und laden
// ---------------------------------------------------------------------

void moLoad() {
  moDone = clampi(prefs.getInt("moLv", 0), 0, MO_LESSONS);
  memset(moStars, 0, sizeof(moStars));
  if (prefs.getBytesLength("moSt") == MO_LESSONS) prefs.getBytes("moSt", moStars, MO_LESSONS);
  for (int i = 0; i < MO_LESSONS; i++) if (moStars[i] > 3) moStars[i] = 0;
}

void moSaveProgress() {
  prefs.putInt("moLv", moDone);
  prefs.putBytes("moSt", moStars, MO_LESSONS);
}

void moResetProgress() {
  moDone = 0;
  memset(moStars, 0, sizeof(moStars));
  moSaveProgress();
}

// ---------------------------------------------------------------------
// Eingabe: Punkte und Striche lesen
// ---------------------------------------------------------------------

// Liest den Knopf. Rückgabe true = Zeichen fertig (steht in moSym). exitReq = lange gehalten (abbrechen).
bool moPoll(bool* exitReq) {
  uint32_t now = millis();
  *exitReq = false;
  if (held() && holdMs() >= MO_EXIT_MS) {
    *exitReq = true;
    return false;
  }
  if (btn.released) {
    uint32_t d = now - btn.downSince;
    if (d < MO_EXIT_MS && moSymLen < 6) {
      moSym[moSymLen++] = d >= MO_DASH_MS ? '-' : '.';
      moSym[moSymLen] = 0;
    }
    moLastAt = now;
    return false;
  }
  if (held()) {
    moLastAt = now;
    return false;
  }
  if (moSymLen > 0 && now - moLastAt >= MO_LETTER_MS) {
    moLastAt = now;
    return true;
  }
  return false;
}

int moFind() {
  for (int i = 0; i < 36; i++) {
    if (strcmp(MO_CODE[i], moSym) == 0) return i;
  }
  return -1;
}

// Punkte und Striche zeichnen, links bei x, Mitte bei y
void moDrawCode(int x, int y, const char* code, bool big) {
  for (const char* p = code; *p; p++) {
    if (*p == '.') {
      box(x, y - 1, big ? 3 : 2, big ? 3 : 2);
      x += big ? 5 : 4;
    } else {
      box(x, y - 1, big ? 9 : 6, big ? 3 : 2);
      x += big ? 12 : 9;
    }
  }
}

int moCodeWidth(const char* code, bool big) {
  int w = 0;
  for (const char* p = code; *p; p++) w += (*p == '.') ? (big ? 5 : 4) : (big ? 12 : 9);
  return w > 0 ? w - (big ? 2 : 2) : 0;
}

void moDrawExitBar() {
  if (held() && holdMs() > 400) {
    int w = (int)((uint32_t)W * holdMs() / MO_EXIT_MS);
    box(0, scrH - 2, w > W ? W : w, 2);
  }
}

// ---------------------------------------------------------------------
// LEKTIONEN
// ---------------------------------------------------------------------

void moLessonBegin(int l) {
  moLesson = l;
  moStep = 0;
  moIntroIdx = 0;
  moIntroRep = 0;
  moQ = 0;
  moMistakes = 0;
  moFeedAt = 0;
  moMsgAt = 0;
  moTarget = moIndexOf(MO_ORDER[moLessonStart(l)]);
  moClearSym();
  moLastAt = millis();
  moState = MS_LESSON;
  blockButton(0);
}

// Neue Aufgabe im Quiz
void moNextQuestion() {
  if (moQ >= MO_QUIZ_N) {
    // geschafft
    int stars = 3 - moMistakes;
    if (stars < 1) stars = 1;
    if (stars > moStars[moLesson]) moStars[moLesson] = (uint8_t)stars;
    if (moLesson + 1 > moDone) moDone = moLesson + 1;
    moSaveProgress();
    moStep = 2;
    screenFlash(150);
    return;
  }
  int start = moLessonStart(moLesson), end = MO_END[moLesson];
  int idx = random(100) < 50 ? start + (int)random(0, end - start) : (int)random(0, end);
  bool isNew = idx >= start;
  moTarget = moIndexOf(MO_ORDER[idx]);
  moQType = random(100) < 45 ? 1 : 0;
  moShowCode = moQ < 3 || (isNew && moQ < 7);
  if (moQType == 1) {
    moOptCorrect = (int)random(0, 3);
    int used[3] = {-1, -1, -1};
    used[moOptCorrect] = moTarget;
    for (int k = 0; k < 3; k++) {
      if (k == moOptCorrect) continue;
      int c;
      do {
        c = moIndexOf(MO_ORDER[random(0, end)]);
        bool dup = false;
        for (int j = 0; j < 3; j++) if (used[j] == c) dup = true;
        if (!dup) break;
      } while (true);
      used[k] = c;
    }
    for (int k = 0; k < 3; k++) moOpt[k] = used[k];
    moOptSel = 0;
  }
  moClearSym();
  moLastAt = millis();
}

// Antwort im Quiz: danach kurz zeigen, ob es stimmte
void moAnswer(bool good) {
  moGood = good;
  moMsgAt = millis();
  moFeedAt = millis();
  moQ++;
  if (good) {
    screenFlash(40);
  } else {
    moMistakes++;
    screenFlash(80);
    moShowCode = true;                         // richtigen Code zeigen
    if (moQType == 1) moOptSel = moOptCorrect; // richtige Antwort markieren
  }
}

void moLessonUpdate(float dt) {
  (void)dt;
  uint32_t now = millis();

  if (moStep >= 2) {                           // geschafft / nicht geschafft
    if (btn.longPress) {
      blockButton(0);
      moState = MS_LIST;
      return;
    }
    if (btn.tap) {
      blockButton(0);
      if (moStep == 2 && moLesson + 1 < MO_LESSONS) moLessonBegin(moLesson + 1);
      else moLessonBegin(moLesson);
    }
    return;
  }

  if (moFeedAt) {                              // Rückmeldung läuft
    if (now - moFeedAt < 700) return;
    moFeedAt = 0;
    moClearSym();
    moLastAt = now;
    if (moMistakes >= 3) moStep = 3;
    else moNextQuestion();
    return;
  }

  if (moStep == 1 && moQType == 1) {           // Welcher Buchstabe? Tippen = nächste, Halten = wählen
    if (btn.tap) moOptSel = (moOptSel + 1) % 3;
    if (btn.longPress) {
      blockButton(0);
      moAnswer(moOpt[moOptSel] == moTarget);
    }
    return;
  }

  bool ex;
  bool done = moPoll(&ex);
  if (ex) {
    blockButton(0);
    moState = MS_LIST;
    return;
  }
  if (!done) return;

  bool good = strcmp(MO_CODE[moTarget], moSym) == 0;
  if (moStep == 0) {                           // Vorstellen: 2 Mal richtig nachmorsen
    moGood = good;
    moMsgAt = now;
    if (good) {
      screenFlash(40);
      moIntroRep++;
      if (moIntroRep >= 2) {
        moIntroRep = 0;
        moIntroIdx++;
        if (moLessonStart(moLesson) + moIntroIdx >= MO_END[moLesson]) {
          moStep = 1;
          moQ = 0;
          moNextQuestion();
          return;
        }
        moTarget = moIndexOf(MO_ORDER[moLessonStart(moLesson) + moIntroIdx]);
      }
    } else {
      screenFlash(80);
    }
    moClearSym();
  } else {
    moAnswer(good);
  }
}

void moDrawHearts() {
  for (int i = 0; i < 3 - moMistakes; i++) box(66 - i * 4, 3, 3, 3);
}

void moLessonDraw() {
  char buf[32];
  display.clearBuffer();

  if (moStep >= 2) {
    font(FONT_BIG);
    txtC(11, moStep == 2 ? "LESSON DONE!" : "NOT DONE");
    if (moStep == 2) {
      int stars = 3 - moMistakes;
      for (int i = 0; i < 3; i++) {
        int x = 18 + i * 14;
        if (i < stars) disc(x + 2, 22, 3);
        else circle(x + 2, 22, 3);
      }
    } else {
      font(FONT_SMALL);
      txtC(23, "3 MISTAKES");
    }
    font(FONT_SMALL);
    txtC(31, moStep == 2 ? "TAP = NEXT" : "TAP = AGAIN");
    txtC(38, "HOLD = LIST");
    present();
    return;
  }

  font(FONT_SMALL);
  if (moStep == 0) {
    int total = MO_END[moLesson] - moLessonStart(moLesson);
    snprintf(buf, sizeof(buf), tr("LESSON %d  %d/%d"), moLesson + 1, moIntroIdx + 1, total);
    txt(1, 7, buf);
    for (int r = 0; r < 2; r++) {
      if (r < moIntroRep) box(66 - r * 4, 3, 3, 3);
      else frame(66 - r * 4, 3, 3, 3);
    }
  } else {
    snprintf(buf, sizeof(buf), "%d/%d", moQ < MO_QUIZ_N ? moQ + 1 : MO_QUIZ_N, MO_QUIZ_N);
    txt(1, 7, buf);
    moDrawHearts();
    box(0, 0, (int)((uint32_t)W * moQ / MO_QUIZ_N), 1);
  }

  if (moStep == 1 && moQType == 1) {
    // Welcher Buchstabe? Code steht da, drei Möglichkeiten
    moDrawCode((W - moCodeWidth(MO_CODE[moTarget], true)) / 2, 15, MO_CODE[moTarget], true);
    font(FONT_BIG);
    for (int k = 0; k < 3; k++) {
      int cx = 12 + k * 24;
      char s[2] = {moCharOf(moOpt[k]), 0};
      if (k == moOptSel) {
        box(cx - 9, 21, 18, 13);
        color(0);
        txtRaw(cx - 3, 31, s);
        color(1);
      } else {
        txtRaw(cx - 3, 31, s);
      }
    }
    if (!moFeedAt) {
      font(FONT_SMALL);
      txtC(39, "TAP=NEXT HOLD=OK");
    }
  } else {
    display.setFont(u8g2_font_10x20_tr);
    char s[2] = {moCharOf(moTarget), 0};
    txtRaw(4, 30, s);
    if (moStep == 0 || moShowCode) moDrawCode(24, 18, MO_CODE[moTarget], true);
    moDrawCode(24, 34, moSym, false);
  }

  if (moFeedAt || (moStep == 0 && moMsgAt && millis() - moMsgAt < 600)) {
    font(FONT_BIG);
    if (moQType == 1 && moStep == 1) txtBoxC(14, moGood ? "OK" : "X");
    else txt(58, 30, moGood ? "OK" : "X");
  }
  moDrawExitBar();
  present();
}

// ---------------------------------------------------------------------
// TRAINER: endlos mit den gelernten Zeichen, 3 Fehler = vorbei
// ---------------------------------------------------------------------

void moPickTarget() {
  moTarget = moIndexOf(MO_ORDER[random(0, moLearnedCount())]);
}

void moTrainerOpen() {
  moState = MS_TRAINER;
  moClearSym();
  moScore = 0;
  moLives = 3;
  moNewBest = false;
  moMsgAt = 0;
  moLastAt = millis();
  moPickTarget();
  setPhase(PH_PLAY);
  blockButton(0);
}

void moTrainerEnd() {
  moNewBest = moScore > bestMorse;
  if (moNewBest) {
    bestMorse = moScore;
    prefs.putInt("moS", bestMorse);
  }
  screenFlash(120);
  blockButton(1000);
  setPhase(PH_DEAD);
}

void moTrainerUpdate(float dt) {
  (void)dt;
  if (phase == PH_DEAD) {
    if (phaseMs() > 900) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.longPress) {
      blockButton(0);
      moState = MS_HUB;
      moHubSel = 1;
    } else if (btn.tap) {
      blockButton(0);
      moTrainerOpen();
    }
    return;
  }
  bool ex;
  bool done = moPoll(&ex);
  if (ex) {
    moClearSym();
    moTrainerEnd();
    return;
  }
  if (!done) return;
  if (strcmp(MO_CODE[moTarget], moSym) == 0) {
    moScore++;
    moGood = true;
    screenFlash(40);
    moPickTarget();
  } else {
    moLives--;
    moGood = false;
    screenFlash(80);
    if (moLives <= 0) {
      moClearSym();
      moTrainerEnd();
      return;
    }
    moPickTarget();
  }
  moMsgAt = millis();
  moClearSym();
}

void moTrainerDraw() {
  char buf[48];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("SCORE %d"), moScore);
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestMorse);
    drawOverScreen("GAME OVER", buf, b2, moNewBest, moScore >= 30 ? 3 : (moScore >= 15 ? 2 : (moScore >= 6 ? 1 : 0)));
    return;
  }
  display.clearBuffer();
  font(FONT_SMALL);
  snprintf(buf, sizeof(buf), "%d", moScore);
  txt(1, 6, buf);
  for (int i = 0; i < moLives; i++) box(66 - i * 4, 1, 3, 3);
  display.setFont(u8g2_font_10x20_tr);
  char s[2] = {moCharOf(moTarget), 0};
  txtRaw(4, 30, s);
  if (moScore < 8) moDrawCode(24, 18, MO_CODE[moTarget], true);
  moDrawCode(24, 34, moSym, false);
  if (moMsgAt && millis() - moMsgAt < 600) {
    font(FONT_BIG);
    txt(58, 30, moGood ? "OK" : "X");
  }
  moDrawExitBar();
  present();
}

// ---------------------------------------------------------------------
// WRITE: freies Schreiben
// ---------------------------------------------------------------------

void moWriteOpen() {
  moState = MS_WRITE;
  moClearSym();
  moTextLen = 0;
  moText[0] = 0;
  moMsgAt = 0;
  moLastAt = millis();
  blockButton(0);
}

void moWriteUpdate(float dt) {
  (void)dt;
  uint32_t now = millis();
  bool ex;
  bool done = moPoll(&ex);
  if (ex) {
    blockButton(0);
    moState = MS_HUB;
    moHubSel = 2;
    return;
  }
  if (done) {
    int idx = moFind();
    if (idx >= 0) {
      if (moTextLen >= 38) {
        memmove(moText, moText + 1, 37);
        moTextLen = 37;
      }
      moText[moTextLen++] = moCharOf(idx);
      moText[moTextLen] = 0;
      moGood = true;
    } else {
      moGood = false;
    }
    moMsgAt = now;
    moClearSym();
    return;
  }
  uint32_t idle = now - moLastAt;
  if (!held() && moSymLen == 0 && idle >= MO_SPACE_MS && moTextLen > 0 && moText[moTextLen - 1] != ' ') {
    if (moTextLen < 38) {
      moText[moTextLen++] = ' ';
      moText[moTextLen] = 0;
    }
  }
}

void moWriteDraw() {
  display.clearBuffer();
  font(FONT_MID);
  int start = moTextLen > 13 ? moTextLen - 13 : 0;
  txtRaw(1, 9, moText + start);
  if (blink(400)) hline(1 + (moTextLen - start) * 5, 10, 4);
  hline(0, 12, W);
  moDrawCode(3, 22, moSym, true);
  font(FONT_SMALL);
  if (moMsgAt && millis() - moMsgAt < 700) txt(60, 24, moGood ? "OK" : "?");
  txt(1, 33, "TAP=. HOLD=-");
  txt(1, 39, "PAUSE=LETTER");
  moDrawExitBar();
  present();
}

// ---------------------------------------------------------------------
// UNTERMENÜ UND LEKTIONSLISTE
// ---------------------------------------------------------------------

void moHubOpen() {
  setOrientation(false);
  mode = MODE_MORSE;
  moState = MS_HUB;
  moHubSel = 0;
  moSlide = 1.0f;
  blockButton(0);
}

void moBackHome() {
  blockButton(0);
  goHome();
}

int moListPages() { return (moDone + 1 < MO_LESSONS ? moDone + 1 : MO_LESSONS) + 1; }   // freie Lektionen + BACK

void moHubUpdate(float dt) {
  if (moSlide > 0) moSlide = fmaxf(0.0f, moSlide - dt * 7.0f);

  switch (moState) {
    case MS_LESSON: moLessonUpdate(dt); return;
    case MS_TRAINER: moTrainerUpdate(dt); return;
    case MS_WRITE: moWriteUpdate(dt); return;
    default: break;
  }

  if (moState == MS_LIST) {
    int pages = moListPages();
    if (btn.tap) {
      moListSel = (moListSel + 1) % pages;
      moSlide = 1.0f;
    }
    if (btn.longPress) {
      blockButton(0);
      if (moListSel >= pages - 1) {
        moState = MS_HUB;
        moHubSel = 0;
        moSlide = 1.0f;
      } else {
        moLessonBegin(moListSel);
      }
    }
    return;
  }

  // Untermenü
  if (btn.tap) {
    moHubSel = (moHubSel + 1) % MO_HUB_PAGES;
    moSlide = 1.0f;
  }
  if (moHubSel == 3) {                         // RESET: 3 Sekunden halten
    if (held() && holdMs() >= 3000) {
      moResetProgress();
      screenFlash(100);
      blockButton(0);
      moHubSel = 0;
      moSlide = 1.0f;
    }
    return;
  }
  if (!btn.longPress) return;
  blockButton(0);
  switch (moHubSel) {
    case 0:
      moState = MS_LIST;
      moListSel = moDone < MO_LESSONS ? moDone : MO_LESSONS - 1;    // gleich bei der nächsten Lektion
      moSlide = 1.0f;
      break;
    case 1: moTrainerOpen(); break;
    case 2: moWriteOpen(); break;
    default: moBackHome(); break;
  }
}

void moCaption(int ox, const char* s) {
  font(FONT_SMALL);
  txt(ox + (W - textWidth(s)) / 2, 35, s);
}

void moPageTrainer(int ox) {
  frame(ox + 10, 6, 22, 24);
  display.setFont(u8g2_font_10x20_tr);
  txtRaw(ox + 16, 26, (millis() / 1200) % 2 ? "K" : "A");
  moDrawCode(ox + 38, 14, (millis() / 1200) % 2 ? "-.-" : ".-", true);
}

void moPageWrite(int ox) {
  font(FONT_MID);
  const char* t = "SOS";
  int n = (int)((millis() / 500) % 5);
  char b[5];
  strncpy(b, t, n < 3 ? n : 3);
  b[n < 3 ? n : 3] = 0;
  txtRaw(ox + 10, 14, b);
  if (blink(300)) hline(ox + 10 + (int)strlen(b) * 5, 15, 4);
  hline(ox + 8, 18, 56);
  moDrawCode(ox + 12, 26, "...---...", false);
}

void moPageReset(int ox) {
  box(ox + 28, 8, 16, 3);
  box(ox + 33, 5, 6, 3);
  frame(ox + 30, 11, 12, 18);
  vline(ox + 34, 14, 12);
  vline(ox + 38, 14, 12);
}

void moPageBack(int ox) {
  display.drawTriangle(ox + 22, 17, ox + 33, 8, ox + 33, 26);
  box(ox + 33, 13, 17, 8);
}

void moStarsRow(int cx, int y, int stars) {
  for (int i = 0; i < 3; i++) {
    int x = cx - 14 + i * 14;
    if (i < stars) disc(x, y, 3);
    else circle(x, y, 3);
  }
}

void moHubDraw() {
  switch (moState) {
    case MS_LESSON: moLessonDraw(); return;
    case MS_TRAINER: moTrainerDraw(); return;
    case MS_WRITE: moWriteDraw(); return;
    default: break;
  }

  char buf[24];
  display.clearBuffer();
  int ox = (int)(moSlide * W);

  if (moState == MS_LIST) {
    int pages = moListPages();
    if (moListSel >= pages - 1) {
      moPageBack(ox);
      moCaption(ox, "BACK");
    } else {
      int l = moListSel;
      font(FONT_SMALL);
      snprintf(buf, sizeof(buf), tr("LESSON %d/%d"), l + 1, MO_LESSONS);
      txt(ox + 1, 6, buf);
      hline(ox, 8, W);
      int start = moLessonStart(l), n = MO_END[l] - start;
      int cw = W / n;
      font(FONT_BIG);
      for (int k = 0; k < n; k++) {
        char s[2] = {MO_ORDER[start + k], 0};
        txtRaw(ox + k * cw + (cw - 6) / 2, 22, s);
      }
      if (l < moDone) moStarsRow(ox + 36, 29, moStars[l]);
      else if (l == moDone) {
        font(FONT_SMALL);
        txt(ox + (W - textWidth("NEW")) / 2, 31, "NEW");
      }
    }
    color(0);
    box(0, 36, W, 4);
    color(1);
    drawPageDots(pages, moListSel);
    if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
    present();
    return;
  }

  switch (moHubSel) {
    case 0:
      iconMorse(ox);
      snprintf(buf, sizeof(buf), tr("LEARN %d/%d"), moDone, MO_LESSONS);
      moCaption(ox, buf);
      break;
    case 1: moPageTrainer(ox); moCaption(ox, "TRAINER"); break;
    case 2: moPageWrite(ox); moCaption(ox, "WRITE"); break;
    case 3: moPageReset(ox); moCaption(ox, "RESET"); break;
    default: moPageBack(ox); moCaption(ox, "BACK"); break;
  }
  color(0);
  box(0, 36, W, 4);
  color(1);
  drawPageDots(MO_HUB_PAGES, moHubSel);
  if (held() && holdMs() > 60) drawHoldBar(moHubSel == 3 ? 3000 : LONG_PRESS_MS);
  present();
}
