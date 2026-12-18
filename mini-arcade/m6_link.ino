// =====================================================================
// LINK: zwei Geräte per Funk verbinden (ESP-NOW, ohne Router)
//
// Hauptmenü > LINK: Alle Geräte, die LINK offen haben, erscheinen als Seiten
// (wie in den anderen Menüs: Bild, Beschriftung, Punkte) mit dem Namen aus
// SETTINGS > NAME. Tippen = nächste Seite, Halten = verbinden.
// Das andere Gerät muss beim ersten Mal bestätigen (Halten = ja, Tippen =
// nein). Bekannte Geräte (mit * markiert) werden gemerkt und verbinden
// sofort. Danach: SMS (Nachrichten schreiben und lesen), GAMES (Spiele zu zweit,
// siehe m7_linkgames.ino) und TEST (schickt eine Kurznachricht).
//
// Nachrichten wie beim Handy: In der Liste Halten = Chat mit dem Gerät öffnen.
// Schreiben geht direkt, ohne dass der andere zustimmen muss. Pro Gerät werden
// die letzten 10 Nachrichten gespeichert. Eine Spieleinladung steht im
// Chat (Spiel wählen: Chat > GAMES); wer sie annimmt,
// verbindet sich automatisch und das Spiel startet.
// Mit SETTINGS > MSG: ON läuft der Funk immer (Standard), neue Nachrichten
// zeigen oben rechts kurz einen Umschlag mit der Zahl der ungelesenen.
//
// Suchen und Anfragen laufen per Broadcast, alle Pakete tragen die Adresse des
// Empfängers. Nach dem Verbinden wird der Partner als Gegenstelle eingetragen
// und alles geht direkt an ihn (Funk bestätigt und wiederholt dann selbst).
// Läuft mit esp32 2.x und 3.x.
// Das Funkmodul ist nur an, solange LINK offen ist.
// =====================================================================

const uint8_t LK_MAGIC = 0xA7;
const int LK_HELLO = 1, LK_REQ = 2, LK_ACC = 3, LK_DENY = 4, LK_PING = 5, LK_MSG = 6, LK_ACK = 7, LK_BYE = 8, LK_SMS = 9, LK_INVITE = 11, LK_GAME = 12, LK_STREAM = 13;
const int LS_LIST = 0, LS_ASK = 1, LS_INCOMING = 2, LS_MENU = 3, LS_SOON = 4, LS_SMS = 5, LS_SMSVIEW = 6, LS_GAMES = 7, LS_PLAY = 8;
const int DP_START = 0, DP_WAIT = 1, DP_FIRE = 2, DP_SENT = 3, DP_RESULT = 4;   // Western-Duell
const int DU_FALSE = -2, DU_NONE = -1;                                         // Ergebnis: Fehlstart / noch offen
const int LK_DEV = 8;                  // so viele Geräte in der Liste
const int CT_N = 8;                   // so viele Chats (Kontakte) werden gemerkt
const int CT_MSG = 10;                 // so viele Nachrichten pro Chat
const uint32_t LK_INVITE_MS = 30000;   // so lange gilt eine Einladung
const int LK_CHAN = 13;                // Funkkanal fuer LINK (Router nutzen meist 1/6/11: Kanal 13 ist ruhiger)
const int LK_Q = 16;                   // Empfangs-Warteschlange
const uint32_t LK_GONE_MS = 8000;      // so lange ohne Lebenszeichen = weg (Liste)
const uint32_t LK_WEAK_MS = 2500;      // so lange still = "LINK WEAK" anzeigen (Verbindung bleibt)
const uint32_t LK_LOST_MS = 15000;     // so lange still = Verbindung verloren
const uint32_t LK_FIRST_MS = 9000;     // nach dem Verbinden muss spätestens dann das erste Paket kommen
const uint8_t LK_BCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

uint8_t lkMyMac[6];
int lkState = LS_LIST, lkSel = 0, lkSoon = 0;
uint8_t lkPeer[6];
char lkPeerName[12] = "";
bool lkPeerReg = false, lkHeard = false;       // Partner als Funk-Gegenstelle eingetragen / schon etwas von ihm gehört
uint8_t lkRegMac[6];
float lkSlide = 0;                            // Seitenwechsel-Animation
uint32_t lkLastHello = 0, lkLastPing = 0, lkLastSeen = 0, lkStateAt = 0, lkLastReq = 0;

// Geräte in der Nähe
uint8_t lkDevMac[LK_DEV][6];
char lkDevName[LK_DEV][12];
uint32_t lkDevSeen[LK_DEV];
bool lkDevUsed[LK_DEV];

// Chats (gemerkte Geräte mit ihren letzten Nachrichten)
Contact ct[CT_N];
uint32_t ctStamp = 0;
int lkChat = 0;                               // Chat, der gerade offen ist
bool lkLinked = false;                        // mit einem Gerät verbunden (für GAMES)
int lkAfter = 0;                              // Spiel-Nummer + 1, das nach dem Verbinden starten soll (0 = keins)
int lkGame = 0;                               // Spiel, das gerade läuft oder zuletzt gewählt wurde
int lkInvGame = 0;                            // Spiel der Einladung, die angekommen ist
int lkGamesBack = 0;                          // Spieleliste: 0 = aus dem Verbunden-Menü, 1 = aus dem Chat
int lgWins[LG_COUNT], lgLosses[LG_COUNT];     // Siege/Niederlagen pro Spiel (nur für die laufende Verbindung)
int lkInvFrom = -1;                           // Einladung angekommen von diesem Chat
uint32_t lkInvUntil = 0;
uint8_t lkInvOutMac[6];                       // Einladung, die ich geschickt habe
uint32_t lkInvOutUntil = 0;
int lkSmsSeq = -1;
uint8_t lkSmsMac[6];

// Liste in LINK: Geräte in der Nähe, danach gemerkte Chats
uint8_t lkLMac[LK_DEV + CT_N][6];
char lkLName[LK_DEV + CT_N][12];
bool lkLNear[LK_DEV + CT_N];

// Empfang (wird im Funk-Task gefüllt, im Hauptprogramm gelesen)
uint32_t lkHelloJit = 0;
uint8_t lkQMac[LK_Q][6];
LinkPkt lkQPkt[LK_Q];
volatile uint8_t lkQHead = 0, lkQTail = 0;

// Nachricht senden / empfangen
uint8_t lkSeq = 1;
bool lkPending = false;
uint8_t lkPendSeq = 0;
int lkPendTries = 0;
uint32_t lkPendAt = 0;
char lkPendText[24];
uint8_t lkPendDst[6];
int lkPendType = LK_MSG;
int lkRxSeq = -1;

// Ausgangs-Warteschlange für Chat-Nachrichten: bis zu OQ_N Nachrichten, die noch nicht angekommen sind.
// Sie werden nacheinander geschickt; klappt es nicht ("NO REPLY"), bleibt die Nachricht liegen und wird
// erneut versucht, sobald das Gerät wieder gesehen wird (oder nach 15 s). Nur im RAM (ein RESET leert sie).
const int OQ_N = 10;
uint8_t oqMac[OQ_N][6];
char oqText[OQ_N][24];
bool oqUsed[OQ_N];
uint32_t oqNext[OQ_N];
int oqCur = -1;                               // Eintrag, der gerade unterwegs ist (-1 = keiner)
char lkRxText[24] = "";
uint32_t lkRxUntil = 0, lkInfoUntil = 0;
char lkInfo[16] = "";

int smsView = 0;                      // Nachricht, die gerade ganz gelesen wird

// Western-Duell
int duPhase = DP_START, duMine = DU_NONE, duOpp = DU_NONE;
uint32_t duGoAt = 0, duSentAt = 0;

bool lkSame(const uint8_t* a, const uint8_t* b) { return memcmp(a, b, 6) == 0; }

bool linkConnected() { return lkLinked; }

// ---------------------------------------------------------------------
// Chats: pro Gerät die letzten CT_MSG Nachrichten (neueste zuerst), gespeichert
// ---------------------------------------------------------------------

int ctFind(const uint8_t* mac) {
  for (int i = 0; i < CT_N; i++) if (ct[i].used && lkSame(ct[i].mac, mac)) return i;
  return -1;
}

void ctSave(int i) {
  char k[6];
  snprintf(k, sizeof(k), "ct%d", i);
  if (ct[i].used) prefs.putBytes(k, &ct[i], sizeof(Contact));
  else if (prefs.isKey(k)) prefs.remove(k);
}

void ctLoad() {
  memset(ct, 0, sizeof(ct));
  for (int i = 0; i < CT_N; i++) {
    char k[6];
    snprintf(k, sizeof(k), "ct%d", i);
    if (prefs.getBytesLength(k) != sizeof(Contact)) continue;
    prefs.getBytes(k, &ct[i], sizeof(Contact));
    if (ct[i].n > CT_MSG) ct[i].n = CT_MSG;
    ct[i].name[11] = 0;
    for (int m = 0; m < CT_MSG; m++) ct[i].text[m][23] = 0;
    if (ct[i].stamp > ctStamp) ctStamp = ct[i].stamp;
  }
}

// Chat zu diesem Gerät holen oder neu anlegen (ist alles voll: den ältesten ersetzen)
int ctGet(const uint8_t* mac, const char* name) {
  int i = ctFind(mac);
  if (i < 0) {
    int slot = -1;
    for (int j = 0; j < CT_N; j++) {
      if (!ct[j].used) {
        slot = j;
        break;
      }
    }
    if (slot < 0) {
      for (int j = 0; j < CT_N; j++) {
        if (j == lkChat) continue;
        if (slot < 0 || ct[j].stamp < ct[slot].stamp) slot = j;
      }
    }
    memset(&ct[slot], 0, sizeof(Contact));
    ct[slot].used = 1;
    memcpy(ct[slot].mac, mac, 6);
    ct[slot].stamp = ++ctStamp;
    i = slot;
  }
  if (name && name[0]) {
    strncpy(ct[i].name, name, 11);
    ct[i].name[11] = 0;
  }
  return i;
}

void ctAdd(int i, const char* t, uint8_t from) {
  Contact& c = ct[i];
  int n = c.n < CT_MSG ? c.n : CT_MSG - 1;
  for (int k = n; k > 0; k--) {
    strcpy(c.text[k], c.text[k - 1]);
    c.from[k] = c.from[k - 1];
  }
  strncpy(c.text[0], t, 23);
  c.text[0][23] = 0;
  c.from[0] = from;
  if (c.n < CT_MSG) c.n++;
  c.stamp = ++ctStamp;
  ctSave(i);
}

int linkUnreadTotal() {
  int s = 0;
  for (int i = 0; i < CT_N; i++) if (ct[i].used) s += ct[i].unread;
  return s;
}

bool linkInvPending(int c) {
  return lkInvFrom == c && lkInvUntil != 0 && (int32_t)(lkInvUntil - millis()) > 0;
}

void ctForgetAll() {
  for (int i = 0; i < CT_N; i++) {
    ct[i].used = 0;
    ctSave(i);
  }
  lkInvFrom = -1;
}

void linkMyName(char* out) {
  if (devName[0]) {
    strncpy(out, devName, 11);
    out[11] = 0;
  } else {
    snprintf(out, 12, "ESP-%02X%02X", lkMyMac[4], lkMyMac[5]);
  }
}

void linkInfo(const char* t, uint32_t ms) {
  strncpy(lkInfo, t, sizeof(lkInfo) - 1);
  lkInfo[sizeof(lkInfo) - 1] = 0;
  lkInfoUntil = millis() + ms;
}

// ---------------------------------------------------------------------
// Funk
// ---------------------------------------------------------------------

void linkSend(int type, const uint8_t* dst, uint8_t seq, const char* text) {
  if (!lkRadio) return;
  LinkPkt p;
  memset(&p, 0, sizeof(p));
  p.magic = LK_MAGIC;
  p.type = type;
  p.seq = seq;
  memcpy(p.dst, dst, 6);
  char nm[12];
  linkMyName(nm);
  memcpy(p.name, nm, 11);
  if (text) strncpy(p.text, text, sizeof(p.text) - 1);
  const uint8_t* to = (lkPeerReg && lkSame(dst, lkRegMac)) ? dst : LK_BCAST;
  esp_now_send(to, (const uint8_t*)&p, sizeof(p));
}

// Zum Partner direkt senden (mit Bestätigung auf Funk-Ebene) statt an alle
void linkDelPeer() {
  if (!lkPeerReg) return;
  esp_now_del_peer(lkRegMac);
  lkPeerReg = false;
}

void linkAddPeer(const uint8_t* mac) {
  linkDelPeer();
  esp_now_peer_info_t peer;
  memset(&peer, 0, sizeof(peer));
  memcpy(peer.peer_addr, mac, 6);
  peer.channel = 0;
  peer.encrypt = false;
  esp_err_t r = esp_now_add_peer(&peer);
  if (r == ESP_OK || r == ESP_ERR_ESPNOW_EXIST) {
    memcpy(lkRegMac, mac, 6);
    lkPeerReg = true;
  }
}

// Zusage zweimal schicken, damit sie nicht verloren geht
void linkSendAcc(const uint8_t* dst) {
  linkSend(LK_ACC, dst, 0, NULL);
  linkSend(LK_ACC, dst, 0, NULL);
}

void linkPush(const uint8_t* mac, const uint8_t* data, int len) {
  if (len < (int)sizeof(LinkPkt) || data[0] != LK_MAGIC) return;
  uint8_t next = (lkQHead + 1) % LK_Q;
  if (next == lkQTail) return;
  memcpy(lkQMac[lkQHead], mac, 6);
  memcpy(&lkQPkt[lkQHead], data, sizeof(LinkPkt));
  lkQHead = next;
}

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
void linkOnRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  linkPush(info->src_addr, data, len);
}
#else
void linkOnRecv(const uint8_t* mac, const uint8_t* data, int len) {
  linkPush(mac, data, len);
}
#endif

bool linkRadioOn() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_ps(WIFI_PS_NONE);                    // Funk-Schlafmodus aus: sonst gehen Pakete verloren
  esp_wifi_set_channel(LK_CHAN, WIFI_SECOND_CHAN_NONE);
  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_recv_cb(linkOnRecv);
  esp_now_peer_info_t peer;
  memset(&peer, 0, sizeof(peer));
  memcpy(peer.peer_addr, LK_BCAST, 6);
  peer.channel = 0;
  peer.encrypt = false;
  esp_now_add_peer(&peer);
  WiFi.macAddress(lkMyMac);
  lkQHead = 0;
  lkQTail = 0;
  lkRadio = true;
  return true;
}

void linkRadioOff() {
  if (!lkRadio) return;
  esp_now_deinit();
  lkPeerReg = false;
  WiFi.mode(WIFI_OFF);
  lkRadio = false;
}

// ---------------------------------------------------------------------
// Gemerkte Geräte
// ---------------------------------------------------------------------

bool linkIsKnown(const uint8_t* mac) { return ctFind(mac) >= 0; }

// ---------------------------------------------------------------------
// Geräte in der Nähe
// ---------------------------------------------------------------------

bool oqFull() {
  for (int i = 0; i < OQ_N; i++) if (!oqUsed[i]) return false;
  return true;
}

bool oqAdd(const uint8_t* mac, const char* text) {
  for (int i = 0; i < OQ_N; i++) {
    if (oqUsed[i]) continue;
    memcpy(oqMac[i], mac, 6);
    strncpy(oqText[i], text, 23);
    oqText[i][23] = 0;
    oqNext[i] = 0;
    oqUsed[i] = true;
    return true;
  }
  return false;
}

// Gerät wurde gesehen: wartende Nachrichten an dieses Gerät gleich nochmal versuchen
void oqWake(const uint8_t* mac) {
  for (int i = 0; i < OQ_N; i++) if (oqUsed[i] && i != oqCur && lkSame(oqMac[i], mac)) oqNext[i] = 0;
}

void linkSeeDevice(const uint8_t* mac, const char* name) {
  oqWake(mac);
  int slot = -1, oldest = 0;
  for (int i = 0; i < LK_DEV; i++) {
    if (lkDevUsed[i] && lkSame(lkDevMac[i], mac)) {
      slot = i;
      break;
    }
    if (!lkDevUsed[i] && slot < 0) slot = i;
    if (lkDevUsed[i] && lkDevSeen[i] < lkDevSeen[oldest]) oldest = i;
  }
  if (slot < 0) slot = oldest;
  lkDevUsed[slot] = true;
  memcpy(lkDevMac[slot], mac, 6);
  memcpy(lkDevName[slot], name, 11);
  lkDevName[slot][11] = 0;
  lkDevSeen[slot] = millis();
  int c = ctFind(mac);
  if (c >= 0) {
    memcpy(ct[c].name, name, 11);
    ct[c].name[11] = 0;
  }
}

// Reihenfolge für die Liste: bekannte zuerst. Gibt die Anzahl zurück.
int linkOrder(int* order) {
  uint32_t now = millis();
  int n = 0;
  for (int pass = 0; pass < 2; pass++) {
    for (int i = 0; i < LK_DEV; i++) {
      if (!lkDevUsed[i]) continue;
      if (now - lkDevSeen[i] > LK_GONE_MS) {
        lkDevUsed[i] = false;
        continue;
      }
      bool known = linkIsKnown(lkDevMac[i]);
      if ((pass == 0) == known) order[n++] = i;
    }
  }
  return n;
}

// Liste für die Seiten: erst Geräte in der Nähe, dann gemerkte Chats ohne Funkkontakt
int linkBuildList() {
  int order[LK_DEV];
  int d = linkOrder(order);
  int n = 0;
  for (int i = 0; i < d; i++) {
    memcpy(lkLMac[n], lkDevMac[order[i]], 6);
    memcpy(lkLName[n], lkDevName[order[i]], 12);
    lkLNear[n++] = true;
  }
  for (int c = 0; c < CT_N; c++) {
    if (!ct[c].used) continue;
    bool dup = false;
    for (int i = 0; i < n; i++) if (lkSame(lkLMac[i], ct[c].mac)) dup = true;
    if (dup) continue;
    memcpy(lkLMac[n], ct[c].mac, 6);
    memcpy(lkLName[n], ct[c].name, 12);
    lkLNear[n++] = false;
  }
  return n;
}

// ---------------------------------------------------------------------
// Ablauf
// ---------------------------------------------------------------------

void linkGoList(const char* info) {
  linkDelPeer();
  lkSlide = 0;
  lkState = LS_LIST;
  lkSel = 0;
  lkStateAt = millis();
  if (lkLinked) lkPending = false;
  lkLinked = false;
  lkAfter = 0;
  if (info && info[0]) linkInfo(info, 1800);
}

void linkConnect(const uint8_t* mac, const char* name) {
  memcpy(lkPeer, mac, 6);
  strncpy(lkPeerName, name, 11);
  lkPeerName[11] = 0;
  ctSave(ctGet(mac, name));
  linkAddPeer(mac);
  lkLinked = true;
  lkAfter = 0;
  for (int i = 0; i < LG_COUNT; i++) {
    lgWins[i] = 0;
    lgLosses[i] = 0;
  }
  lkState = LS_MENU;
  lkSel = 0;
  lkSlide = 0;
  lkLastSeen = millis();
  lkHeard = false;
  lkLastPing = 0;
  lkPending = false;
  lkRxSeq = -1;
  screenFlash(80);
}

bool linkBoot() {
  if (lkRadio) return true;
  lkSeq = (uint8_t)random(1, 200);
  if (!linkRadioOn()) {
    linkRadioOff();
    return false;
  }
  linkGoList(NULL);
  lkLastHello = 0;
  return true;
}

void linkOpen() {
  setOrientation(false);
  mode = MODE_LINK;
  for (int i = 0; i < LK_DEV; i++) lkDevUsed[i] = false;
  lkRxUntil = 0;
  lkInfoUntil = 0;
  if (!linkBoot()) {
    goHome();
    return;
  }
  linkGoList(NULL);
  lkLastHello = 0;
  blockButton(0);
}

// SETTINGS > MSG wurde umgeschaltet
void linkApplyMsg() {
  if (msgOn) {
    linkBoot();
  } else if (lkRadio) {
    if (linkConnected()) linkSayBye();
    linkGoList(NULL);
    linkRadioOff();
  }
}

// Dem Partner Tschüss sagen und kurz warten, damit es auch rausgeht
void linkSayBye() {
  for (int i = 0; i < 3; i++) linkSend(LK_BYE, lkPeer, 0, NULL);
  delay(40);
}

void linkClose() {
  if (linkConnected()) linkSayBye();
  linkGoList(NULL);
  lkPending = false;
  lkInvOutUntil = 0;
  if (!msgOn) linkRadioOff();
  goHome();
}

void linkSendTextTo(const uint8_t* dst, const char* text, int type) {
  memcpy(lkPendDst, dst, 6);
  strncpy(lkPendText, text, sizeof(lkPendText) - 1);
  lkPendText[sizeof(lkPendText) - 1] = 0;
  lkPendType = type;
  lkPending = true;
  lkPendSeq = lkSeq++;
  lkPendTries = 0;
  lkPendAt = 0;
}

void linkSendText(const char* text, int type) { linkSendTextTo(lkPeer, text, type); }

// Nachricht oder Einladung ist angekommen (von irgendeinem Gerät, ohne Zustimmung)
void linkIncoming(const uint8_t* src, const char* name, int type, const char* text) {
  int c = ctGet(src, name);
  char t[24];
  strncpy(t, text, 23);
  t[23] = 0;
  int g = 0;
  if (type == LK_INVITE) {
    if (text[0] == 'G' && text[1] >= '0' && text[1] - '0' < LG_COUNT) g = text[1] - '0';
    snprintf(t, sizeof(t), tr("%s INVITE"), tr(LG[g].name));
  }
  bool viewing = mode == MODE_LINK && (lkState == LS_SMS || lkState == LS_SMSVIEW) && lkChat == c;
  if (!viewing) {
    if (ct[c].unread < 99) ct[c].unread++;
    popUntil = millis() + 5000;
  }
  ctAdd(c, t, 1);
  if (type == LK_INVITE) {
    lkInvFrom = c;
    lkInvGame = g;
    lkInvUntil = millis() + LK_INVITE_MS;
  }
  msgWake = true;
}

void linkOpenChat(int c) {
  lkChat = c;
  lkState = LS_SMS;
  lkSel = linkInvPending(c) ? 2 : 0;          // Verlauf zuerst, bei Einladung gleich zur Duell-Seite
  lkSlide = 0;
  if (ct[c].unread) {
    ct[c].unread = 0;
    ctSave(c);
  }
}

void linkSendTest() {
  char nm[12], t[24];
  linkMyName(nm);
  snprintf(t, sizeof(t), "HI FROM %s", nm);
  linkSendText(t, LK_MSG);
}

// Von der Tastatur aufgerufen (m6_keys.ino): Nachricht fertig geschrieben
void linkSmsDone(const char* text) {
  mode = MODE_LINK;
  setOrientation(false);
  lkState = LS_SMS;
  lkSel = 0;
  if (text[0] && ct[lkChat].used) {
    if (oqAdd(ct[lkChat].mac, text)) ctAdd(lkChat, text, 0);
    else linkInfo("QUEUE FULL", 1500);
  }
}

// ---------------------------------------------------------------------
// Spiele zu zweit: Start, Funk, Rückkehr zur Spieleliste (die Spiele selbst: m7_linkgames.ino)
// Funkpaket LK_GAME: text[0] = Spiel-Nummer als Ziffer, danach der Inhalt des Spiels
// ---------------------------------------------------------------------

void linkSendGame(const char* text) {
  char t[24];
  t[0] = (char)('0' + lkGame);
  strncpy(t + 1, text, 22);
  t[23] = 0;
  linkSendText(t, LK_GAME);
}

// Schneller Datenstrom (Pong): ohne Bestätigung, nur der neueste Stand zählt
void linkSendStream(const char* text) { linkSend(LK_STREAM, lkPeer, 0, text); }

void linkGameStart(int g) {
  lkGame = g;
  lkState = LS_PLAY;
  LG[g].start();
}

void linkToGames(const char* info) {
  lkState = LS_GAMES;
  lkSel = lkGame;
  lkSlide = 0;
  if (info && info[0]) linkInfo(info, 1500);
}

// Einladung zu einem Spiel an das Gerät des offenen Chats schicken
void linkGameInvite(int g) {
  char t[4];
  char m[24];
  int c = lkChat;
  snprintf(t, sizeof(t), "G%d", g);
  linkSendTextTo(ct[c].mac, t, LK_INVITE);
  memcpy(lkInvOutMac, ct[c].mac, 6);
  lkInvOutUntil = millis() + LK_INVITE_MS;
  snprintf(m, sizeof(m), tr("%s INVITE"), tr(LG[g].name));
  ctAdd(c, m, 0);
  lkState = LS_SMS;
  lkSel = 0;
}

void linkHandle(const uint8_t* src, const LinkPkt& p) {
  char name[12];
  memcpy(name, p.name, 11);
  name[11] = 0;
  if (p.type == LK_HELLO) {
    linkSeeDevice(src, name);
    return;
  }
  if (!lkSame(p.dst, lkMyMac)) return;
  if (linkConnected() && lkSame(src, lkPeer)) {                          // jedes Paket vom Partner = Lebenszeichen
    lkLastSeen = millis();
    lkHeard = true;
  }

  switch (p.type) {
    case LK_REQ:
      linkSeeDevice(src, name);
      if (linkConnected() && lkSame(src, lkPeer)) {
        linkSendAcc(src);                                  // schon verbunden: Antwort nochmal schicken
      } else if (lkState == LS_ASK && lkSame(src, lkPeer)) {
        linkSendAcc(src);                                  // beide fragen sich gleichzeitig
        linkConnect(src, name);
      } else if (mode == MODE_LINK && !linkConnected()) {   // Anfragen nur annehmen, wenn LINK offen ist
        bool invited = lkInvOutUntil != 0 && (int32_t)(lkInvOutUntil - millis()) > 0 && lkSame(src, lkInvOutMac);
        if (invited || (lkState == LS_LIST && linkIsKnown(src))) {
          lkInvOutUntil = 0;
          linkSendAcc(src);
          linkConnect(src, name);
        } else if (lkState == LS_LIST) {
          memcpy(lkPeer, src, 6);
          strncpy(lkPeerName, name, 11);
          lkPeerName[11] = 0;
          lkState = LS_INCOMING;
          lkStateAt = millis();
          screenFlash(60);
        }
      }
      break;
    case LK_ACC:
      if (lkState == LS_ASK && lkSame(src, lkPeer)) {
        int after = lkAfter;
        linkConnect(src, name);
        if (after > 0 && after <= LG_COUNT) linkGameStart(after - 1);
      }
      break;
    case LK_DENY:
      if (lkState == LS_ASK && lkSame(src, lkPeer)) linkGoList("DECLINED");
      break;
    case LK_PING:
      if (linkConnected() && lkSame(src, lkPeer)) lkLastSeen = millis();
      break;
    case LK_MSG:
      if (linkConnected() && lkSame(src, lkPeer)) {
        lkLastSeen = millis();
        linkSend(LK_ACK, src, p.seq, NULL);
        if (lkRxSeq != p.seq) {
          lkRxSeq = p.seq;
          memcpy(lkRxText, p.text, 23);
          lkRxText[23] = 0;
          lkRxUntil = millis() + 3000;
          screenFlash(150);
        }
      }
      break;
    case LK_SMS:
    case LK_INVITE:
      linkSend(LK_ACK, src, p.seq, NULL);
      if (lkSmsSeq != p.seq || !lkSame(lkSmsMac, src)) {
        lkSmsSeq = p.seq;
        memcpy(lkSmsMac, src, 6);
        linkIncoming(src, name, p.type, p.text);
      }
      break;
    case LK_GAME:
      if (linkConnected() && lkSame(src, lkPeer)) {
        int g = p.text[0] - '0';
        if (g < 0 || g >= LG_COUNT) break;
        if (lkState == LS_PLAY && g != lkGame) break;      // anderes Spiel als das laufende: ignorieren
        bool dup = lkRxSeq == p.seq;
        if (dup || LG[g].accept(p.text + 1)) {
          linkSend(LK_ACK, src, p.seq, NULL);              // Wiederholung: nur nochmal bestätigen
          if (!dup) {
            lkRxSeq = p.seq;
            if (lkState == LS_MENU) lkGamesBack = 0;
            lkGame = g;
            LG[g].onPacket(p.text + 1);
          }
        }
      }
      break;
    case LK_STREAM:
      if (linkConnected() && lkSame(src, lkPeer)) {
        lkLastSeen = millis();
        if (lkState == LS_PLAY && lkGame == LG_PONG) pongStream(p.text);
      }
      break;
    case LK_ACK:
      if (lkPending && p.seq == lkPendSeq && lkSame(src, lkPendDst)) {
        lkPending = false;
        if (lkPendType == LK_SMS && oqCur >= 0) {
          oqUsed[oqCur] = false;               // angekommen: aus der Warteschlange nehmen
          oqCur = -1;
        }
        if (lkState == LS_PLAY) {
          LG[lkGame].onAck();
        } else {
          linkInfo("SENT OK!", 1500);
          screenFlash(60);
        }
      }
      break;
    case LK_BYE:
      if (linkConnected() && lkSame(src, lkPeer)) linkGoList("DISCONNECTED");
      break;
    default:
      break;
  }
}

// Pakete lesen und regelmäßig senden (läuft auch, während die Tastatur offen ist)
void linkTick() {
  uint32_t now = millis();

  // Empfangene Pakete abarbeiten
  while (lkQTail != lkQHead) {
    uint8_t mac[6];
    LinkPkt p;
    memcpy(mac, lkQMac[lkQTail], 6);
    memcpy(&p, &lkQPkt[lkQTail], sizeof(p));
    lkQTail = (lkQTail + 1) % LK_Q;
    linkHandle(mac, p);
  }
  now = millis();                            // neu lesen: beim Abarbeiten sind Zeitstempel "in der Zukunft" entstanden

  // Regelmäßig senden
  bool connected = linkConnected();
  if (connected) {
    if (now - lkLastPing >= 300) {
      lkLastPing = now;
      linkSend(LK_PING, lkPeer, 0, NULL);
    }
    if (now - lkLastSeen > (lkHeard ? LK_LOST_MS : LK_FIRST_MS)) {
      linkGoList(lkHeard ? "LINK LOST" : "NO ANSWER");
      return;
    }
  } else {
    if (now - lkLastHello >= (mode == MODE_LINK ? 400UL : 900UL) + lkHelloJit) {   // im Hintergrund seltener melden
      lkLastHello = now;
      lkHelloJit = random(0, 200);                        // kleiner Zufall: zwei Geraete senden nie dauernd gleichzeitig
      linkSend(LK_HELLO, LK_BCAST, 0, NULL);
    }
  }
  if (lkPending && now - lkPendAt >= 250) {
    if (lkPendTries >= 20) {
      lkPending = false;
      if (lkPendType == LK_SMS && oqCur >= 0) {
        oqNext[oqCur] = now + 15000UL;         // später nochmal versuchen
        oqCur = -1;
        linkInfo("QUEUED", 1800);
      } else {
        linkInfo("NO REPLY", 1800);
      }
    } else {
      lkPendTries++;
      lkPendAt = now;
      linkSend(lkPendType, lkPendDst, lkPendSeq, lkPendText);
    }
  }
  // Wartende Chat-Nachrichten nacheinander losschicken
  if (!lkPending) {
    oqCur = -1;
    if (lkState != LS_PLAY) {
      for (int i = 0; i < OQ_N; i++) {
        if (oqUsed[i] && (int32_t)(now - oqNext[i]) >= 0) {
          oqCur = i;
          linkSendTextTo(oqMac[i], oqText[i], LK_SMS);
          break;
        }
      }
    }
  }
  if (lkState == LS_ASK) {
    if (now - lkLastReq >= 700) {
      lkLastReq = now;
      linkSend(LK_REQ, lkPeer, 0, NULL);
    }
    if (now - lkStateAt > 8000) linkGoList("NO ANSWER");
  }
  if (lkState == LS_INCOMING && now - lkStateAt > 8000) {
    linkSend(LK_DENY, lkPeer, 0, NULL);
    linkGoList(NULL);
  }
}

bool linkChatConnected() { return linkConnected() && lkSame(lkPeer, ct[lkChat].mac); }

// Spiel-Eintrag im Chat: Einladung annehmen, sonst die Spieleliste öffnen
void linkChatGame(uint32_t now) {
  if (lkPending) {
    linkInfo("WAIT...", 1000);
    return;
  }
  int c = lkChat;
  if (linkInvPending(c)) {
    int g = lkInvGame;
    lkInvUntil = 0;
    lkInvFrom = -1;
    if (linkChatConnected()) {
      linkGameStart(g);
      return;
    }
    if (linkConnected()) {
      linkSayBye();
      linkGoList(NULL);
    }
    memcpy(lkPeer, ct[c].mac, 6);
    strncpy(lkPeerName, ct[c].name, 11);
    lkPeerName[11] = 0;
    lkState = LS_ASK;
    lkStateAt = now;
    lkLastReq = 0;
    lkAfter = g + 1;
  } else {
    lkState = LS_GAMES;
    lkGamesBack = 1;
    lkSel = 0;
    lkSlide = 1.0f;
  }
}

void linkUpdate(float dt) {
  if (lkSlide > 0) lkSlide = fmaxf(0.0f, lkSlide - dt * 7.0f);
  linkTick();
  uint32_t now = millis();                   // erst nach linkTick lesen (dort entstehen neue Zeitstempel)

  // Bedienung
  if (lkState == LS_LIST) {
    int n = linkBuildList();
    int slots = n > 0 ? n : 1;               // ohne Gerät: eine "SEARCHING"-Seite
    int total = slots + 2;                   // Geräte, FORGET, BACK
    if (lkSel >= total) lkSel = 0;
    if (btn.tap) {
      lkSel = (lkSel + 1) % total;
      lkSlide = 1.0f;
    }
    if (btn.longPress) {
      blockButton(0);
      if (lkSel < n) {
        linkOpenChat(ctGet(lkLMac[lkSel], lkLName[lkSel]));
      } else if (lkSel == slots) {
        ctForgetAll();
        linkInfo("FORGOTTEN", 1500);
      } else if (lkSel == slots + 1) {
        linkClose();
      }
    }
  } else if (lkState == LS_ASK) {
    if (btn.tap || btn.longPress) {
      blockButton(0);
      linkGoList(NULL);
    }
  } else if (lkState == LS_INCOMING) {
    if (btn.longPress) {
      blockButton(0);
      uint8_t m[6];
      char nm[12];
      memcpy(m, lkPeer, 6);
      memcpy(nm, lkPeerName, 12);
      linkSendAcc(m);
      linkConnect(m, nm);
    } else if (btn.tap) {
      linkSend(LK_DENY, lkPeer, 0, NULL);
      linkGoList(NULL);
    }
  } else if (lkState == LS_MENU) {
    if (btn.tap) {
      lkSel = (lkSel + 1) % 4;
      lkSlide = 1.0f;
    }
    if (btn.longPress) {
      blockButton(0);
      if (lkSel == 0) {
        linkOpenChat(ctGet(lkPeer, lkPeerName));
      } else if (lkSel == 1) {
        lkState = LS_GAMES;
        lkGamesBack = 0;
        lkSel = 0;
        lkSlide = 1.0f;
      } else if (lkSel == 2) {
        linkSendTest();
      } else {
        linkSayBye();
        linkGoList(NULL);
      }
    }
  } else if (lkState == LS_SOON) {
    if (btn.tap || btn.longPress) {
      blockButton(0);
      lkState = LS_MENU;
    }
  } else if (lkState == LS_GAMES) {
    int total = LG_COUNT + 1;
    if (btn.tap) {
      lkSel = (lkSel + 1) % total;
      lkSlide = 1.0f;
    }
    if (btn.longPress) {
      blockButton(0);
      if (lkSel >= LG_COUNT) {
        if (lkGamesBack == 1) {
          lkState = LS_SMS;
          lkSel = 2;
        } else {
          lkState = LS_MENU;
          lkSel = 1;
        }
        lkSlide = 1.0f;
      } else if (lkPending) {
        linkInfo("WAIT...", 1000);
      } else if (linkConnected() && (lkGamesBack == 0 || linkChatConnected())) {
        linkGameStart(lkSel);
      } else {
        linkGameInvite(lkSel);
      }
    }
  } else if (lkState == LS_PLAY) {
    LG[lkGame].update(dt);
  } else if (lkState == LS_SMS) {
    // Seiten: 0 Verlauf (Halten = ganz lesen), 1 WRITE, 2 Spiel, 3 BACK
    if (btn.tap) {
      lkSel = (lkSel + 1) % 4;
      lkSlide = 1.0f;
    }
    if (btn.longPress) {
      blockButton(0);
      if (lkSel == 0) {
        if (ct[lkChat].n > 0) {
          smsView = 0;
          lkState = LS_SMSVIEW;
        }
      } else if (lkSel == 1) {
        if (oqFull()) linkInfo("QUEUE FULL", 1000);
        else keysOpen(KT_SMS, "MESSAGE", "", 23);
      } else if (lkSel == 2) {
        linkChatGame(now);
      } else if (linkConnected()) {
        lkState = LS_MENU;
        lkSel = 0;
      } else {
        lkState = LS_LIST;
        lkSel = 0;
        lkSlide = 1.0f;
      }
    }
  } else if (lkState == LS_SMSVIEW) {
    if (btn.tap) {
      int n = ct[lkChat].n;
      smsView = n > 0 ? (smsView + 1) % n : 0;
    }
    if (btn.longPress) {
      blockButton(0);
      lkState = LS_SMS;
      lkSel = 0;
    }
  }
}

// ---------------------------------------------------------------------
// Bildschirm
// ---------------------------------------------------------------------

// Zwei Geräte mit Funkwellen dazwischen (Hauptmenü-Vorschau)
void iconLink(int ox) {
  uint32_t t = millis();
  frame(ox + 8, 8, 17, 22);
  box(ox + 11, 11, 11, 8);
  box(ox + 13, 24, 7, 2);
  frame(ox + 47, 8, 17, 22);
  box(ox + 50, 11, 11, 8);
  box(ox + 52, 24, 7, 2);
  int k = (int)((t / 220) % 5);
  for (int i = 0; i < 3; i++) {
    if (k > i) {
      int x = ox + 30 + i * 5;
      int h = 3 + i * 2;
      vline(x, 19 - h, 2 * h);
    }
  }
}

// ---------------------------------------------------------------------
// Seiten im Stil der anderen Menüs: bewegtes Bild, kleine Beschriftung,
// Seiten-Punkte unten. Tippen = nächste Seite, Halten = auswählen.
// ---------------------------------------------------------------------

void linkCaption(int ox, const char* s) {
  font(FONT_SMALL);
  txt(ox + (W - textWidth(s)) / 2, 35, s);
}

// Funkwellen: k Bögen von (cx, cy) aus, dir = 1 nach rechts, -1 nach links
void linkWaves(int cx, int cy, int dir, int k) {
  for (int i = 0; i < k; i++) {
    int r = 4 + i * 4;
    for (float a = -0.8f; a <= 0.8f; a += 0.1f) {
      pixel(cx + dir * (int)lroundf(cosf(a) * r), cy + (int)lroundf(sinf(a) * r));
    }
  }
}

// Kleines Gerät: Rahmen mit Bildschirm. cx = Mitte, y = obere Kante
void linkMiniDevice(int cx, int y) {
  frame(cx - 5, y, 11, 15);
  box(cx - 3, y + 2, 7, 5);
  box(cx - 2, y + 10, 5, 2);
}

// Runde Marke mit Zahl (ungelesene Nachrichten), ab 10 "9+"
void linkBadgeText(int cx, int cy, const char* nb) {
  disc(cx, cy, 6);
  color(0);
  font(FONT_SMALL);
  txt(cx - textWidth(nb) / 2, cy + 2, nb);
  color(1);
}

void linkBadge(int cx, int cy, int n) {
  char nb[6];
  if (n > 9) strcpy(nb, "9+");
  else snprintf(nb, sizeof(nb), "%d", n);
  linkBadgeText(cx, cy, nb);
}

void linkPageDevice(int ox, const char* name, bool nearby, int unread) {
  char cap[12];
  int k = nearby ? (int)((millis() / 250) % 4) : 0;
  linkMiniDevice(ox + 36, 2);
  linkWaves(ox + 29, 9, -1, k);
  linkWaves(ox + 43, 9, 1, k);
  font(FONT_BIG);
  txtRaw(ox + (W - widthRaw(name)) / 2, 29, name);
  if (unread > 0) snprintf(cap, sizeof(cap), tr("%d NEW"), unread);
  else strcpy(cap, nearby ? "NEAR" : "OFFLINE");
  linkCaption(ox, cap);
  if (unread > 0) linkBadge(ox + 7, 7, unread);
}

void linkPageSearch(int ox) {
  int k = (int)((millis() / 300) % 4);
  linkMiniDevice(ox + 36, 6);
  linkWaves(ox + 29, 13, -1, k);
  linkWaves(ox + 43, 13, 1, k);
  linkCaption(ox, "SEARCHING");
}

void linkPageForget(int ox) {
  hline(ox + 26, 12, 20);
  box(ox + 33, 9, 6, 3);
  frame(ox + 28, 13, 16, 14);
  vline(ox + 32, 16, 8);
  vline(ox + 36, 16, 8);
  vline(ox + 40, 16, 8);
  linkCaption(ox, "FORGET ALL");
}

void linkPageBack(int ox, const char* label) {
  display.drawTriangle(ox + 22, 17, ox + 33, 8, ox + 33, 26);
  box(ox + 33, 13, 17, 8);
  linkCaption(ox, label);
}

void linkPageSms(int ox) {
  frame(ox + 20, 9, 32, 19);
  line(ox + 20, 9, ox + 36, 20);
  line(ox + 52, 9, ox + 36, 20);
  int c = ctFind(lkPeer);
  if (c >= 0 && ct[c].unread > 0) linkBadge(ox + 52, 9, ct[c].unread);
  linkCaption(ox, "SMS");
}

void linkPageGamepad(int ox, const char* caption) {
  frame(ox + 16, 11, 40, 16);
  hline(ox + 22, 19, 8);
  vline(ox + 26, 15, 8);
  disc(ox + 44, 17, 2);
  if (blink(350)) disc(ox + 49, 21, 2);
  else circle(ox + 49, 21, 2);
  linkCaption(ox, caption);
}

void linkPageTest(int ox) {
  uint32_t period = lkPending ? 350 : 900;
  int x = ox + 22 + (int)((millis() % period) * 28 / period);
  linkMiniDevice(ox + 12, 8);
  linkMiniDevice(ox + 60, 8);
  box(x, 14, 3, 3);
  linkCaption(ox, lkPending ? "SENDING" : "TEST");
}

// Empfangsbalken oben rechts
void linkDrawBars() {
  uint32_t age = millis() - lkLastSeen;
  int n = age < 1200 ? 3 : (age < LK_WEAK_MS ? 2 : (blink(300) ? 1 : 0));
  for (int i = 0; i < 3; i++) {
    int h = 2 + i * 2;
    if (i < n) box(62 + i * 3, 6 - h, 2, h);
    else pixel(62 + i * 3, 5);
  }
}

// Name des Partners oben links, Empfangsbalken oben rechts
void linkDrawTop() {
  font(FONT_SMALL);
  txtRaw(0, 5, lkPeerName);
  linkDrawBars();
}

void linkDrawDots(int total, int sel) {
  color(0);
  box(0, 36, W, 4);
  color(1);
  drawPageDots(total, sel);
}

void linkDrawList() {
  int n = linkBuildList();
  int slots = n > 0 ? n : 1;
  int total = slots + 2;
  int sel = lkSel >= total ? 0 : lkSel;
  int ox = (int)(lkSlide * W);
  if (sel < n) {
    int c = ctFind(lkLMac[sel]);
    linkPageDevice(ox, lkLName[sel], lkLNear[sel], c >= 0 ? ct[c].unread : 0);
  } else if (sel < slots) {
    linkPageSearch(ox);
  } else if (sel == slots) {
    linkPageForget(ox);
  } else {
    linkPageBack(ox, "BACK");
  }
  linkDrawDots(total, sel);
}

void linkDrawMenu() {
  int ox = (int)(lkSlide * W);
  switch (lkSel) {
    case 0: linkPageSms(ox); break;
    case 1: linkPageGamepad(ox, "GAMES"); break;
    case 2: linkPageTest(ox); break;
    default: linkPageBack(ox, "DISCONNECT"); break;
  }
  linkDrawTop();
  linkDrawDots(4, lkSel);
}

// Eine Nachricht als Sprechblase: erhaltene links mit Rahmen, gesendete rechts gefüllt
void linkChatBubble(int ox, int y, const char* t, bool mine) {
  char s[16];
  strncpy(s, t, 14);
  s[14] = 0;
  if (strlen(t) > 14) s[13] = '.';
  font(FONT_SMALL);
  int w = widthRaw(s) + 5;
  int x = ox + (mine ? W - w - 1 : 1);
  if (mine) {
    box(x, y, w, 8);
    color(0);
    txtRaw(x + 3, y + 6, s);
    color(1);
  } else {
    frame(x, y, w, 8);
    txtRaw(x + 3, y + 6, s);
  }
}

// Seite 1: Verlauf, die letzten drei Nachrichten (unten die neueste)
void linkPageChat(int ox) {
  Contact& c = ct[lkChat];
  font(FONT_SMALL);
  txtRaw(ox + 1, 5, c.name);
  hline(ox, 8, W);
  if (c.n == 0) {
    txt(ox + (W - textWidth("NO MESSAGES")) / 2, 24, "NO MESSAGES");
    return;
  }
  int cnt = c.n < 3 ? c.n : 3;
  for (int r = 0; r < cnt; r++) {
    int i = cnt - 1 - r;
    linkChatBubble(ox, 10 + r * 9, c.text[i], c.from[i] == 0);
  }
}

// Seite 2: Sprechblase mit blinkenden Punkten
void linkPageWrite(int ox) {
  frame(ox + 18, 8, 36, 18);
  line(ox + 25, 26, ox + 23, 31);
  line(ox + 23, 31, ox + 31, 26);
  int k = (int)((millis() / 300) % 4);
  for (int i = 0; i < 3; i++) {
    if (k > i || lkPending) disc(ox + 28 + i * 8, 17, 1);
  }
  linkCaption(ox, lkPending ? "SENDING" : "WRITE NEW");
}

// Seite 3: Spiele (Einladung annehmen oder Spieleliste öffnen)
void linkPageChatGame(int ox) {
  if (linkInvPending(lkChat)) {
    char cap[28];
    snprintf(cap, sizeof(cap), tr("ACCEPT %s"), LG[lkInvGame].name);
    LG[lkInvGame].icon(ox);
    linkCaption(ox, cap);
    if (blink(350)) linkBadgeText(ox + 62, 7, "!");
  } else {
    linkPageGamepad(ox, "GAMES");
  }
}

void linkDrawSms() {
  int ox = (int)(lkSlide * W);
  switch (lkSel) {
    case 0:
      linkPageChat(ox);
      if (linkChatConnected()) linkDrawBars();
      break;
    case 1: linkPageWrite(ox); break;
    case 2: linkPageChatGame(ox); break;
    default: linkPageBack(ox, "BACK"); break;
  }
  linkDrawDots(4, lkSel);
}

// Eine Nachricht ganz lesen, Tippen = nächste (ältere)
void linkDrawSmsView() {
  char buf[24], l1[16], l2[16];
  Contact& c = ct[lkChat];
  font(FONT_SMALL);
  snprintf(buf, sizeof(buf), "%s %s", tr(c.from[smsView] ? "FROM" : "TO"), c.name);
  txtRaw(1, 7, buf);
  snprintf(buf, sizeof(buf), "%d/%d", smsView + 1, c.n);
  txt(W - textWidth(buf) - 1, 7, buf);
  hline(0, 9, W);
  font(FONT_MID);
  strncpy(l1, c.text[smsView], 14);
  l1[14] = 0;
  l2[0] = 0;
  if (strlen(c.text[smsView]) > 14) {
    strncpy(l2, c.text[smsView] + 14, 14);
    l2[14] = 0;
  }
  txtCRaw(21, l1);
  txtCRaw(30, l2);
  font(FONT_SMALL);
  txtC(38, "TAP = NEXT");
}

void linkDrawGames() {
  int ox = (int)(lkSlide * W);
  if (lkSel < LG_COUNT) {
    LG[lkSel].icon(ox);
    linkCaption(ox, LG[lkSel].name);
  } else {
    linkPageBack(ox, "BACK");
  }
  if (linkConnected()) linkDrawTop();
  linkDrawDots(LG_COUNT + 1, lkSel);
}

void linkDraw() {
  char l1[16], l2[16];
  display.clearBuffer();
  switch (lkState) {
    case LS_GAMES:
      linkDrawGames();
      break;
    case LS_PLAY:
      LG[lkGame].draw();
      break;
    case LS_LIST:
      linkDrawList();
      break;
    case LS_ASK: {
      font(FONT_SMALL);
      txtC(8, "CALLING");
      font(FONT_BIG);
      txtCRaw(21, lkPeerName);
      font(FONT_SMALL);
      txtC(31, (millis() / 400) % 2 ? "..." : "..");
      txtC(38, "TAP = CANCEL");
      break;
    }
    case LS_INCOMING: {
      font(FONT_BIG);
      txtCRaw(11, lkPeerName);
      font(FONT_SMALL);
      txtC(20, "WANTS TO LINK");
      txtC(30, "HOLD = YES");
      txtC(37, "TAP = NO");
      break;
    }
    case LS_MENU:
      linkDrawMenu();
      break;
    case LS_SMS:
      linkDrawSms();
      break;
    case LS_SMSVIEW:
      linkDrawSmsView();
      break;
    default:
      font(FONT_BIG);
      txtC(16, "ARCADE");
      font(FONT_MID);
      txtC(28, "COMING SOON");
      break;
  }

  if (linkConnected() && millis() - lkLastSeen > LK_WEAK_MS && blink(600)) {
    font(FONT_SMALL);
    txtBoxC(22, "LINK WEAK");
  }
  if (lkInfoUntil && (int32_t)(lkInfoUntil - millis()) > 0) {
    font(FONT_MID);
    txtBoxC(38, lkInfo);
  }
  if ((int32_t)(lkRxUntil - millis()) > 0) {
    color(0);
    box(0, 6, W, 30);
    color(1);
    frame(1, 7, W - 2, 28);
    font(FONT_BIG);
    txtCRaw(18, lkPeerName);
    font(FONT_MID);
    strncpy(l1, lkRxText, 14);
    l1[14] = 0;
    l2[0] = 0;
    if (strlen(lkRxText) > 14) {
      strncpy(l2, lkRxText + 14, 14);
      l2[14] = 0;
    }
    txtCRaw(27, l1);
    txtCRaw(34, l2);
  }
  bool duelPlay = lkState == LS_PLAY && lkGame == 0 && (duPhase == DP_WAIT || duPhase == DP_FIRE || duPhase == DP_SENT);
  if (held() && holdMs() > 60 && lkState != LS_SOON && !duelPlay && !lgNoHoldBar()) drawHoldBar(LONG_PRESS_MS);
  present();
}
