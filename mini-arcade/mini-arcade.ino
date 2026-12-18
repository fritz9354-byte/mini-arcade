/*
  Mini Arcade - Copyright (c) 2026 fritz9354-byte
  Lizenz: CC BY-NC 4.0 (https://creativecommons.org/licenses/by-nc/4.0/)
  Nutzen und Aendern erlaubt, aber nur mit Namensnennung (Original: https://github.com/fritz9354-byte/mini-arcade)
  und nicht kommerziell. Aenderungen muessen als solche gekennzeichnet werden.
*/

/*
  =====================================================================
   MINI ARCADE  -  ESP32-C3 mit 0,42"-OLED (72 x 40 Pixel)
   Arcade, Desk-Buddy, Pet und Uhr in einem Gerät.
  =====================================================================

  HOCHLADEN MIT DER ARDUINO IDE
   1. Boardverwalter: Paket "esp32" von Espressif installieren.
   2. Board: "ESP32C3 Dev Module" (bei manchen Boards
      "Nologo ESP32C3 Super Mini").
   3. Bibliotheksverwalter: "U8g2" von olikraus installieren.
   4. Hochladen. Klappt es nicht: BOOT halten, kurz RESET drücken,
      BOOT loslassen und nochmal hochladen.

  DATEIEN (Tabs in der Arduino IDE)
   mini-arcade.ino      Grundlagen: Knopf, Zeichnen, Typen
   g1_ ... g29_     die Spiele (g3_dash.ino + geodash.h = Cube Dash)
   m1_arcade.ino    Spiele-Liste und Arcade-Menü
   m2_clock.ino     Uhr (von Hand einstellen oder per WLAN)
   m2_timer.ino     CLOCK-Auswahl, Timer, Stoppuhr
   m3_buddy.ino     Desk-Buddy (Roboter oder Katze)
   m4_pet.ino       Pet zum Pflegen
   m5_home.ino      Hauptmenü, Einstellungen, Stromsparen, Hauptschleife
   m6_keys.ino      Tastatur (Text eingeben mit einem Knopf)
   m6_link.ino      LINK: zwei Geräte per Funk (ESP-NOW) verbinden, Chat
   m7_linkgames.ino, m7_linkgames2.ino
                    Spiele zu zweit über LINK (Tabelle LG[]): Duell, Tic-Tac-Toe,
                    Vier gewinnt, Dart, Tap Race, Stop 5.0, Pong
   m8_lang.ino      Sprachen Englisch/Deutsch (Tabelle LANG_TAB, tr())
   m9_net.ino       WLAN (Zugangsdaten, Handy-Formular, Uhrzeit-Abgleich)
   m9_weather.ino   Wetter (open-meteo.com)
   m9_ask.ino       KI-Chatbot (Groq)
   g29_morse.ino    Morse-Lektionen und Morse-Hilfen (Hauptmenü MORSE)

  BEDIENUNG (nur der BOOT-Knopf)
   Überall: Tippen = weiter, Halten = auswählen
   Hauptmenü: ARCADE, MORSE, WEATHER, ASK, BUDDY, LINK, PET, CLOCK, SETTINGS (startet bei ARCADE)
   Die Punkte unten zeigen, auf welcher Seite man gerade ist.
   Nach Game Over / Level geschafft: Tippen = nochmal, Halten = Spiel-Auswahl
   (Hook: direkt nach dem Tod halten = Spiel-Auswahl; Cube Dash hat ein eigenes
    Menü: im Hauptmenü rechts nochmal tippen = BACK, dort Halten = zurück)
   Zurück ins Hauptmenü: RESET (Uhr, Pet und Einstellungen bleiben)
   Hauptmenü > SETTINGS: Helligkeit, Ausschalt-Zeit, Name,
                         Bildschirm drehen (ROTATE: 0 / 180)
   Jeder Bereich hat eigene Einstellungen:
     Arcade: vorletzte Seite = Zufallsspiel (Würfel),
             letzte Seite SETTINGS (Spiele/Zufall ausblenden, Rekorde löschen)
     Buddy:  Halten (Aussehen, 24/7)
     CLOCK:  erst Auswahl CLOCK / TIMER / STOPWATCH, darin Halten =
             Einstellungen. Zurück zur Auswahl: BACK-Seite nach den
             Uhr-Designs, BACK am Ende der Timer-Liste, BACK oben im
             Stoppuhr-Menü
     Pet:    Zahnrad-Symbol (LIVE/PAUSE, Aussehen BLOB/CUDDLY, neues Pet)
   Beim Reset NICHT gleichzeitig BOOT halten, sonst startet der ESP im
   Upload-Modus (Bildschirm bleibt schwarz). Dann einfach nochmal RESET.

  STROMSPAREN
   Nach 30 s ohne Knopfdruck wird das Display dunkler, nach der
   eingestellten Zeit (SETTINGS > OFF) geht es aus. Buddy und Uhr
   bleiben an, wenn sie auf ON: 24/7 stehen. Ein Knopfdruck weckt das
   Gerät. Im Schlaf ist USB getrennt: vor dem Hochladen aufwecken
   oder RESET drücken.
*/

#include <Arduino.h>
#include <U8g2lib.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <math.h>
#include "esp_sleep.h"
#include "esp_attr.h"
#include "driver/gpio.h"

// =====================================================================
// GRUNDEINSTELLUNGEN
// =====================================================================

// 1 = echter Stromsparmodus (Light Sleep), 0 = nur Display aus
#define USE_LIGHT_SLEEP 1

// Bildschirmdrehung: quer (wie bisher) und hochkant (für Hochkant-Spiele).
// Steht ein Hochkant-Spiel auf dem Kopf: U8G2_R1 gegen U8G2_R3 tauschen.
#define ROTATION_LANDSCAPE U8G2_R2
#define ROTATION_PORTRAIT  U8G2_R1
#define ROTATION_LANDSCAPE_FLIPPED U8G2_R0   // um 180 Grad gedreht (SETTINGS > ROTATE)
#define ROTATION_PORTRAIT_FLIPPED  U8G2_R3

#define FONT_BIG   u8g2_font_6x10_tr
#define FONT_MID   u8g2_font_5x7_tr
#define FONT_SMALL u8g2_font_4x6_tr

U8G2_SSD1306_72X40_ER_F_HW_I2C display(ROTATION_LANDSCAPE, U8X8_PIN_NONE, 6, 5);
Preferences prefs;

const int W = 72;
const int H = 40;
const int BUTTON = 9;
const int GROUND = 36;

const uint32_t DEBOUNCE_MS   = 15;
const uint32_t LONG_PRESS_MS = 600;
const uint32_t OVER_LOCK_MS  = 700;
const uint32_t DIM_AFTER_MS  = 30000;
const uint32_t STEP_US       = 16667;        // 60 Physikschritte pro Sekunde
const float    STEP          = 1.0f / 60.0f;

// =====================================================================
// TYPEN (alle hier oben, damit die Arduino IDE sauber kompiliert)
// =====================================================================

struct Button {
  bool down;        // Knopf gerade unten (entprellt)
  bool pressed;     // in diesem Schritt gedrückt
  bool released;    // in diesem Schritt losgelassen
  bool tap;         // kurzer Druck beendet
  bool longPress;   // Halte-Schwelle gerade erreicht
  bool blocked;     // ignorieren, bis der Knopf losgelassen wurde
  bool longFired;
  uint32_t downSince;
  uint32_t lastChange;
  uint32_t lockUntil;
};

enum Mode { MODE_HOME, MODE_MENU, MODE_SETTINGS, MODE_GAME,
            MODE_BUDDY, MODE_PET, MODE_CLOCK, MODE_CLOCKSET, MODE_RANDOM,
            MODE_CLOCKHUB, MODE_TIMER, MODE_STOPW, MODE_KEYS, MODE_LINK, MODE_MORSE, MODE_NET, MODE_WEATHER, MODE_ASK, MODE_MORE };
enum Phase { PH_READY, PH_PLAY, PH_DEAD, PH_OVER, PH_WIN };

// Einstellungs-Seiten (jeder Bereich hat eine eigene)
enum { SP_MAIN, SP_ARCADE, SP_BUDDY, SP_CLOCK, SP_PET, SP_TIMER, SP_STOPW, SP_NET, SP_COUNT };

struct Particle { float x, y, vx, vy; };

struct FbPipe { float x; int gapY; int gapH; bool scored; };

enum { DN_SMALL, DN_BIG, DN_DOUBLE, DN_BIRD_LOW, DN_BIRD_HIGH };
struct DnObstacle { float x; uint8_t type; bool active; };

struct HkAnchor { float x; float y; };
struct HkPad { float x; float y; int w; };
struct HkLevel {
  const HkAnchor* anchors;
  uint8_t anchorCount;
  const HkPad* pads;
  uint8_t padCount;
  float length;
};

struct CbBuilding { float x; int w; int roof; int crate; bool crateHit; };   // crate = Abstand vom Hausanfang, -1 = keine

struct StBlock { int16_t x; int16_t w; };

struct GsSection { float x; int len; uint8_t haz; uint8_t kind; };          // haz: 0 frei, 1 Boden, 2 Decke; kind: 0 Loch, 1 Block

struct FiFish { float x, y, vx; uint8_t type; };

enum { SH_SMALL, SH_ZIG, SH_BIG };
struct ShEnemy { float x, y, vy, t; uint8_t type; uint8_t hp; bool active; };   // t = Zeit (Zickzack)
struct ShShot { float x, y; bool active; };
struct SqPlat { float x; int w; int y; int spike; };                           // Squishy Jump: spike = Versatz des Stachels, -1 = keiner
struct SbObs { float x; uint8_t lane; uint8_t type; uint8_t w; bool on; };     // Train Run: type 0 Zug, 1 Sperre, 2 Münze
struct CrLane { uint8_t type; int8_t dir; uint8_t n; uint8_t w; uint8_t period; float speed; float off; };   // Chicken Hop: type 0 Gras, 1 Straße, 2 Fluss
struct CiBlk { float x, y, vx, vy; uint8_t w, h; bool on; };                    // Circle Runner: fliegender Block
struct WkSpike { float y; uint8_t side; uint8_t len; };                        // Wallkickers: side 0 links, 1 rechts, len 0 = unbenutzt
struct RdSeg { float x0, y0, x1, y1; bool solid; };                            // Stunt Car: Streckenstück, solid = false ist eine Lücke
struct LinkPkt { uint8_t magic; uint8_t type; uint8_t seq; uint8_t dst[6]; char name[12]; char text[24]; };   // Funk-Paket (LINK)
struct ShBoom { float x, y, t; };                                               // t = Restzeit
struct Contact { uint8_t used; uint8_t mac[6]; char name[12]; uint8_t n; uint8_t unread; uint8_t from[10]; char text[10][24]; uint32_t stamp; };   // Chat mit einem Gerät (LINK), from: 0 ich, 1 der andere

// 1-gegen-1-Spiel über LINK (Tabelle LG[] in m7_linkgames.ino)
struct LinkGameDef {
  const char* name;
  void (*icon)(int ox);                    // Vorschaubild (nur bis y = 35)
  void (*start)();                         // ich fange an und schicke den Start
  void (*update)(float dt);
  void (*draw)();
  bool (*accept)(const char* text);        // darf dieses Paket jetzt angenommen werden?
  void (*onPacket)(const char* text);      // neues Paket vom Partner (Text ohne Spiel-Nummer)
  void (*onAck)();                         // mein gesendetes Paket wurde bestätigt
};
const int LG_PONG = 6;                     // Nummer von PONG in LG[] (m6_link.ino braucht sie für die Funk-Datenströme)
const int LG_COUNT = 8;                    // Anzahl der Einträge in LG[]
extern const LinkGameDef LG[];

// Pet-Spielstand (wird komplett gespeichert)
struct PetData {
  uint8_t version;
  uint8_t stage;        // 0 Ei, 1 Baby, 2 Kind, 3 Groß
  float food, fun, energy, clean;     // 0..100
  uint8_t poop;         // Häufchen 0..3
  uint8_t sick;         // 1 = krank
  uint8_t asleep;       // 1 = schläft
  uint8_t look;         // Aussehen: 0 Blob, 1 Kuscheltier
  uint32_t age;         // gelebte Sekunden
  uint32_t lastTime;    // Uhrzeit (Sekunden) der letzten Berechnung
  uint32_t poopTimer;   // Sekunden bis zum nächsten Häufchen
  char name[9];
};

// Pet-Aussehen pro Stufe: Bild, Höhe, Breite, Augen (links x, rechts x, y), Mund (x, y), Arm-Zeile
struct PetShape { const char* const* rows; int8_t h, w, ex1, ex2, ey, mx, my, ay; };

struct GameDef {
  const char* name1;
  const char* name2;
  bool portrait;                 // true = Spiel läuft hochkant (40 x 72)
  void (*icon)(int ox);
  void (*start)();
  void (*update)(float dt);
  void (*draw)();
  int (*best)();                 // Rekord als Zahl (0 = noch keiner)
};

// =====================================================================
// GLOBALE ZUSTÄNDE
// =====================================================================

int scrW = W;
int scrH = H;

Button btn;
uint32_t lastActivity = 0;

Mode mode = MODE_HOME;
Phase phase = PH_READY;
uint32_t phaseStart = 0;
uint32_t flashUntil = 0;

uint32_t lastMicros = 0;
uint32_t accUs = 0;

const uint8_t BRIGHT_VALUES[4] = {8, 50, 140, 255};
const uint32_t AUTO_OFF_MS[4] = {60000UL, 180000UL, 600000UL, 0UL};
const char* const AUTO_OFF_NAMES[4] = {"1 MIN", "3 MIN", "10 MIN", "NEVER"};
int brightLevel = 3;
int autoOffIdx = 1;
bool dimmed = false;
bool flipScreen = false;           // Bildschirm um 180 Grad gedreht
bool keyMorse = false;              // SETTINGS > INPUT: Text per Morse-Code statt Auswahl-Tastatur eingeben
int lang = 0;                      // Sprache: 0 = Englisch, 1 = Deutsch (SETTINGS > LANG, siehe m8_lang.ino)
bool lkRadio = false;              // Funkmodul (LINK) ist an
bool msgOn = true;                 // SETTINGS > MSG: Funk immer an, Nachrichten kommen überall an
uint32_t popUntil = 0;             // Nachrichten-Brief blinkt bis dahin, danach bleibt er stehen
bool msgWake = false;              // neue Nachricht: Bildschirm aus dem Schlaf holen
char devName[12] = "";             // Gerätename (z. B. MAX), wird beim Start gezeigt

// Tastatur (m6_keys.ino): wofür sie gerade geöffnet ist, und ihre Zeichenreihe
const int KT_NAME = 0;             // Gerätename
const int KT_TODO = 1;             // neue Aufgabe in der To-do-Liste
const int KT_SMS = 2;              // Nachricht in LINK > SMS
// WLAN (m9_net.ino): hier, weil m5_home.ino früher übersetzt wird
const int NET_TEST = 0, NET_TIME = 1, NET_WEATHER = 2, NET_ASK = 3;
const int NS_IDLE = 0, NS_CONNECT = 1, NS_WORK = 2, NS_DONE = 3, NS_ERROR = 4;
volatile int netState = NS_IDLE;
volatile bool netCancelReq = false;
char netErr[24] = "";
bool netRestorePending = false;
char netSsid[34] = "";
char netPass[66] = "";
const int KT_WSSID = 3;            // WLAN-Name (Einstellungen > WLAN)
const int KT_WPASS = 4;            // WLAN-Passwort
const int KT_CITY = 5;             // Stadt für das Wetter
const int KT_ASK = 6;              // Frage an den Chatbot
const int KT_HANG = 7;             // Wort für Hangman zu zweit (LINK)
const int KEY_OK = 0;              // Reihenfolge: OK, SPC, DEL, MODE (Seite wechseln), dann die Zeichen der Seite
const int KEY_SPACE = 1;
const int KEY_DEL = 2;
const int KEY_MODE = 3;
const int KEY_FIRST = 4;           // erstes Zeichen der aktuellen Seite
const int KEY_MAX = 100;
const int CK_N = 5;                // Cookie: Anzahl Upgrades

// Rekorde
int bestFlappy = 0;
int bestDino = 0;
int bestHookT[3] = {0, 0, 0};      // Bestzeit in 1/100 s, 0 = noch keine
int bestHookE = 0;                 // beste Distanz im Endlos-Modus
int bestCana = 0;                  // Meter
int bestStack = 0;
int bestGs = 0;                    // Meter
int bestFish[5] = {0, 0, 0, 0, 0}; // Punkte je Zeit-Modus
int bestSnake = 0;
int bestShoot = 0;
int bestButton = 0;
int bestBounce = 0;
int bestSquishy = 0;
int bestSlots = 0;
int bestSubway = 0;
int bestCrossy = 0;
int bestCircle = 0;
int bestWall = 0;
int bestRider = 0;
int bestPong = 0;
int bestTtt = 0;
int bestHang = 0;
int bestBreak = 0;
int bestDart = 0;
int bestPinball = 0;
int bestMorse = 0;
uint32_t ckCookies = 0;            // Cookie: Stand wird gespeichert
int ckLevel[CK_N] = {0, 0, 0, 0, 0};

const char* const HOOK_KEYS[3] = {"hook1", "hook2", "hook3"};
const char* const FISH_KEYS[5] = {"fish0", "fish1", "fish2", "fish3", "fish4"};
const char* const CK_KEYS[CK_N] = {"ckL0", "ckL1", "ckL2", "ckL3", "ckL4"};

// Ausgeblendete Spiele (Bit gesetzt = im Menü versteckt).
// Neue Spiele sind dadurch automatisch sichtbar.
uint32_t gameOff = 0;
bool randomOff = false;            // Zufallsspiel-Seite ausgeblendet

// =====================================================================
// KLEINE HELFER
// =====================================================================

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

bool rectHit(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
  return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

bool blink(uint32_t period) { return (millis() / period) % 2 == 0; }

// =====================================================================
// KNOPF
// Reagiert sofort beim Drücken. Nach Spielstart, Tod oder Aufwachen
// zählt erst ein NEUER Druck (blockButton).
// =====================================================================

void clearButtonEvents() {
  btn.pressed = false;
  btn.released = false;
  btn.tap = false;
  btn.longPress = false;
}

// Ignoriert den Knopf, bis er losgelassen wurde, und zusätzlich ms lang.
void blockButton(uint32_t ms) {
  btn.blocked = btn.down;
  btn.lockUntil = millis() + ms;
  clearButtonEvents();
}

bool buttonReady() {
  return !btn.blocked && (int32_t)(millis() - btn.lockUntil) >= 0;
}

bool held() { return btn.down && !btn.blocked; }

uint32_t holdMs() { return held() ? millis() - btn.downSince : 0; }

void pollButton() {
  uint32_t now = millis();
  clearButtonEvents();
  bool raw = digitalRead(BUTTON) == LOW;

  if (raw != btn.down && now - btn.lastChange >= DEBOUNCE_MS) {
    btn.down = raw;
    btn.lastChange = now;
    lastActivity = now;
    if (raw) {
      btn.downSince = now;
      btn.longFired = false;
      if (buttonReady()) btn.pressed = true;
      else btn.blocked = true;
    } else {
      if (!btn.blocked) {
        btn.released = true;
        if (!btn.longFired) btn.tap = true;
      }
      btn.blocked = false;
    }
  }

  if (btn.down) lastActivity = now;

  if (held() && !btn.longFired && now - btn.downSince >= LONG_PRESS_MS) {
    btn.longFired = true;
    btn.longPress = true;
  }
}

// =====================================================================
// ZEICHNEN
// Eigene Funktionen mit Rand-Prüfung: U8g2s drawLine kann keine Punkte
// außerhalb des Bildschirms (das gab Striche und Ruckeln).
// =====================================================================

void color(uint8_t c) { display.setDrawColor(c); }

void pixel(int x, int y) {
  if (x >= 0 && y >= 0 && x < scrW && y < scrH) display.drawPixel(x, y);
}

void line(int x0, int y0, int x1, int y1) {
  int dx = abs(x1 - x0);
  int dy = -abs(y1 - y0);
  int sx = x0 < x1 ? 1 : -1;
  int sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (int i = 0; i < 300; i++) {
    pixel(x0, y0);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void box(int x, int y, int w, int h) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > scrW) w = scrW - x;
  if (y + h > scrH) h = scrH - y;
  if (w > 0 && h > 0) display.drawBox(x, y, w, h);
}

void hline(int x, int y, int w) { box(x, y, w, 1); }
void vline(int x, int y, int h) { box(x, y, 1, h); }

void frame(int x, int y, int w, int h) {
  if (w <= 0 || h <= 0) return;
  hline(x, y, w);
  hline(x, y + h - 1, w);
  vline(x, y, h);
  vline(x + w - 1, y, h);
}

void circle(int cx, int cy, int r) {
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    pixel(cx + x, cy + y); pixel(cx + y, cy + x);
    pixel(cx - y, cy + x); pixel(cx - x, cy + y);
    pixel(cx - x, cy - y); pixel(cx - y, cy - x);
    pixel(cx + y, cy - x); pixel(cx + x, cy - y);
    y++;
    if (err < 0) {
      err += 2 * y + 1;
    } else {
      x--;
      err += 2 * (y - x) + 1;
    }
  }
}

void disc(int cx, int cy, int r) {
  for (int dy = -r; dy <= r; dy++) {
    int dx = (int)sqrtf((float)(r * r - dy * dy) + 0.3f);
    hline(cx - dx, cy + dy, 2 * dx + 1);
  }
}

void font(const uint8_t* f) { display.setFont(f); }
// Eigene Texte (Namen, Chat-Nachrichten, Tastatur-Eingabe) dürfen nicht übersetzt werden: die Raw-Varianten
int widthRaw(const char* s) { return display.getStrWidth(s); }
void txtRaw(int x, int y, const char* s) { display.drawStr(x < 0 ? 0 : x, y, s); }
void txtCRaw(int y, const char* s) { txtRaw((scrW - widthRaw(s)) / 2, y, s); }

// textWidth und txt übersetzen den Text selbst (tr, m8_lang.ino): so wirkt die Sprache überall, wo Text gezeichnet wird
int textWidth(const char* s) { return display.getStrWidth(tr(s)); }
void txt(int x, int y, const char* s) { display.drawStr(x < 0 ? 0 : x, y, tr(s)); }
void txtC(int y, const char* s) { txt((scrW - textWidth(s)) / 2, y, s); }

// Text mittig mit schwarzem Kasten dahinter (immer lesbar)
void txtBoxC(int y, const char* s) {
  int w = textWidth(s) + 4;
  int x = (scrW - w) / 2;
  int a = display.getAscent();
  color(0);
  box(x, y - a - 1, w, a + 3);
  color(1);
  txt(x + 2, y, s);
}

void screenFlash(uint32_t ms) { flashUntil = millis() + ms; }

void invertScreen() {
  uint8_t* buf = display.getBufferPtr();
  int n = 8 * display.getBufferTileHeight() * display.getBufferTileWidth();
  for (int i = 0; i < n; i++) buf[i] ^= 0xFF;
}

// Ungelesene Nachricht oder Einladung: kleiner Brief auf schwarzem Kasten oben rechts.
// Die ersten 5 Sekunden blinkt er, danach bleibt er da, bis alles gelesen ist.
void drawMsgPopup() {
  if (linkUnreadTotal() <= 0) return;
  if ((int32_t)(popUntil - millis()) > 0 && !blink(250)) return;
  int x = scrW - 11;
  color(0);
  box(x, 0, 11, 9);
  color(1);
  frame(x + 2, 2, 7, 5);
  line(x + 2, 2, x + 5, 4);
  line(x + 8, 2, x + 5, 4);
}

void present() {
  drawMsgPopup();
  if ((int32_t)(flashUntil - millis()) > 0) invertScreen();
  display.sendBuffer();
}

// Boden mit Steinchen, die mitscrollen
void drawGround(float scroll) {
  hline(0, GROUND, W);
  int s = ((int)scroll) % 12;
  for (int x = -s; x < W + 12; x += 12) {
    pixel(x + 2, GROUND + 2);
    pixel(x + 7, GROUND + 3);
    pixel(x + 10, GROUND + 2);
  }
}

// Balken unten, der sich beim Halten füllt
void drawHoldBar(uint32_t needMs) {
  if (!held()) return;
  uint32_t t = holdMs();
  if (t > needMs) t = needMs;
  box(0, scrH - 2, (int)((uint32_t)scrW * t / needMs), 2);
}

void drawMedal(int cx, int cy, int medal) {
  line(cx - 3, cy - 8, cx, cy - 4);
  line(cx + 3, cy - 8, cx, cy - 4);
  if (medal == 3) {
    disc(cx, cy, 4);
    color(0);
    pixel(cx, cy);
    color(1);
  } else {
    circle(cx, cy, 4);
    if (medal == 2) disc(cx, cy, 2);
  }
}

// Unterste Zeile auf End-Bildschirmen: wechselt zwischen tapText und
// "HOLD = MENU", beim Halten füllt sich der Balken (Halten = Spiel-Auswahl)
void drawOverHint(int y, const char* tapText) {
  if (!buttonReady()) return;
  if (held() && holdMs() > 60) {
    drawHoldBar(LONG_PRESS_MS);
    return;
  }
  font(FONT_SMALL);
  txtC(y, (millis() / 1500) % 2 ? (scrW < W ? "HOLD=MENU" : "HOLD = MENU") : tapText);
}

// Für Spiele mit automatischem Neustart nach dem Tod (Dash, Hook)
void drawDeadHint() {
  if (held() && holdMs() > 60) {
    drawHoldBar(LONG_PRESS_MS);
    return;
  }
  font(FONT_SMALL);
  txtBoxC(39, "HOLD = MENU");
}

// Gemeinsamer Game-Over-Bildschirm
void drawOverScreen(const char* title, const char* l1, const char* l2, bool newBest, int medal) {
  display.clearBuffer();
  font(FONT_BIG);
  txtC(10, title);
  font(FONT_MID);
  txtC(21, l1);
  if (newBest) {
    if (blink(250)) txtC(30, "NEW BEST!");
  } else {
    txtC(30, l2);
  }
  if (medal > 0) drawMedal(65, 25, medal);
  drawOverHint(39, "TAP = AGAIN");
  present();
}

// =====================================================================
// SPIEL-ABLAUF, REKORDE, HELLIGKEIT
// =====================================================================

void setPhase(Phase p) {
  phase = p;
  phaseStart = millis();
}

uint32_t phaseMs() { return millis() - phaseStart; }

void setOrientation(bool portrait) {
  // Sicherheitsnetz gegen "spiegelverkehrt": schickt dem Display die Spiegel-Einstellung (Segment/COM-Richtung)
  // immer wieder neu. Eine gestörte Funkübertragung zum Display könnte sie sonst dauerhaft verstellen.
  display.setFlipMode(0);
  if (portrait) display.setDisplayRotation(flipScreen ? ROTATION_PORTRAIT_FLIPPED : ROTATION_PORTRAIT);
  else display.setDisplayRotation(flipScreen ? ROTATION_LANDSCAPE_FLIPPED : ROTATION_LANDSCAPE);
  scrW = portrait ? H : W;
  scrH = portrait ? W : H;
}

void applyContrast() {
  display.setContrast(dimmed ? 1 : BRIGHT_VALUES[brightLevel]);
}

void loadScores() {
  bestFlappy = prefs.getInt("flappy", 0);
  bestDino = prefs.getInt("dino2", 0);
  for (int i = 0; i < 3; i++) {
    bestHookT[i] = prefs.getInt(HOOK_KEYS[i], 0);
  }
  gdLoadScores();
  bestHookE = prefs.getInt("hookE", 0);
  bestCana = prefs.getInt("cana", 0);
  bestStack = prefs.getInt("stack", 0);
  bestGs = prefs.getInt("gsw", 0);
  for (int i = 0; i < 5; i++) bestFish[i] = prefs.getInt(FISH_KEYS[i], 0);
  bestSnake = prefs.getInt("snake", 0);
  bestShoot = prefs.getInt("shoot", 0);
  bestButton = prefs.getInt("abN", 0);
  bestBounce = prefs.getInt("bnLv", 0);
  bestSquishy = prefs.getInt("sqJ", 0);
  bestSlots = prefs.getInt("smP", 0);
  bestSubway = prefs.getInt("sbS", 0);
  bestCrossy = prefs.getInt("crR", 0);
  bestCircle = prefs.getInt("ciR", 0);
  bestWall = prefs.getInt("wkH", 0);
  bestRider = prefs.getInt("rdR", 0);
  bestPong = prefs.getInt("pgW", 0);
  bestTtt = prefs.getInt("ttW", 0);
  bestHang = prefs.getInt("hmS", 0);
  bestBreak = prefs.getInt("brS", 0);
  bestDart = prefs.getInt("dtS", 0);
  bestPinball = prefs.getInt("pbS", 0);
  bestMorse = prefs.getInt("moS", 0);
  ckCookies = prefs.getUInt("ckC", 0);
  for (int i = 0; i < CK_N; i++) ckLevel[i] = clampi(prefs.getInt(CK_KEYS[i], 0), 0, 99);
}

void clearScores() {
  const char* const keys[] = {"flappy", "dino", "dino2", "hook", "hookE", "cana", "stack", "gsw", "snake", "shoot", "abN", "bnLv", "ckC", "sqJ", "smP", "sbS", "crR", "ciR", "wkH", "rdR", "pgW", "ttW", "hmS", "brS", "dtS", "pbS", "moS"};
  for (int i = 0; i < (int)(sizeof(keys) / sizeof(keys[0])); i++) {
    if (prefs.isKey(keys[i])) prefs.remove(keys[i]);
  }
  for (int i = 0; i < 3; i++) {
    if (prefs.isKey(HOOK_KEYS[i])) prefs.remove(HOOK_KEYS[i]);
  }
  gdClearScores();
  for (int i = 0; i < 5; i++) {
    if (prefs.isKey(FISH_KEYS[i])) prefs.remove(FISH_KEYS[i]);
  }
  for (int i = 0; i < CK_N; i++) {
    if (prefs.isKey(CK_KEYS[i])) prefs.remove(CK_KEYS[i]);
  }
  loadScores();
}

// Pixelbild aus Text ('#' = Pixel), flip = gespiegelt
void drawSprite(const char* const* rows, int h, int x, int y, bool flip) {
  for (int r = 0; r < h; r++) {
    int w = strlen(rows[r]);
    for (int c = 0; c < w; c++) {
      if (rows[r][c] == '#') pixel(flip ? x + w - 1 - c : x + c, y + r);
    }
  }
}

// Game-Over für Hochkant-Spiele (nur 40 Pixel breit)
void drawOverPortrait(const char* t1, const char* t2, int value, const char* extra, int best, bool newBest) {
  char buf[16];
  display.clearBuffer();
  font(FONT_BIG);
  txtC(11, t1);
  txtC(22, t2);
  hline(4, 26, scrW - 8);
  font(FONT_SMALL);
  txtC(35, "SCORE");
  font(FONT_BIG);
  snprintf(buf, sizeof(buf), "%d", value);
  txtC(46, buf);
  font(FONT_SMALL);
  if (extra) txtC(54, extra);
  if (newBest) {
    if (blink(250)) txtC(62, "NEW BEST!");
  } else {
    snprintf(buf, sizeof(buf), tr("BEST %d"), best);
    txtC(62, buf);
  }
  drawOverHint(71, "TAP");
  present();
}

// Kleiner Text oben rechts mit schwarzem Kasten
void txtBoxR(int y, const char* s) {
  int w = textWidth(s);
  color(0);
  box(scrW - w - 2, y - 6, w + 2, 7);
  color(1);
  txt(scrW - w - 1, y, s);
}

// Explosions-Pixel (z. B. beim Würfel in Cube Dash)
const int PART_COUNT = 10;
Particle parts[PART_COUNT];

void partsSpawn(float x, float y) {
  for (int i = 0; i < PART_COUNT; i++) {
    float a = i * 6.2832f / PART_COUNT + random(0, 50) / 100.0f;
    float s = 25.0f + random(0, 35);
    parts[i].x = x;
    parts[i].y = y;
    parts[i].vx = cosf(a) * s;
    parts[i].vy = sinf(a) * s - 20.0f;
  }
}

void partsUpdate(float dt) {
  for (int i = 0; i < PART_COUNT; i++) {
    parts[i].vy += 90.0f * dt;
    parts[i].x += parts[i].vx * dt;
    parts[i].y += parts[i].vy * dt;
  }
}

void partsDraw() {
  for (int i = 0; i < PART_COUNT; i++) box((int)parts[i].x, (int)parts[i].y, 2, 2);
}

// =====================================================================
// START (die eigentliche Hauptschleife steht in m5_home.ino)
// =====================================================================

void setup() { appSetup(); }

void loop() { appLoop(); }
