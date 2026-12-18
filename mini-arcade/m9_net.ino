// =====================================================================
// WLAN (Heim-WLAN für Uhrzeit, Wetter, Chatbot)
//
// - Zugangsdaten stehen in prefs (nie im Code): wSsid, wPass; dazu wCity, wTz, aKey (Handy-Formular).
// - Eingabe: SETTINGS > WLAN > NAME / PASS (Tastatur) oder PHONE SETUP (Handy-Formular):
//   Das Gerät macht kurz einen eigenen Hotspot "MINI-ARCADE" (mit Code auf dem Bildschirm) auf,
//   das Handy öffnet 192.168.4.1 und trägt WLAN-Name, Passwort, Stadt, Zeitzone und den Schlüssel ein.
// - Abfragen (netStart) laufen in einem eigenen Task: erst LINK-Funk aus, dann WLAN, Auftrag, WLAN aus,
//   LINK wieder an (netTick). Der Bildschirm bleibt bedienbar, Halten = abbrechen.
// - Aufträge: NET_TEST (nur verbinden), NET_TIME, NET_WEATHER, NET_ASK (kommen in den nächsten Schritten).
// =====================================================================

#include <WebServer.h>
#include <DNSServer.h>
#include <esp_sntp.h>

const int NSC_JOB = 0, NSC_PORTAL = 1;
const uint32_t NET_CONNECT_MS = 12000;
const uint32_t NET_PORTAL_MS = 300000UL;
const uint32_t NET_STACK = 16384;
const char* const NET_TZ_DEFAULT = "CET-1CEST,M3.5.0,M10.5.0/3";    // Deutschland, Österreich, Schweiz

int netJob = NET_TEST;
bool netSilent = false;                               // Auftrag im Hintergrund (ohne eigenen Bildschirm)
char netTz[48] = "";
volatile bool netTimeGot = false;
volatile int netTimeH = 0, netTimeM = 0, netTimeS = 0;
uint32_t netAutoNext = 6000;                          // nächster Versuch für den automatischen Zeitabgleich
uint32_t netLastSync = 0;                             // millis() des letzten gelungenen Abgleichs (0 = noch keiner)
uint32_t netDoneAt = 0, netStartedAt = 0;
int netScreen = NSC_JOB;

// Handy-Formular
WebServer netWeb(80);
DNSServer netDns;
bool netPortalOn = false, netPortalSaved = false, netWebReady = false;
uint32_t netPortalAt = 0, netPortalSavedAt = 0;
char netCode[12] = "";

void netLoad() {
  netSsid[0] = 0;
  netPass[0] = 0;
  prefs.getString("wSsid", netSsid, sizeof(netSsid));
  prefs.getString("wPass", netPass, sizeof(netPass));
  netSsid[sizeof(netSsid) - 1] = 0;
  netPass[sizeof(netPass) - 1] = 0;
}

bool netHasCreds() { return netSsid[0] != 0; }
const char* netSsidText() { return netSsid; }
bool netHasPass() { return netPass[0] != 0; }

void netSavePass(const char* p) {
  prefs.putString("wPass", p);
  netLoad();
}

void netSaveSsid(const char* s) {
  prefs.putString("wSsid", s);
  netLoad();
}

// Nur WLAN vergessen (Stadt, Zeitzone und Schlüssel bleiben)
void netForget() {
  prefs.remove("wSsid");
  prefs.remove("wPass");
  netLoad();
}

void netSetErr(const char* e) {
  strncpy(netErr, e, sizeof(netErr) - 1);
  netErr[sizeof(netErr) - 1] = 0;
}

bool netBusy() { return netState == NS_CONNECT || netState == NS_WORK; }

// ---------------------------------------------------------------------
// LINK-Funk pausieren und wieder starten
// ---------------------------------------------------------------------

void netPauseLink() {
  if (linkConnected()) linkSayBye();
  linkGoList(NULL);
  lkPending = false;
  linkRadioOff();
}

void netResumeLink() {
  if (msgOn) linkBoot();
}

// ---------------------------------------------------------------------
// Auftrag im eigenen Task
// ---------------------------------------------------------------------

// Läuft im Task, WLAN ist verbunden. true = gut gegangen, sonst netSetErr(...)
bool netRunJob(int job) {
  if (job == NET_TIME) {
    struct tm ti;
    if (!netNtp(&ti)) {
      IPAddress ip;
      netSetErr(WiFi.hostByName("pool.ntp.org", ip) ? "NO TIME" : "NO DNS");
      return false;
    }
    netTimeH = ti.tm_hour;
    netTimeM = ti.tm_min;
    netTimeS = ti.tm_sec;
    netTimeGot = true;
    return true;
  }
  if (job == NET_WEATHER) return wxFetchJob();
  if (job == NET_ASK) return askFetchJob();
  return true;                                        // NET_TEST: Verbinden genügt
}

void netTask(void* arg) {
  (void)arg;
  WiFi.mode(WIFI_STA);
  WiFi.begin(netSsid, netPass);
  uint32_t t0 = millis();
  wl_status_t st = WL_IDLE_STATUS;
  bool noSsid = false, badPass = false;
  while (millis() - t0 < NET_CONNECT_MS) {
    st = WiFi.status();
    if (st == WL_CONNECTED || netCancelReq) break;
    if (st == WL_NO_SSID_AVAIL) noSsid = true;
    if (st == WL_CONNECT_FAILED) badPass = true;
    vTaskDelay(100 / portTICK_PERIOD_MS);
  }
  bool ok = false;
  if (netCancelReq) {
    netSetErr("CANCELLED");
  } else if (st != WL_CONNECTED) {
    netSetErr(badPass ? "WRONG PASSWORD" : (noSsid ? "NO NETWORK" : "NO CONNECTION"));
  } else {
    // WLAN steht, aber erst wenn das Gerät eine eigene Adresse (IP) hat, geht das Internet
    uint32_t t1 = millis();
    while (WiFi.localIP() == IPAddress(0, 0, 0, 0) && millis() - t1 < 6000 && !netCancelReq) vTaskDelay(100 / portTICK_PERIOD_MS);
    vTaskDelay(500 / portTICK_PERIOD_MS);               // DNS-Adresse vom Router ankommen lassen
    netState = NS_WORK;
    ok = netRunJob(netJob);
    if (!ok && !netErr[0]) netSetErr("FAILED");
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  netState = ok ? NS_DONE : NS_ERROR;                 // zuletzt setzen: danach ist der Funk frei
  vTaskDelete(NULL);
}

// Uhrzeit aus dem Internet holen (läuft im WLAN-Task bei bestehendem WLAN). Ist die Systemzeit schon gestellt, wird sie genommen.
// Die erste Anfrage geht manchmal verloren, deshalb wird bis zu 4 Mal neu gefragt (je 3 s).
bool netNtp(struct tm* out) {
  struct tm tmp;
  if (!out) out = &tmp;
  if (time(NULL) > 1700000000L && getLocalTime(out, 100)) return true;     // schon gestellt (nach Nov. 2023)
  for (int a = 0; a < 4 && !netCancelReq; a++) {
    configTzTime(netTz, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
    uint32_t t0 = millis();
    while (millis() - t0 < 3000 && !netCancelReq) {
      if (getLocalTime(out, 250) && out->tm_year > 120) {                  // Jahr > 2020: Zeit ist echt
        esp_sntp_stop();
        return true;
      }
    }
  }
  esp_sntp_stop();
  return false;
}

// Systemzeit für die Zertifikatsprüfung (HTTPS) sicherstellen. Ohne richtige Uhr sieht jedes Zertifikat "noch nicht gültig" aus.
// Nach dem Abruf bleibt die Zeit bis zum Neustart stehen.
bool netEnsureSysTime() {
  if (netNtp(NULL)) return true;
  return false;
}

// Auftrag starten. false = geht nicht (läuft schon oder kein WLAN gespeichert)
bool netStart(int job) {
  if (netBusy() || netPortalOn) return false;
  if (!netHasCreds()) return false;
  netPauseLink();
  netJob = job;
  netSilent = false;
  netTimeGot = false;
  prefs.getString("wTz", netTz, sizeof(netTz));
  if (!netTz[0]) strncpy(netTz, NET_TZ_DEFAULT, sizeof(netTz) - 1);
  netTz[sizeof(netTz) - 1] = 0;
  netCancelReq = false;
  netErr[0] = 0;
  netState = NS_CONNECT;
  netRestorePending = true;
  netDoneAt = 0;
  netStartedAt = millis();
  if (xTaskCreate(netTask, "net", NET_STACK, NULL, 1, NULL) != pdPASS) {
    netSetErr("NO MEMORY");
    netState = NS_ERROR;
  }
  return true;
}

// Jede Runde aufrufen (appLoop): ist der Auftrag fertig, kommt LINK wieder
void netTick() {
  if (netRestorePending && (netState == NS_DONE || netState == NS_ERROR)) {
    netRestorePending = false;
    netResumeLink();
    netDoneAt = millis();
    if (netJob == NET_TIME && netState == NS_DONE && netTimeGot) {
      netTimeGot = false;
      clockSetFromNet(netTimeH, netTimeM, netTimeS);
      netLastSync = millis() ? millis() : 1;
    }
    if (netSilent) {                                  // Hintergrund: kein Bildschirm, Fehler leise
      if (netState == NS_ERROR) netAutoNext = millis() + 1800000UL;   // später nochmal (30 min)
      netState = NS_IDLE;
      netDoneAt = 0;
      netSilent = false;
    }
  }
  // Automatischer Zeitabgleich: nach dem Einstecken und danach alle 24 Stunden
  if (!netBusy() && !netPortalOn && mode == MODE_HOME && netHasCreds() && (int32_t)(millis() - netAutoNext) >= 0) {
    bool due = !clkValid || netLastSync == 0 || millis() - netLastSync > 86400000UL;
    netAutoNext = millis() + 600000UL;
    if (due && netStart(NET_TIME)) netSilent = true;
  }
}

// ---------------------------------------------------------------------
// Handy-Formular
// ---------------------------------------------------------------------

String netEsc(const String& s) {
  String r = s;
  r.replace("&", "&amp;");
  r.replace("<", "&lt;");
  r.replace(">", "&gt;");
  r.replace("\"", "&quot;");
  return r;
}

String netPage(const char* msg) {
  bool de = lang == 1;
  String tz = prefs.getString("wTz", NET_TZ_DEFAULT);
  String h = "<!DOCTYPE html><html><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
             "<title>MINI ARCADE</title><style>body{font-family:sans-serif;max-width:420px;margin:16px auto;padding:0 12px}"
             "input,select,button{width:100%;font-size:18px;padding:8px;margin:4px 0 14px;box-sizing:border-box}"
             "button{background:#222;color:#fff;border:0;border-radius:6px}small{color:#666}.m{background:#dfd;padding:8px;border-radius:6px}</style>"
             "</head><body><h2>MINI ARCADE</h2>";
  if (msg && msg[0]) h += String("<p class=m>") + msg + "</p>";
  h += "<form method=POST action=/save>";
  h += String("<label>") + (de ? "WLAN-Name" : "WLAN name") + "</label><input name=ssid maxlength=32 value=\"" + netEsc(String(netSsid)) + "\">";
  h += String("<label>") + (de ? "WLAN-Passwort" : "WLAN password") + "</label><input name=pass type=password maxlength=63 placeholder=\"" +
       (de ? "leer = unverändert" : "empty = unchanged") + "\">";
  h += String("<label>") + (de ? "Stadt (Wetter)" : "City (weather)") + "</label><input name=city maxlength=39 value=\"" +
       netEsc(prefs.getString("wCity", "")) + "\">";
  h += String("<label>") + (de ? "Zeitzone" : "Time zone") + "</label><select name=tz>";
  static const char* const TZ_LABEL[] = {"Berlin, Wien, Zürich, Paris", "London, Lissabon", "Athen, Helsinki, Kiew", "New York", "Los Angeles", "UTC"};
  static const char* const TZ_VALUE[] = {"CET-1CEST,M3.5.0,M10.5.0/3", "GMT0BST,M3.5.0/1,M10.5.0", "EET-2EEST,M3.5.0/3,M10.5.0/4",
                                         "EST5EDT,M3.2.0,M11.1.0", "PST8PDT,M3.2.0,M11.1.0", "UTC0"};
  for (int i = 0; i < 6; i++) {
    h += String("<option value=\"") + TZ_VALUE[i] + "\"" + (tz == TZ_VALUE[i] ? " selected" : "") + ">" + TZ_LABEL[i] + "</option>";
  }
  h += "</select>";
  h += String("<label>") + (de ? "Groq-Schlüssel (Chatbot)" : "Groq key (chatbot)") + "</label><input name=akey maxlength=140 placeholder=\"" +
       (prefs.getString("aKey", "").length() ? (de ? "gespeichert, leer = unverändert" : "saved, empty = unchanged") : "gsk_...") + "\">";
  h += String("<button>") + (de ? "Speichern" : "Save") + "</button></form>";
  h += String("<small>") + (de ? "Die Daten bleiben nur auf dem Gerät." : "The data stays on the device only.") + "</small></body></html>";
  return h;
}

void netWebSave() {
  String ssid = netWeb.arg("ssid");
  String pass = netWeb.arg("pass");
  String city = netWeb.arg("city");
  String tz = netWeb.arg("tz");
  String akey = netWeb.arg("akey");
  ssid.trim();
  city.trim();
  akey.trim();
  if (ssid.length() > 0) {
    bool changed = !ssid.equals(String(netSsid));
    prefs.putString("wSsid", ssid);
    if (pass.length() > 0 || changed) prefs.putString("wPass", pass);
  }
  if (city.length() > 0) prefs.putString("wCity", city);
  if (tz.length() > 0) prefs.putString("wTz", tz);
  if (akey.length() > 0) prefs.putString("aKey", akey);
  netLoad();
  netPortalSaved = true;
  netPortalSavedAt = millis();
  netWeb.send(200, "text/html", netPage(lang == 1 ? "Gespeichert! Du kannst die Seite schließen." : "Saved! You can close this page."));
}

void netPortalClose() {
  if (!netPortalOn) return;
  netWeb.stop();
  netDns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  netPortalOn = false;
  netResumeLink();
}

void netPortalOpen() {
  if (netBusy() || netPortalOn) return;
  netPauseLink();
  WiFi.mode(WIFI_AP);
  snprintf(netCode, sizeof(netCode), "%08lu", (unsigned long)random(10000000L, 99999999L));
  WiFi.softAP("MINI-ARCADE", netCode, 1, 0, 2);
  netDns.start(53, "*", WiFi.softAPIP());
  if (!netWebReady) {
    netWeb.on("/save", HTTP_POST, netWebSave);
    netWeb.onNotFound([]() { netWeb.send(200, "text/html", netPage("")); });
    netWebReady = true;
  }
  netWeb.begin();
  netPortalOn = true;
  netPortalSaved = false;
  netPortalAt = millis();
  netScreen = NSC_PORTAL;
  mode = MODE_NET;
  setOrientation(false);
  blockButton(0);
}

// ---------------------------------------------------------------------
// Bildschirm (Modus MODE_NET): Formular-Hinweis oder Auftrag
// ---------------------------------------------------------------------

void netOpenJob(int job) {
  if (!netStart(job)) {
    settingsMessage(netHasCreds() ? "WAIT..." : "NO WLAN SET");
    return;
  }
  netScreen = NSC_JOB;
  mode = MODE_NET;
  setOrientation(false);
  blockButton(0);
}

void netLeave() {
  netState = NS_IDLE;
  netDoneAt = 0;
  settingsReturn();
}

void netUpdate(float dt) {
  (void)dt;
  lastActivity = millis();                              // Bildschirm bleibt hell, solange das hier läuft

  if (netScreen == NSC_PORTAL) {
    if (netPortalOn) {
      netDns.processNextRequest();
      netWeb.handleClient();
    }
    bool timeout = millis() - netPortalAt > NET_PORTAL_MS;
    bool saved = netPortalSaved && millis() - netPortalSavedAt > 1500;
    if (btn.longPress || timeout || saved) {
      netPortalClose();
      blockButton(0);
      settingsReturn();
      if (saved) settingsMessage("SAVED!");
    }
    return;
  }

  if (netBusy()) {
    if (btn.longPress) {
      netCancelReq = true;
      blockButton(0);
    }
    return;
  }
  if (netDoneAt == 0) return;                          // Funk kommt noch zurück (netTick)
  if (btn.tap || btn.longPress || millis() - netDoneAt > 2500) {
    blockButton(0);
    netLeave();
  }
}

void netDraw() {
  char buf[28];
  display.clearBuffer();
  font(FONT_SMALL);
  if (netScreen == NSC_PORTAL) {
    txtC(7, "WIFI: MINI-ARCADE");
    snprintf(buf, sizeof(buf), tr("CODE %s"), netCode);
    txtRaw(1, 16, buf);
    txtC(25, "OPEN 192.168.4.1");
    if (netPortalSaved) txtC(36, "SAVED!");
    else txtC(36, "HOLD = CANCEL");
    if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
    present();
    return;
  }

  txtC(7, "WLAN");
  hline(0, 9, W);
  font(FONT_MID);
  if (netBusy()) {
    int k = (int)((millis() / 350) % 4);
    snprintf(buf, sizeof(buf), "%s%.*s", tr(netState == NS_WORK ? "WORKING" : "CONNECTING"), k, "...");
    txt(2, 24, buf);
    font(FONT_SMALL);
    txtC(37, "HOLD = CANCEL");
  } else if (netState == NS_DONE && netJob == NET_TIME) {
    char tb[8];
    clockText(tb, sizeof(tb));
    txtC(19, "TIME SET");
    txtC(31, tb);
  } else if (netState == NS_DONE) {
    txtC(24, "WLAN OK!");
  } else {
    font(FONT_SMALL);
    txtC(22, netErr);
  }
  if (!netBusy() && netDoneAt) {
    font(FONT_SMALL);
    txtC(37, "TAP = OK");
  }
  if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
  present();
}
