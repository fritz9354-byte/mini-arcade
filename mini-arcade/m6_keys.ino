// =====================================================================
// TASTATUR (Text eingeben mit einem Knopf)
// Tippen = nächstes Zeichen, Halten = Zeichen übernehmen.
// Reihenfolge: OK (fertig), SPC (Leerzeichen), DEL (löschen), MODE (Zeichenseite wechseln), dann die Zeichen.
// Seiten (MODE): ABC (Großbuchstaben) > abc (Kleinbuchstaben) > 123 (Ziffern) > #+= (Satzzeichen).
// Neue Verwendung: neue KT_-Nummer, in keysFinish() einen Fall ergänzen
// und mit keysOpen(KT_xxx, "TITEL", "Startwert", maxLänge) öffnen.
//
// Mit SETTINGS > INPUT = .-. (Morse) wird stattdessen mit Punkten und Strichen geschrieben (siehe unten).
// =====================================================================

char keyBuf[KEY_MAX + 1];
int keyLen = 0;
int keyMax = 10;
int keyIdx = 0;
int keyPage = 0;                       // 0 ABC, 1 abc, 2 123, 3 Satzzeichen
bool keyHide = false;                  // Passwort: Zeichen als Sterne zeigen (nur das letzte bleibt sichtbar)
bool keyLower = false;                 // Morse-Eingabe: Kleinbuchstaben
int keyPurpose = KT_NAME;
const char* keyTitle = "";

const int KEY_PAGES = 4;
const char* const KEY_PAGE_NAMES[KEY_PAGES] = {"ABC", "abc", "123", "#+="};
const char KEY_SYMS[] = ".,!?-_@/:;=+()'\"#&%$*<>~^|\\[]{}`";   // alle 32 Satzzeichen

int keyPageLen() {
  switch (keyPage) {
    case 0: case 1: return 26;
    case 2: return 10;
    default: return (int)strlen(KEY_SYMS);
  }
}

int keyCount() { return KEY_FIRST + keyPageLen(); }

// Zeichen Nummer n (0...) der aktuellen Seite
char keyPageChar(int n) {
  switch (keyPage) {
    case 0: return 'A' + n;
    case 1: return 'a' + n;
    case 2: return '0' + n;
    default: return KEY_SYMS[n];
  }
}

void keysOpen(int purpose, const char* title, const char* initial, int maxLen) {
  keyPurpose = purpose;
  keyTitle = title;
  keyMax = clampi(maxLen, 1, KEY_MAX);
  strncpy(keyBuf, initial, keyMax);
  keyBuf[keyMax] = 0;
  keyLen = strlen(keyBuf);
  keyIdx = KEY_OK;
  bool netText = purpose == KT_WSSID || purpose == KT_WPASS || purpose == KT_ASK;      // WLAN-Daten: meistens klein geschrieben
  keyPage = netText ? 1 : 0;
  keyLower = netText;
  keyHide = purpose == KT_WPASS;
  keysMorseOpened();
  setOrientation(false);
  mode = MODE_KEYS;
  blockButton(0);
}

void keyLabel(int i, char* buf) {
  if (i >= KEY_FIRST) {
    buf[0] = keyPageChar(i - KEY_FIRST);
    buf[1] = 0;
  } else if (i == KEY_SPACE) {
    strcpy(buf, tr("SPC"));
  } else if (i == KEY_DEL) {
    strcpy(buf, "DEL");
  } else if (i == KEY_MODE) {
    strcpy(buf, KEY_PAGE_NAMES[(keyPage + 1) % KEY_PAGES]);       // zeigt, wohin MODE als Nächstes wechselt
  } else {
    strcpy(buf, "OK");
  }
}

void keysFinish() {
  switch (keyPurpose) {
    case KT_NAME:
      strncpy(devName, keyBuf, sizeof(devName) - 1);
      devName[sizeof(devName) - 1] = 0;
      prefs.putString("devName", devName);
      settingsReturn();
      settingsMessage("SAVED!");
      break;
    case KT_TODO:
      tdAdd(keyBuf);
      mode = MODE_GAME;
      blockButton(0);
      break;
    case KT_WSSID:
      netSaveSsid(keyBuf);
      settingsReturn();
      settingsMessage("SAVED!");
      break;
    case KT_WPASS:
      netSavePass(keyBuf);
      settingsReturn();
      settingsMessage("SAVED!");
      break;
    case KT_ASK:
      if (keyBuf[0]) askSubmit(keyBuf);
      else goHome();
      break;
    case KT_CITY:
      prefs.putString("wCity", keyBuf);
      settingsReturn();
      settingsMessage("SAVED!");
      break;
    case KT_HANG:
      hgWordDone(keyBuf);
      break;
    case KT_SMS:
      linkSmsDone(keyBuf);
      blockButton(0);
      break;
    default:
      goHome();
      break;
  }
}

// Text so zeigen, wie er auf dem Bildschirm erscheint (Passwort: Sterne). Rückgabe: die letzten 11 Zeichen.
const char* keyShownText(char* out) {
  int start = keyLen > 11 ? keyLen - 11 : 0;
  int n = 0;
  for (int i = start; i < keyLen; i++) out[n++] = (keyHide && i < keyLen - 1) ? '*' : keyBuf[i];
  out[n] = 0;
  return out;
}

// ---------------------------------------------------------------------
// Morse-Eingabe (SETTINGS > INPUT: .-.): kurz = Punkt, lang = Strich, Pause = Zeichen,
// längere Pause = Leerzeichen, 6 Punkte = letztes Zeichen löschen, 6 Striche = Groß/Klein umschalten,
// 1,5 s halten = fertig (OK). Buchstaben, Ziffern und Satzzeichen. Hilfen aus g29_morse.ino.
// ---------------------------------------------------------------------

const char* const KEY_MO_PUNCT_CODE[16] = {".-.-.-", "--..--", "..--..", "-.-.--", "-....-", "-..-.", "---...", "-.-.-.",
                                           "-...-", ".-.-.", ".--.-.", "-.--.", "-.--.-", ".----.", ".-..-.", "..--.-"};
const char KEY_MO_PUNCT_CHAR[16] = {'.', ',', '?', '!', '-', '/', ':', ';', '=', '+', '@', '(', ')', '\'', '"', '_'};

// Zeichen zum eingegebenen Code (moSym), 0 = unbekannt
char keyMorseChar() {
  int idx = moFind();
  if (idx >= 0) {
    char c = moCharOf(idx);
    if (c >= 'A' && c <= 'Z' && keyLower) c = c - 'A' + 'a';
    return c;
  }
  for (int i = 0; i < 16; i++) if (strcmp(KEY_MO_PUNCT_CODE[i], moSym) == 0) return KEY_MO_PUNCT_CHAR[i];
  return 0;
}

void keysMorseOpened() {
  moClearSym();
  moMsgAt = 0;
  moLastAt = millis();
}

void keysMorseUpdate() {
  uint32_t now = millis();
  bool ex;
  bool done = moPoll(&ex);
  if (ex) {
    while (keyLen > 0 && keyBuf[keyLen - 1] == ' ') keyBuf[--keyLen] = 0;   // Leerzeichen am Ende weg
    moClearSym();
    blockButton(0);
    keysFinish();
    return;
  }
  if (done) {
    if (strcmp(moSym, "......") == 0) {
      if (keyLen > 0) keyBuf[--keyLen] = 0;
      moGood = true;
    } else if (strcmp(moSym, "------") == 0) {
      keyLower = !keyLower;
      moGood = true;
    } else {
      char c = keyMorseChar();
      if (c && keyLen < keyMax) {
        keyBuf[keyLen++] = c;
        keyBuf[keyLen] = 0;
        moGood = true;
      } else {
        moGood = false;
      }
    }
    moMsgAt = now;
    moClearSym();
    return;
  }
  if (!held() && moSymLen == 0 && now - moLastAt >= MO_SPACE_MS && keyLen > 0 && keyLen < keyMax && keyBuf[keyLen - 1] != ' ') {
    keyBuf[keyLen++] = ' ';
    keyBuf[keyLen] = 0;
  }
}

void keysMorseDraw() {
  char shown[16];
  keyShownText(shown);
  display.clearBuffer();
  if (keyLen == 0) {
    font(FONT_SMALL);
    txt(0, 8, keyTitle);
  } else {
    font(FONT_BIG);
    txtRaw(0, 9, shown);
  }
  if (keyLen < keyMax && blink(400)) {
    font(FONT_BIG);
    hline(widthRaw(shown), 10, 5);
  }
  hline(0, 12, W);

  moDrawCode(3, 22, moSym, true);
  // Welches Zeichen wäre das gerade? (Vorschau rechts)
  char cur = moSymLen > 0 ? keyMorseChar() : 0;
  font(FONT_BIG);
  if (cur) {
    char s[2] = {cur, 0};
    txtRaw(60, 26, s);
  } else if (moMsgAt && millis() - moMsgAt < 600) {
    txt(moGood ? 56 : 62, 26, moGood ? "OK" : "?");
  }

  font(FONT_SMALL);
  txtRaw(60, 38, keyLower ? "abc" : "ABC");                   // Groß/Klein-Stand
  if (held() && holdMs() > 400) {
    moDrawExitBar();
  } else {
    int h = (int)((millis() / 1800) % 5);
    const char* hint = h == 0 ? "TAP=. HOLD=-" : (h == 1 ? "PAUSE=LETTER" : (h == 2 ? "6 DOTS = DEL" : (h == 3 ? "6 DASH = ABC" : "LONG HOLD = OK")));
    txt(1, 38, hint);
  }
  present();
}

// ---------------------------------------------------------------------
// Auswahl-Tastatur
// ---------------------------------------------------------------------

void keysUpdate(float dt) {
  (void)dt;
  if (keyMorse) {
    keysMorseUpdate();
    return;
  }
  if (btn.tap) keyIdx = (keyIdx + 1) % keyCount();
  if (!btn.longPress) return;

  if (keyIdx == KEY_OK) {
    keysFinish();
    return;
  }
  if (keyIdx == KEY_MODE) {
    keyPage = (keyPage + 1) % KEY_PAGES;
    keyIdx = KEY_FIRST;                                        // gleich beim ersten Zeichen der neuen Seite
  } else if (keyIdx == KEY_DEL) {
    if (keyLen > 0) keyBuf[--keyLen] = 0;
  } else if (keyLen < keyMax) {
    char c = ' ';
    if (keyIdx >= KEY_FIRST) c = keyPageChar(keyIdx - KEY_FIRST);
    keyBuf[keyLen++] = c;
    keyBuf[keyLen] = 0;
    keyIdx = KEY_OK;
  }
  blockButton(0);
}

void keysDraw() {
  char lab[5];
  if (keyMorse) {
    keysMorseDraw();
    return;
  }
  display.clearBuffer();

  // Lange Texte: nur die letzten 11 Zeichen zeigen
  char shown[16];
  keyShownText(shown);
  if (keyLen == 0) {
    font(FONT_SMALL);
    txt(0, 8, keyTitle);
  } else {
    font(FONT_BIG);
    txtRaw(0, 9, shown);
  }
  if (keyLen < keyMax && blink(400)) {
    font(FONT_BIG);
    hline(widthRaw(shown), 10, 5);
  }
  hline(0, 12, W);

  font(FONT_MID);
  int count = keyCount();
  for (int k = -2; k <= 2; k++) {
    int i = (keyIdx + k + count) % count;
    int cx = 36 + k * 14;
    keyLabel(i, lab);
    int w = widthRaw(lab);
    if (k == 0) {
      int bw = w + 4 > 11 ? w + 4 : 11;
      box(cx - bw / 2, 19, bw, 10);
      color(0);
      txtRaw(cx - w / 2, 27, lab);
      color(1);
    } else {
      txtRaw(cx - w / 2, 27, lab);
    }
  }

  if (held() && holdMs() > 60) {
    drawHoldBar(LONG_PRESS_MS);
  } else {
    font(FONT_SMALL);
    txtC(37, (millis() / 1500) % 2 ? "HOLD = PICK" : "TAP = NEXT");
  }
  present();
}
