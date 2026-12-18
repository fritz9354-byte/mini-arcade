// =====================================================================
// HAUPTMENÜ
// Tippen = nächster Bereich, Halten = öffnen
// =====================================================================

enum { HP_ARCADE, HP_BUDDY, HP_LINK, HP_PET, HP_MORSE, HP_MORE, HP_COUNT };
// Unterseiten im Ordner MORE
enum { MP_CLOCK, MP_WEATHER, MP_ASK, MP_SETTINGS, MP_COUNT };
int moreIdx = 0;
float moreSlide = 0;
bool fromMore = false;            // true = die Funktion wurde aus MORE geoeffnet (Zurueck fuehrt nach MORE)

int homeIdx = 0;
float homeSlide = 0;
uint32_t bootNameUntil = 0;       // Name beim Start kurz zeigen

void moreOpen();

void goHome() {
  if (fromMore) {
    moreOpen();
    return;
  }
  setOrientation(false);
  mode = MODE_HOME;
  homeSlide = 1.0f;
  blockButton(0);
}

// Das alte Start-Intro als Dauerschleife: Linien laufen ein, ein Schuss fliegt vorbei
void iconArcade(int ox) {
  uint32_t t = millis() % 2600;
  font(FONT_BIG);
  txt(ox + (W - textWidth("MINI")) / 2, 14, "MINI");
  txt(ox + (W - textWidth("ARCADE")) / 2, 26, "ARCADE");
  int w = (int)(t * W / 1300);
  if (w > W) w = W;
  hline(ox, 2, w);
  hline(ox + W - w, 34, w);
  int bx = (int)(t * 80 / 1000) - 8;
  if (bx < W + 8) {
    box(ox + bx, 29, 5, 3);
    pixel(ox + bx + 5, 30);
  }
}

// Große Uhr mit Zeigern (Sekundenzeiger, wenn gestellt)
void iconClock(int ox) {
  int cx = ox + 36, cy = 17, r = 16;
  circle(cx, cy, r);
  for (int k = 0; k < 12; k++) {
    float a = k * 0.5236f;
    int px = cx + (int)lroundf(sinf(a) * (r - 2));
    int py = cy - (int)lroundf(cosf(a) * (r - 2));
    if (k % 3 == 0) box(px - 1, py - 1, 2, 2);
    else pixel(px, py);
  }
  uint32_t t = clkValid ? timeNow() % 43200UL : 10UL * 3600 + 10 * 60;
  if (clkValid || blink(500)) {
    float ah = t / 43200.0f * 6.2832f;
    float am = (t % 3600) / 3600.0f * 6.2832f;
    line(cx, cy, cx + (int)lroundf(sinf(ah) * 8), cy - (int)lroundf(cosf(ah) * 8));
    line(cx, cy, cx + (int)lroundf(sinf(am) * 12), cy - (int)lroundf(cosf(am) * 12));
  }
  if (clkValid) {
    float as = (t % 60) / 60.0f * 6.2832f;
    pixel(cx + (int)lroundf(sinf(as) * 13), cy - (int)lroundf(cosf(as) * 13));
    pixel(cx + (int)lroundf(sinf(as) * 12), cy - (int)lroundf(cosf(as) * 12));
  }
  disc(cx, cy, 1);
}

void moreOpenItem(int i) {
  switch (i) {
    case MP_CLOCK: clockHubOpen(); break;
    case MP_WEATHER: wxOpen(); break;
    case MP_ASK: askOpen(); break;
    default: settingsOpen(); break;
  }
}

void homeOpen(int i) {
  fromMore = false;
  switch (i) {
    case HP_ARCADE: arcadeOpen(); blockButton(0); break;
    case HP_BUDDY: buddyOpen(); break;
    case HP_LINK: linkOpen(); break;
    case HP_PET: petOpen(); break;
    case HP_MORSE: moHubOpen(); break;
    default:
      fromMore = true;
      moreOpen();
      break;
  }
}

void iconMore(int ox) {
  for (int i = 0; i < 3; i++) disc(ox + 22 + i * 14, 9, 2);
  font(FONT_BIG);
  txt(ox + (W - textWidth("MORE")) / 2, 27, "MORE");
}

void moreOpen() {
  setOrientation(false);
  mode = MODE_MORE;
  moreSlide = 1.0f;
  blockButton(0);
}

void moreUpdate(float dt) {
  if (moreSlide > 0) moreSlide = fmaxf(0.0f, moreSlide - dt * 7.0f);
  if (btn.tap) {
    moreIdx++;
    if (moreIdx >= MP_COUNT) {                 // nach der letzten Seite: zurueck zum Startmenue
      moreIdx = 0;
      fromMore = false;
      goHome();
      return;
    }
    moreSlide = 1.0f;
  }
  if (btn.longPress) moreOpenItem(moreIdx);
}

void moreDraw() {
  display.clearBuffer();
  int ox = (int)(moreSlide * W);
  switch (moreIdx) {
    case MP_CLOCK: iconClock(ox); break;
    case MP_WEATHER: iconWeather(ox); break;
    case MP_ASK: iconAsk(ox); break;
    default: iconSettings(ox); break;
  }
  color(0);
  box(0, 36, W, 4);
  color(1);
  drawPageDots(MP_COUNT, moreIdx);
  if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
  present();
}

bool bootNameActive() { return bootNameUntil != 0 && (int32_t)(bootNameUntil - millis()) > 0; }

// Startbild mit dem Gerätenamen (Tippen oder Halten überspringt es)
void drawBootName() {
  uint32_t left = bootNameUntil - millis();
  int w = (int)((2000 - left) * W / 2000);
  if (w > W) w = W;
  hline(0, 2, w);
  hline(W - w, 34, w);
  font(FONT_SMALL);
  txtC(14, "HI,");
  font(FONT_BIG);
  txtCRaw(27, devName);
}

void homeUpdate(float dt) {
  if (bootNameActive()) {
    if (btn.tap || btn.longPress) bootNameUntil = 0;
    return;
  }
  if (homeSlide > 0) homeSlide = fmaxf(0.0f, homeSlide - dt * 7.0f);
  if (btn.tap) {
    homeIdx = (homeIdx + 1) % HP_COUNT;
    homeSlide = 1.0f;
  }
  if (btn.longPress) homeOpen(homeIdx);
}

void homeDraw() {
  display.clearBuffer();
  if (bootNameActive()) {
    drawBootName();
    present();
    return;
  }
  int ox = (int)(homeSlide * W);

  switch (homeIdx) {
    case HP_ARCADE: iconArcade(ox); break;
    case HP_BUDDY: iconBuddy(ox); break;
    case HP_LINK: iconLink(ox); break;
    case HP_PET: iconPet(ox); break;
    case HP_MORSE: iconMorse(ox); break;
    default: iconMore(ox); break;
  }
  if (homeIdx == HP_LINK && linkUnreadTotal() > 0) linkBadge(ox + 64, 7, linkUnreadTotal());

  color(0);
  box(0, 36, W, 4);
  color(1);
  drawPageDots(HP_COUNT, homeIdx);

  if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
  present();
}

// =====================================================================
// EINSTELLUNGEN
// Jeder Bereich hat seine eigene Seite. Allgemeines (Helligkeit,
// Ausschalten) steht im Hauptmenü unter SETTINGS.
// Tippen = nächster Punkt, Halten = ändern, BACK = zurück zum Bereich
// NEW PET und RESET SCORES: 3 Sekunden halten
// =====================================================================

enum { SI_BRIGHT, SI_OFF, SI_GAMES, SI_RESET, SI_LOOK, SI_BUDDY24,
       SI_CLOCK, SI_CLOCK24, SI_PET, SI_PETLOOK, SI_NEWPET,
       SI_TLOOK, SI_TSTOP, SI_SLOOK, SI_SRESET, SI_EXIT, SI_DONE, SI_BACK, SI_NAME, SI_FLIP, SI_MSG, SI_LANG, SI_KEYS, SI_WLAN, SI_WPHONE, SI_WNAME, SI_WPASS, SI_WCITY, SI_WTEST, SI_WSYNC, SI_WFORGET, SI_WKEY, SI_WKEYS, SI_STYLE };

const char* const SET_TITLES[SP_COUNT] = {"SETTINGS", "ARCADE", "BUDDY", "CLOCK", "PET", "TIMER", "STOPWATCH", "WLAN"};
const int SET_MAX = 10;
// BACK = zurück in den Bereich.
// Stoppuhr: oben BACK (SI_EXIT) = zur CLOCK-Auswahl, unten OK (SI_DONE) = zur Stoppuhr
const uint8_t SET_ITEMS[SP_COUNT][SET_MAX] = {
  {SI_LANG, SI_BRIGHT, SI_OFF, SI_NAME, SI_KEYS, SI_FLIP, SI_MSG, SI_STYLE, SI_WLAN, 255},
  {SI_GAMES, SI_RESET, SI_BACK, 255, 255, 255, 255, 255, 255, 255},
  {SI_LOOK, SI_BUDDY24, SI_BACK, 255, 255, 255, 255, 255, 255, 255},
  {SI_CLOCK, SI_CLOCK24, SI_WSYNC, SI_BACK, 255, 255, 255, 255, 255, 255},
  {SI_PET, SI_PETLOOK, SI_NEWPET, SI_BACK, 255, 255, 255, 255, 255, 255},
  {SI_TLOOK, SI_TSTOP, SI_BACK, 255, 255, 255, 255, 255, 255, 255},
  {SI_EXIT, SI_SLOOK, SI_SRESET, SI_DONE, 255, 255, 255, 255, 255, 255},
  {SI_WPHONE, SI_WNAME, SI_WPASS, SI_WCITY, SI_WKEYS, SI_WTEST, SI_WSYNC, SI_WFORGET, SI_WKEY, SI_BACK},
};

int setPage = SP_MAIN;
int setIdx = 0;
bool setCards = false;     // Aussehen der Einstellungen: false = Liste, true = Karten (eine Seite pro Punkt)
float setSlide = 0;        // Seitenwechsel-Animation (nur Karten)
bool setGames = false;     // Unterseite "GAMES" offen
uint32_t setMsgUntil = 0;
const char* setMsg = "";

int setCount() {
  int n = 0;
  while (n < SET_MAX && SET_ITEMS[setPage][n] != 255) n++;
  return n;
}
int setItem() { return SET_ITEMS[setPage][setIdx]; }

void settingsMessage(const char* m) {
  setMsg = m;
  setMsgUntil = millis() + 1200;
}

void settingsOpenPage(int page) {
  setOrientation(false);
  mode = MODE_SETTINGS;
  setPage = page;
  setIdx = 0;
  setGames = false;
  blockButton(0);
}

void settingsOpen() { settingsOpenPage(SP_MAIN); }

// Zurück aus einer Unterseite (z. B. Uhr stellen)
void settingsReturn() {
  setOrientation(false);
  mode = MODE_SETTINGS;
  setGames = false;
  blockButton(0);
}

// BACK: zurück in den Bereich, zu dem die Seite gehört
void settingsBack() {
  switch (setPage) {
    case SP_ARCADE: mode = MODE_MENU; menuSlide = 0; blockButton(0); break;
    case SP_BUDDY: buddyOpen(); break;
    case SP_CLOCK: clockOpen(); break;
    case SP_PET: petOpen(); break;
    case SP_TIMER: timerOpen(); break;
    case SP_STOPW: stopwOpen(); break;
    case SP_NET: settingsOpenPage(SP_MAIN); break;
    default: goHome(); break;
  }
}

bool settingNeedsLongHold(int item) { return item == SI_NEWPET || item == SI_RESET || item == SI_WFORGET || item == SI_WKEY; }

void settingsUpdate(float dt) {
  if (setGames) {
    if (!gameListUpdate()) setGames = false;
    return;
  }
  if (setSlide > 0) setSlide = fmaxf(0.0f, setSlide - dt * 7.0f);
  if (btn.tap) {
    setIdx = (setIdx + 1) % setCount();
    setSlide = 1.0f;
  }
  int item = setItem();

  if (settingNeedsLongHold(item)) {
    if (held() && holdMs() >= 3000) {
      if (item == SI_WFORGET) {
        netForget();
        settingsMessage("FORGOTTEN!");
      } else if (item == SI_WKEY) {
        prefs.remove("aKey");                           // Chatbot-Schlüssel löschen
        settingsMessage("FORGOTTEN!");
      } else if (item == SI_RESET) {
        clearScores();
        settingsMessage("CLEARED!");
      } else {
        petNew();
        petSave();
        settingsMessage("NEW EGG!");
      }
      screenFlash(100);
      blockButton(0);
    }
    return;
  }

  if (!btn.longPress) return;
  switch (item) {
    case SI_BRIGHT:
      brightLevel = (brightLevel + 1) % 4;
      prefs.putInt("bright", brightLevel);
      applyContrast();
      break;
    case SI_OFF:
      autoOffIdx = (autoOffIdx + 1) % 4;
      prefs.putInt("aoff", autoOffIdx);
      break;
    case SI_GAMES:
      setGames = true;
      gameSel = 0;
      blockButton(0);
      break;
    case SI_LOOK:
      buddyLook = (buddyLook + 1) % BUDDY_LOOKS;
      prefs.putInt("bLook", buddyLook);
      break;
    case SI_BUDDY24:
      buddy24 = !buddy24;
      prefs.putInt("b24", buddy24 ? 1 : 0);
      break;
    case SI_CLOCK:
      clockSetOpen();
      break;
    case SI_CLOCK24:
      clock24 = !clock24;
      prefs.putInt("clk24", clock24 ? 1 : 0);
      break;
    case SI_PET:
      petSetLive(!petLive);
      break;
    case SI_PETLOOK:
      pet.look = (pet.look + 1) % PET_LOOKS;
      petSave();
      break;
    case SI_TLOOK:
      timerNextLook();
      break;
    case SI_TSTOP:
      timerStop();
      settingsMessage("STOPPED");
      break;
    case SI_SLOOK:
      swNextLook();
      break;
    case SI_SRESET:
      swReset();
      settingsMessage("RESET!");
      break;
    case SI_EXIT:
      clockHubOpen();
      break;
    case SI_NAME:
      keysOpen(KT_NAME, "NAME", devName, 10);
      break;
    case SI_WLAN:
      settingsOpenPage(SP_NET);
      break;
    case SI_WPHONE:
      netPortalOpen();
      break;
    case SI_WNAME:
      keysOpen(KT_WSSID, "WLAN NAME", netSsid, 32);
      break;
    case SI_WPASS:
      keysOpen(KT_WPASS, "PASSWORD", netPass, 63);
      break;
    case SI_WCITY: {
      char cb[40];
      wxCityGet(cb, sizeof(cb));
      keysOpen(KT_CITY, "CITY", cb, 24);
      break;
    }
    case SI_WKEYS:
      settingsMessage(prefs.getString("aKey", "").length() > 0 ? "KEY OK" : "NO KEY");
      break;
    case SI_WTEST:
      netOpenJob(NET_TEST);
      break;
    case SI_WSYNC:
      netOpenJob(NET_TIME);
      break;
    case SI_FLIP:
      flipScreen = !flipScreen;
      prefs.putInt("flip", flipScreen ? 1 : 0);
      setOrientation(false);
      break;
    case SI_KEYS:
      keyMorse = !keyMorse;
      prefs.putInt("kMorse", keyMorse ? 1 : 0);
      break;
    case SI_STYLE:
      setCards = !setCards;
      prefs.putInt("setCards", setCards ? 1 : 0);
      setSlide = 0;
      break;
    case SI_LANG:
      lang = 1 - lang;
      prefs.putInt("lang", lang);                 // bleibt auch nach dem Ausschalten gespeichert
      break;
    case SI_MSG:
      msgOn = !msgOn;
      prefs.putInt("msgOn", msgOn ? 1 : 0);
      linkApplyMsg();
      break;
    default:
      settingsBack();
      break;
  }
}

void settingLabel(int item, char* buf, int n) {
  switch (item) {
    case SI_BRIGHT:  snprintf(buf, n, tr("BRIGHT %d/4"), brightLevel + 1); break;
    case SI_OFF:     snprintf(buf, n, tr("OFF: %s"), tr(AUTO_OFF_NAMES[autoOffIdx])); break;
    case SI_GAMES:   snprintf(buf, n, tr("GAMES %d/%d"), visibleGames(), GAME_COUNT); break;
    case SI_RESET:   snprintf(buf, n, "%s", tr("RESET SCORES")); break;
    case SI_LOOK:    snprintf(buf, n, "LOOK: %s", tr(BUDDY_LOOK_NAMES[buddyLook])); break;
    case SI_BUDDY24: snprintf(buf, n, tr("ON: %s"), buddy24 ? "24/7" : "AUTO"); break;
    case SI_CLOCK:   snprintf(buf, n, "%s", tr("SET CLOCK")); break;
    case SI_CLOCK24: snprintf(buf, n, tr("ON: %s"), clock24 ? "24/7" : "AUTO"); break;
    case SI_PET:     snprintf(buf, n, tr("TIME: %s"), petLive ? "LIVE" : "PAUSE"); break;
    case SI_PETLOOK: snprintf(buf, n, "LOOK: %s", tr(PET_LOOK_NAMES[pet.look % PET_LOOKS])); break;
    case SI_NEWPET:  snprintf(buf, n, "%s", tr("NEW PET")); break;
    case SI_TLOOK:   snprintf(buf, n, "LOOK: %s", tr(timerLookName())); break;
    case SI_TSTOP:   snprintf(buf, n, "%s", tr("STOP TIMER")); break;
    case SI_SLOOK:   snprintf(buf, n, "LOOK: %s", tr(swLookName())); break;
    case SI_SRESET:  snprintf(buf, n, "RESET"); break;
    case SI_EXIT:    snprintf(buf, n, "%s", tr("BACK")); break;
    case SI_DONE:    snprintf(buf, n, "OK"); break;
    case SI_FLIP:    snprintf(buf, n, tr("ROTATE: %s"), flipScreen ? "180" : "0"); break;
    case SI_MSG:     snprintf(buf, n, "MSG: %s", tr(msgOn ? "ON" : "OFF")); break;
    case SI_WLAN:    snprintf(buf, n, "WLAN >"); break;
    case SI_WPHONE:  snprintf(buf, n, "%s", tr("PHONE SETUP")); break;
    case SI_WNAME:
      if (!netSsid[0]) snprintf(buf, n, "NAME: -");
      else if (strlen(netSsid) <= 6) snprintf(buf, n, "NAME %s", netSsid);
      else snprintf(buf, n, "%s", netSsid);
      break;
    case SI_WPASS:   snprintf(buf, n, "PASS: %s", netPass[0] ? "***" : "-"); break;
    case SI_WCITY: {
      char cb[40];
      wxCityGet(cb, sizeof(cb));
      if (!cb[0]) snprintf(buf, n, "CITY: -");
      else if (strlen(cb) <= 6) snprintf(buf, n, "CITY %s", cb);
      else snprintf(buf, n, "%s", cb);
      break;
    }
    case SI_WTEST:   snprintf(buf, n, "%s", tr("TEST WLAN")); break;
    case SI_WSYNC:   snprintf(buf, n, "%s", tr("SYNC TIME")); break;
    case SI_WFORGET: snprintf(buf, n, "%s", tr("FORGET WLAN")); break;
    case SI_WKEY:    snprintf(buf, n, "%s", tr("FORGET KEY")); break;
    case SI_WKEYS: {
      int kl = (int)prefs.getString("aKey", "").length();
      if (kl > 0) snprintf(buf, n, "KEY: %d", kl);        // nur die Länge, nie den Schlüssel selbst
      else snprintf(buf, n, "KEY: -");
      break;
    }
    case SI_KEYS:    snprintf(buf, n, tr("INPUT: %s"), keyMorse ? ".-." : "ABC"); break;
    case SI_STYLE:   snprintf(buf, n, tr("STYLE: %s"), tr(setCards ? "CARDS" : "LIST")); break;
    case SI_LANG:    snprintf(buf, n, tr("LANG: %s"), lang ? "DE" : "EN"); break;
    case SI_NAME:
      if (!devName[0]) snprintf(buf, n, "NAME: -");
      else if (strlen(devName) <= 6) snprintf(buf, n, "NAME %s", devName);
      else snprintf(buf, n, "%s", devName);
      break;
    default:         snprintf(buf, n, "%s", tr("BACK")); break;
  }
}

// Kleines Bild (16x16) für eine Einstellung, links oben bei (x, y)
void settingsIcon(int item, int x, int y) {
  int cx = x + 8, cy = y + 8;
  switch (item) {
    case SI_BRIGHT:                                   // Sonne
      disc(cx, cy, 3);
      line(cx, y, cx, y + 2); line(cx, y + 14, cx, y + 15);
      line(x, cy, x + 2, cy); line(x + 14, cy, x + 15, cy);
      line(x + 2, y + 2, x + 4, y + 4); line(x + 12, y + 12, x + 14, y + 14);
      line(x + 14, y + 2, x + 12, y + 4); line(x + 2, y + 14, x + 4, y + 12);
      break;
    case SI_OFF:                                      // Mond
      disc(cx - 1, cy, 6);
      color(0); disc(cx + 3, cy - 2, 5); color(1);
      break;
    case SI_GAMES:                                    // Spiele-Controller
      frame(x, y + 3, 16, 10);
      hline(x + 3, y + 8, 5); vline(x + 5, y + 6, 5);
      disc(x + 11, y + 6, 1); disc(x + 13, y + 9, 1);
      break;
    case SI_RESET: case SI_SRESET: case SI_NEWPET:    // Kreispfeil
      circle(cx, cy, 6);
      color(0); box(cx, cy - 8, 8, 5); color(1);
      line(cx, y, cx + 4, y + 2); line(cx, y + 4, cx + 4, y + 2);
      break;
    case SI_LOOK: case SI_PETLOOK: case SI_TLOOK: case SI_SLOOK:   // Auge
      line(x, cy, cx, y + 3); line(cx, y + 3, x + 15, cy);
      line(x, cy, cx, y + 13); line(cx, y + 13, x + 15, cy);
      disc(cx, cy, 2);
      break;
    case SI_BUDDY24: case SI_CLOCK24: case SI_CLOCK: case SI_WSYNC: case SI_PET:   // Uhr
      circle(cx, cy, 7);
      line(cx, cy, cx, cy - 5); line(cx, cy, cx + 3, cy + 1);
      break;
    case SI_TSTOP:                                    // Stopp
      box(x + 3, y + 3, 10, 10);
      break;
    case SI_EXIT: case SI_BACK: default:              // Pfeil zurück
      line(x + 2, cy, x + 14, cy);
      line(x + 2, cy, x + 7, cy - 5); line(x + 2, cy, x + 7, cy + 5);
      break;
    case SI_DONE:                                     // Haken
      line(x + 1, cy, x + 5, y + 12); line(x + 5, y + 12, x + 14, y + 3);
      line(x + 1, cy + 1, x + 5, y + 13); line(x + 5, y + 13, x + 14, y + 4);
      break;
    case SI_NAME:                                     // Person
      disc(cx, y + 4, 3);
      frame(x + 3, y + 9, 10, 6);
      break;
    case SI_FLIP:                                     // gedrehter Bildschirm
      frame(x + 2, y + 4, 12, 8);
      line(x + 3, y + 1, x + 8, y + 1); line(x + 8, y + 1, x + 6, y - 1 < 0 ? 0 : y - 1);
      line(x + 13, y + 15, x + 8, y + 15);
      break;
    case SI_MSG:                                      // Sprechblase
      frame(x, y + 1, 16, 10);
      line(x + 3, y + 11, x + 2, y + 15); line(x + 2, y + 15, x + 8, y + 11);
      pixel(x + 4, y + 6); pixel(x + 8, y + 6); pixel(x + 12, y + 6);
      break;
    case SI_LANG:                                     // Erdkugel
      circle(cx, cy, 7);
      vline(cx, y + 1, 14); hline(x + 1, cy, 14);
      circle(cx, cy, 3);
      break;
    case SI_KEYS:                                     // Tastatur
      frame(x, y + 3, 16, 10);
      for (int i = 0; i < 4; i++) { pixel(x + 3 + i * 3, y + 6); pixel(x + 3 + i * 3, y + 9); }
      hline(x + 4, y + 11, 8);
      break;
    case SI_WLAN: case SI_WNAME: case SI_WTEST:       // WLAN-Bögen
      for (int r = 3; r <= 11; r += 4) {
        for (float an = -0.9f; an <= 0.9f; an += 0.1f)
          pixel(cx + (int)lroundf(sinf(an) * r), y + 14 - (int)lroundf(cosf(an) * r));
      }
      disc(cx, y + 14, 1);
      break;
    case SI_WPHONE:                                   // Handy
      frame(x + 4, y, 8, 16);
      hline(x + 6, y + 2, 4); pixel(cx, y + 13);
      break;
    case SI_WPASS:                                    // Schloss
      frame(x + 2, y + 7, 12, 8);
      circle(cx, y + 5, 3);
      disc(cx, y + 11, 1);
      break;
    case SI_WCITY:                                    // Ortsmarke
      circle(cx, y + 6, 5);
      line(x + 3, y + 9, cx, y + 15); line(x + 13, y + 9, cx, y + 15);
      disc(cx, y + 6, 1);
      break;
    case SI_WFORGET:                                  // Kreuz im Kreis
      circle(cx, cy, 7);
      line(x + 5, y + 5, x + 11, y + 11); line(x + 11, y + 5, x + 5, y + 11);
      break;
    case SI_WKEY: case SI_WKEYS:                      // Schlüssel
      circle(x + 4, cy, 3);
      hline(x + 7, cy, 8);
      vline(x + 12, cy, 3); vline(x + 14, cy, 3);
      break;
    case SI_STYLE:                                    // Karten
      frame(x, y + 1, 11, 10);
      frame(x + 5, y + 5, 11, 10);
      break;
  }
}

// Karten-Ansicht: eine Seite pro Einstellung (wie bei LINK), Bild links, Name und Wert rechts, unten Punkte
void settingsDrawCard() {
  char buf[24];
  int ox = (int)(setSlide * W);
  int item = SET_ITEMS[setPage][setIdx];
  settingLabel(item, buf, sizeof(buf));
  font(FONT_SMALL);
  txt(ox + 1, 5, SET_TITLES[setPage]);
  hline(ox, 8, W);
  settingsIcon(item, ox + 3, 14);
  int tx = ox + 23;
  int tw = W - 23;
  char* colon = strchr(buf, ':');
  if (colon && colon[1] == ' ') {
    *colon = 0;
    const char* val = colon + 2;
    font(FONT_SMALL);
    txtRaw(tx, 19, buf);
    font(FONT_MID);
    if (widthRaw(val) > tw) font(FONT_SMALL);
    txtRaw(tx, 29, val);
  } else {
    font(FONT_SMALL);
    char* sp = strchr(buf, ' ');
    if (widthRaw(buf) > tw && sp) {                    // zu lang: auf zwei Zeilen
      *sp = 0;
      txtRaw(tx, 19, buf);
      txtRaw(tx, 27, sp + 1);
    } else {
      txtRaw(tx, 24, buf);
    }
  }
  color(0);
  box(0, 36, W, 4);
  color(1);
  drawPageDots(setCount(), setIdx);
}

void settingsDraw() {
  char buf[24];
  display.clearBuffer();
  if (setGames) {
    gameListDraw();
  } else if (setCards) {
    settingsDrawCard();
  } else {
    font(FONT_BIG);
    txtC(9, SET_TITLES[setPage]);
    hline(0, 11, W);
    font(FONT_MID);
    // Der Pfeil bleibt immer in der obersten Zeile, die Liste rollt darunter weiter (was als Nächstes kommt)
    int cnt = setCount();
    int rows = cnt < 3 ? cnt : 3;
    for (int r = 0; r < rows; r++) {
      int i = (setIdx + r) % cnt;
      int y = 20 + r * 8;
      settingLabel(SET_ITEMS[setPage][i], buf, sizeof(buf));
      if (r == 0) txt(1, y, ">");
      txt(8, y, buf);
    }
  }

  if (held() && holdMs() > 60) drawHoldBar(!setGames && settingNeedsLongHold(setItem()) ? 3000 : LONG_PRESS_MS);
  if ((int32_t)(setMsgUntil - millis()) > 0) {
    color(0);
    box(4, 14, 64, 19);
    color(1);
    frame(5, 15, 62, 17);
    font(FONT_MID);
    txtC(27, setMsg);
  }
  present();
}

// =====================================================================
// STROMSPAREN
// =====================================================================

// Buddy und Uhr dürfen auf dem Schreibtisch immer an bleiben
bool stayAwake() {
  return (mode == MODE_BUDDY && buddy24) || (mode == MODE_CLOCK && clock24) || timerKeepsAwake() || mode == MODE_LINK || mode == MODE_NET || netBusy();
}

void onWake() {
  if (mode == MODE_GAME) gameWake();
  if (mode == MODE_PET) petAdvance();
}

void goToSleep() {
  clockSave();
  if (petDirty) petSave();
  display.setPowerSave(1);
  if (lkRadio) {
    // Funk ist an (MSG: ON): nur der Bildschirm geht aus, das Gerät lauscht weiter.
    // Knopf oder neue Nachricht weckt es.
    msgWake = false;
    while (digitalRead(BUTTON) == HIGH && !msgWake) {
      linkTick();
      delay(20);
    }
    msgWake = false;
  } else {
#if USE_LIGHT_SLEEP
    gpio_wakeup_enable((gpio_num_t)BUTTON, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
    esp_light_sleep_start();
    gpio_wakeup_disable((gpio_num_t)BUTTON);
#else
    while (digitalRead(BUTTON) == HIGH) delay(20);
#endif
  }
  delay(20);
  btn.down = digitalRead(BUTTON) == LOW;
  btn.lastChange = millis();
  blockButton(300);
  lastActivity = millis();
  dimmed = false;
  applyContrast();
  display.setPowerSave(0);
  display.setFlipMode(0);                           // Spiegelung nach dem Aufwachen neu setzen
  onWake();
  lastMicros = micros();
  accUs = 0;
}

void handlePower() {
  uint32_t idle = millis() - lastActivity;
  bool dim = idle > DIM_AFTER_MS;
  if (dim != dimmed) {
    dimmed = dim;
    applyContrast();
  }
  uint32_t off = AUTO_OFF_MS[autoOffIdx];
  if (off > 0 && idle > off && !stayAwake()) goToSleep();
}

// =====================================================================
// SETUP UND HAUPTSCHLEIFE
// =====================================================================

void updateAll(float dt) {
  switch (mode) {
    case MODE_HOME:     homeUpdate(dt); break;
    case MODE_MENU:     menuUpdate(dt); break;
    case MODE_SETTINGS: settingsUpdate(dt); break;
    case MODE_GAME:     gameUpdate(dt); break;
    case MODE_BUDDY:    buddyUpdate(dt); break;
    case MODE_PET:      petUpdate(dt); break;
    case MODE_CLOCK:    clockUpdate(dt); break;
    case MODE_CLOCKSET: clockSetUpdate(dt); break;
    case MODE_RANDOM:   randomUpdate(dt); break;
    case MODE_CLOCKHUB: clockHubUpdate(dt); break;
    case MODE_TIMER:    timerUpdate(dt); break;
    case MODE_STOPW:    stopwUpdate(dt); break;
    case MODE_KEYS:     keysUpdate(dt); break;
    case MODE_NET:      netUpdate(dt); break;
    case MODE_WEATHER:  wxUpdate(dt); break;
    case MODE_ASK:      askUpdate(dt); break;
    case MODE_LINK:     linkUpdate(dt); break;
    case MODE_MORSE:    moHubUpdate(dt); break;
    case MODE_MORE:     moreUpdate(dt); break;
  }
}

void drawAll() {
  switch (mode) {
    case MODE_HOME:     homeDraw(); break;
    case MODE_MENU:     menuDraw(); break;
    case MODE_SETTINGS: settingsDraw(); break;
    case MODE_GAME:     gameDraw(); break;
    case MODE_BUDDY:    buddyDraw(); break;
    case MODE_PET:      petDraw(); break;
    case MODE_CLOCK:    clockDraw(); break;
    case MODE_CLOCKSET: clockSetDraw(); break;
    case MODE_RANDOM:   randomDraw(); break;
    case MODE_CLOCKHUB: clockHubDraw(); break;
    case MODE_TIMER:    timerDraw(); break;
    case MODE_STOPW:    stopwDraw(); break;
    case MODE_KEYS:     keysDraw(); break;
    case MODE_NET:      netDraw(); break;
    case MODE_WEATHER:  wxDraw(); break;
    case MODE_ASK:      askDraw(); break;
    case MODE_LINK:     linkDraw(); break;
    case MODE_MORSE:    moHubDraw(); break;
    case MODE_MORE:     moreDraw(); break;
  }
}

void appSetup() {
  pinMode(BUTTON, INPUT_PULLUP);

  display.setBusClock(800000);                       // schnelle Anzeige (wichtig für Cube Dash)
  display.begin();
  prefs.begin("arcade", false);

  brightLevel = clampi(prefs.getInt("bright", 3), 0, 3);
  autoOffIdx = clampi(prefs.getInt("aoff", 1), 0, 3);
  flipScreen = prefs.getInt("flip", 0) != 0;
  gameOff = prefs.getUInt("goff", 0) & ALL_GAMES;
  if (gameOff == ALL_GAMES) gameOff = 0;
  randomOff = prefs.getInt("rndOff", 0) != 0;
  loadScores();
  clockLoad();
  timerLoad();
  buddyLoad();
  moLoad();
  netLoad();
  petLoad();
  msgOn = prefs.getInt("msgOn", 1) != 0;
  lang = clampi(prefs.getInt("lang", 0), 0, 1);
  keyMorse = prefs.getInt("kMorse", 0) != 0;
  setCards = prefs.getInt("setCards", 0) != 0;
  ctLoad();
  if (msgOn) linkBoot();
  devName[0] = 0;
  prefs.getString("devName", devName, sizeof(devName));
  devName[sizeof(devName) - 1] = 0;
  bootNameUntil = devName[0] ? millis() + 2000 : 0;
  applyContrast();

  // Kein randomSeed(): der ESP32 nutzt dann echten Hardware-Zufall.

  btn.down = digitalRead(BUTTON) == LOW;
  blockButton(0);
  lastActivity = millis();
  // Kein Intro: direkt ins Hauptmenü, immer bei ARCADE
  homeIdx = HP_ARCADE;
  goHome();
  homeSlide = 0;
  lastMicros = micros();
}

void appLoop() {
  uint32_t now = micros();
  accUs += now - lastMicros;
  lastMicros = now;
  if (accUs < STEP_US) {
    delay(1);
    return;
  }
  if (accUs > STEP_US * 4) accUs = STEP_US * 4;

  pollButton();
  handlePower();
  clockTick();
  timerTick();
  netTick();
  if (lkRadio && mode != MODE_LINK) linkTick();    // Verbindung hält, auch während man eine SMS schreibt
  petBackground();

  // Feste Physikschritte: Sprünge sind immer gleich hoch
  while (accUs >= STEP_US) {
    accUs -= STEP_US;
    updateAll(STEP);
    clearButtonEvents();
  }
  drawAll();
}
