// =====================================================================
// TO-DO LISTE
// Bis zu 8 Aufgaben, werden dauerhaft gespeichert.
// Tippen = nächster Eintrag, Halten = Aktion:
//   Aufgabe: abhaken / wieder öffnen
//   + NEW: neue Aufgabe mit der Tastatur schreiben
//   CLEAN: alle erledigten Aufgaben löschen
//   EXIT: zurück zur Spiel-Auswahl
// =====================================================================

const int TD_MAX = 8;
const int TD_LEN = 11;

char tdText[TD_MAX][TD_LEN + 2];
uint8_t tdDone = 0;
int tdCount = 0, tdSel = 0;

void tdSave() {
  char key[8];
  for (int i = 0; i < TD_MAX; i++) {
    snprintf(key, sizeof(key), "td%d", i);
    prefs.putString(key, i < tdCount ? tdText[i] : "");
  }
  prefs.putUInt("tdD", tdDone);
}

void tdLoad() {
  char key[8];
  tdCount = 0;
  tdDone = (uint8_t)prefs.getUInt("tdD", 0);
  uint8_t done2 = 0;
  for (int i = 0; i < TD_MAX; i++) {
    snprintf(key, sizeof(key), "td%d", i);
    char buf[TD_LEN + 2];
    buf[0] = 0;
    prefs.getString(key, buf, sizeof(buf));
    buf[TD_LEN + 1] = 0;
    if (buf[0] == 0) continue;
    strncpy(tdText[tdCount], buf, TD_LEN + 1);
    tdText[tdCount][TD_LEN] = 0;
    if (tdDone & (1 << i)) done2 |= (1 << tdCount);
    tdCount++;
  }
  tdDone = done2;
}

// Von der Tastatur aufgerufen (m6_keys.ino)
void tdAdd(const char* text) {
  if (text[0] == 0 || tdCount >= TD_MAX) return;
  strncpy(tdText[tdCount], text, TD_LEN);
  tdText[tdCount][TD_LEN] = 0;
  tdDone &= ~(1 << tdCount);
  tdCount++;
  tdSave();
}

void tdClean() {
  int n = 0;
  uint8_t d2 = 0;
  for (int i = 0; i < tdCount; i++) {
    if (tdDone & (1 << i)) continue;
    if (n != i) strcpy(tdText[n], tdText[i]);
    n++;
  }
  tdCount = n;
  tdDone = d2;
  tdSave();
}

// Einträge: Aufgaben, "+ NEW" (wenn noch Platz), "CLEAN", "EXIT"
int tdEntries() { return tdCount + (tdCount < TD_MAX ? 1 : 0) + 2; }
bool tdIsNew(int i) { return tdCount < TD_MAX && i == tdCount; }
bool tdIsClean(int i) { return i == tdEntries() - 2; }
bool tdIsExit(int i) { return i == tdEntries() - 1; }

void tdStart() {
  tdLoad();
  tdSel = 0;
  setPhase(PH_PLAY);
}

void tdUpdate(float dt) {
  (void)dt;
  if (btn.tap) tdSel = (tdSel + 1) % tdEntries();
  if (!btn.longPress) return;
  blockButton(0);
  if (tdIsExit(tdSel)) {
    tdSave();
    gameExit();
  } else if (tdIsClean(tdSel)) {
    tdClean();
    tdSel = 0;
    screenFlash(60);
  } else if (tdIsNew(tdSel)) {
    keysOpen(KT_TODO, "NEW TASK", "", TD_LEN);
  } else {
    tdDone ^= (1 << tdSel);
    tdSave();
  }
}

void tdDraw() {
  char buf[24];
  display.clearBuffer();
  font(FONT_BIG);
  snprintf(buf, sizeof(buf), tr("TO-DO %d/%d"), tdCount, TD_MAX);
  txtC(9, buf);
  hline(0, 11, W);

  font(FONT_MID);
  int first = tdSel > 2 ? tdSel - 2 : 0;
  for (int r = 0; r < 3 && first + r < tdEntries(); r++) {
    int i = first + r;
    int y = 20 + r * 8;
    if (i == tdSel) txt(0, y, ">");
    if (tdIsExit(i)) {
      txt(8, y, "EXIT");
    } else if (tdIsClean(i)) {
      txt(8, y, "CLEAN DONE");
    } else if (tdIsNew(i)) {
      txt(8, y, "+ NEW TASK");
    } else {
      frame(7, y - 6, 6, 6);
      if (tdDone & (1 << i)) {
        line(8, y - 3, 9, y - 1);
        line(9, y - 1, 12, y - 5);
      }
      txtRaw(15, y, tdText[i]);
    }
  }
  if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
  present();
}
