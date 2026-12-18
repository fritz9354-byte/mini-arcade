// =====================================================================
// WETTER (Hauptmenü > WEATHER)
// Dienst: open-meteo.com (kostenlos, ohne Schlüssel).
// Die Stadt kommt aus SETTINGS > WLAN > CITY oder dem Handy-Formular (prefs "wCity").
// Beim ersten Mal wird die Stadt in Koordinaten umgerechnet (prefs wLat/wLon/wLatFor), danach
// nur noch das Wetter geholt. Die Antwort bleibt 30 Minuten gültig.
// Der Abruf läuft im WLAN-Task von m9_net.ino (NET_WEATHER -> wxFetchJob).
// Tippen = neu laden, Halten = zurück (beim Laden: abbrechen).
// =====================================================================

#include <HTTPClient.h>
#include <WiFiClientSecure.h>

const uint32_t WX_FRESH_MS = 1800000UL;

volatile bool wxOk = false;
int wxTemp = 0, wxMax = 0, wxMin = 0, wxCode = 0;
int wxFeel = 0, wxHum = 0, wxWind = 0, wxGust = 0, wxPress = 0;     // jetzt: gefühlt, Feuchte %, Wind und Böen km/h, Druck hPa
int wxUv10 = 0, wxRain10 = 0;                                       // UV-Index und Regenmenge heute (mm), je mal 10
int wxDCode[3], wxDMax[3], wxDMin[3], wxDRain[3], wxDDow[3];        // 3 Tage: Symbol, Höchst, Tiefst, Regen %, Wochentag (0 = Sonntag)
int wxHT[4], wxHP[4], wxHH[4];                                      // nächste Stunden (alle 3 h): Temperatur, Regen %, Uhrzeit
char wxRise[6] = "--:--", wxSet[6] = "--:--";                       // Sonnenaufgang / -untergang
int wxPage = 0;                                                     // Seite im Wetter: 0 JETZT, 1 DETAILS, 2 SONNE, 3 3 TAGE, 4 STUNDEN, 5 NEU LADEN
const int WX_PAGES = 6;
uint32_t wxAt = 0, wxClkAt = 0;
bool wxHasClk = false;
char wxCityShown[20] = "";          // Stadt (nur ASCII, Großbuchstaben) für die Anzeige
char wxForCity[40] = "";            // Stadt, zu der die Daten gehören

void wxCityGet(char* out, int n) {
  out[0] = 0;
  prefs.getString("wCity", out, n);
  out[n - 1] = 0;
}

// ---------------------------------------------------------------------
// Abruf (läuft im WLAN-Task)
// ---------------------------------------------------------------------

String wxEncode(const char* s) {
  String r;
  char b[4];
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      r += (char)c;
    } else {
      snprintf(b, sizeof(b), "%%%02X", c);
      r += b;
    }
  }
  return r;
}

int wxLastCode = 0;

// Fehlertext für den Bildschirm: DNS (Namen auflösen) kaputt, sonst Fehlernummer
void wxNetErr() {
  IPAddress ip;
  char e[24];
  if (!WiFi.hostByName("api.open-meteo.com", ip)) strcpy(e, "NO DNS");
  else if (wxLastCode < 0) snprintf(e, sizeof(e), "E%d H%dK", wxLastCode, (int)(ESP.getMaxAllocHeap() / 1024));   // H = größter freier Speicherblock
  else snprintf(e, sizeof(e), "HTTP %d", wxLastCode);
  netSetErr(e);
}

bool wxGet(const String& url, String& out) {
  WiFiClientSecure cli;
  cli.setInsecure();                                  // öffentliche Wetterdaten, nichts Geheimes
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(cli, url)) return false;
  int code = http.GET();
  wxLastCode = code;
  if (code != 200) {
    http.end();
    return false;
  }
  out = http.getString();
  http.end();
  return true;
}

// Zahl hinter einem Schlüsselwort lesen (ab Position from)
bool wxNum(const String& s, int from, const char* key, float* v) {
  int i = s.indexOf(key, from);
  if (i < 0) return false;
  *v = (float)atof(s.c_str() + i + strlen(key));
  return true;
}

// Eintrag Nummer idx aus einer Liste lesen; key endet mit "[", z. B. "\"temperature_2m\":["
bool wxArr(const String& s, int from, const char* key, int idx, float* v) {
  int i = s.indexOf(key, from);
  if (i < 0) return false;
  i += strlen(key);
  for (int k = 0; k < idx; k++) {
    int c = s.indexOf(',', i);
    if (c < 0) return false;
    i = c + 1;
  }
  *v = (float)atof(s.c_str() + i);
  return true;
}

// Uhrzeit "HH:MM" aus einem Datum-Text ("2026-12-16T08:12") in der Liste lesen
bool wxArrTime(const String& s, int from, const char* key, int idx, char* out) {
  int i = s.indexOf(key, from);
  if (i < 0) return false;
  i += strlen(key);
  for (int k = 0; k < idx; k++) {
    int c = s.indexOf(',', i);
    if (c < 0) return false;
    i = c + 1;
  }
  if (i + 17 > (int)s.length() || s[i] != '"') return false;
  memcpy(out, s.c_str() + i + 12, 5);
  out[5] = 0;
  return true;
}

// Wochentag eines Datums in der Liste "time":["2026-12-16",...] (0 = Sonntag)
int wxArrDow(const String& s, int from, int idx) {
  int i = s.indexOf("\"time\":[", from);
  if (i < 0) return 0;
  i += 8;
  for (int k = 0; k < idx; k++) {
    int c = s.indexOf(',', i);
    if (c < 0) return 0;
    i = c + 1;
  }
  int y = atoi(s.c_str() + i + 1), m = atoi(s.c_str() + i + 6), d = atoi(s.c_str() + i + 9);
  static const int T[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 1 || m > 12) return 0;
  if (m < 3) y--;
  return (y + y / 4 - y / 100 + y / 400 + T[m - 1] + d) % 7;
}

bool wxFetchJob() {
  char city[40];
  wxCityGet(city, sizeof(city));
  if (!city[0]) {
    netSetErr("NO CITY");
    return false;
  }
  String body;

  // 1) Stadt -> Koordinaten (nur wenn neu)
  char known[40];
  known[0] = 0;
  prefs.getString("wLatFor", known, sizeof(known));
  known[sizeof(known) - 1] = 0;
  if (strcmp(known, city) != 0 || !prefs.isKey("wLat")) {
    if (!wxGet(String("https://geocoding-api.open-meteo.com/v1/search?count=1&language=en&format=json&name=") + wxEncode(city), body)) {
      wxNetErr();
      return false;
    }
    float la, lo;
    if (!wxNum(body, 0, "\"latitude\":", &la) || !wxNum(body, 0, "\"longitude\":", &lo)) {
      netSetErr("CITY UNKNOWN");
      return false;
    }
    prefs.putFloat("wLat", la);
    prefs.putFloat("wLon", lo);
    prefs.putString("wLatFor", city);
  }
  float lat = prefs.getFloat("wLat", 0), lon = prefs.getFloat("wLon", 0);

  // 2) Wetter holen
  char q[40];
  snprintf(q, sizeof(q), "latitude=%.3f&longitude=%.3f", lat, lon);
  if (!wxGet(String("https://api.open-meteo.com/v1/forecast?") + q +
             "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,wind_speed_10m,wind_gusts_10m,surface_pressure"
             "&hourly=temperature_2m,precipitation_probability"
             "&daily=weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset,uv_index_max,precipitation_sum,precipitation_probability_max"
             "&timezone=auto&forecast_days=3", body)) {
    wxNetErr();
    return false;
  }
  int cur = body.indexOf("\"current\":{");                // vor "current_units" kommt dasselbe Wort nochmal: deshalb ab hier suchen
  int hr = body.indexOf("\"hourly\":{");
  int day = body.indexOf("\"daily\":{");
  float t, c, mx, mn, v;
  if (cur < 0 || day < 0 || !wxNum(body, cur, "\"temperature_2m\":", &t) || !wxNum(body, cur, "\"weather_code\":", &c) ||
      !wxArr(body, day, "\"temperature_2m_max\":[", 0, &mx) || !wxArr(body, day, "\"temperature_2m_min\":[", 0, &mn)) {
    netSetErr("NO WEATHER");
    return false;
  }
  wxTemp = (int)lroundf(t);
  wxCode = (int)c;
  wxMax = (int)lroundf(mx);
  wxMin = (int)lroundf(mn);
  // Weitere Werte: fehlt einer, bleibt er 0
  wxFeel = wxNum(body, cur, "\"apparent_temperature\":", &v) ? (int)lroundf(v) : wxTemp;
  wxHum = wxNum(body, cur, "\"relative_humidity_2m\":", &v) ? (int)lroundf(v) : 0;
  wxWind = wxNum(body, cur, "\"wind_speed_10m\":", &v) ? (int)lroundf(v) : 0;
  wxGust = wxNum(body, cur, "\"wind_gusts_10m\":", &v) ? (int)lroundf(v) : 0;
  wxPress = wxNum(body, cur, "\"surface_pressure\":", &v) ? (int)lroundf(v) : 0;
  wxUv10 = wxArr(body, day, "\"uv_index_max\":[", 0, &v) ? (int)lroundf(v * 10) : 0;
  wxRain10 = wxArr(body, day, "\"precipitation_sum\":[", 0, &v) ? (int)lroundf(v * 10) : 0;
  strcpy(wxRise, "--:--");
  strcpy(wxSet, "--:--");
  wxArrTime(body, day, "\"sunrise\":[", 0, wxRise);
  wxArrTime(body, day, "\"sunset\":[", 0, wxSet);
  for (int d = 0; d < 3; d++) {
    wxDCode[d] = wxArr(body, day, "\"weather_code\":[", d, &v) ? (int)v : 3;
    wxDMax[d] = wxArr(body, day, "\"temperature_2m_max\":[", d, &v) ? (int)lroundf(v) : 0;
    wxDMin[d] = wxArr(body, day, "\"temperature_2m_min\":[", d, &v) ? (int)lroundf(v) : 0;
    wxDRain[d] = wxArr(body, day, "\"precipitation_probability_max\":[", d, &v) ? (int)lroundf(v) : 0;
    wxDDow[d] = wxArrDow(body, day, d);
  }
  // Nächste Stunden: die Liste beginnt um Mitternacht, die aktuelle Stunde steht in current.time ("...T14:15")
  int ct = body.indexOf("\"time\":\"", cur);
  int nowH = ct >= 0 ? atoi(body.c_str() + ct + 8 + 11) : 0;
  for (int k = 0; k < 4; k++) {
    int idx = nowH + 3 * (k + 1);
    wxHH[k] = idx % 24;
    wxHT[k] = hr >= 0 && wxArr(body, hr, "\"temperature_2m\":[", idx, &v) ? (int)lroundf(v) : 0;
    wxHP[k] = hr >= 0 && wxArr(body, hr, "\"precipitation_probability\":[", idx, &v) ? (int)lroundf(v) : 0;
  }
  strncpy(wxForCity, city, sizeof(wxForCity) - 1);
  wxForCity[sizeof(wxForCity) - 1] = 0;
  int n = 0;                                             // Anzeigename: ASCII, groß
  for (int i = 0; city[i] && n < 18; i++) {
    unsigned char ch = (unsigned char)city[i];
    if (ch >= 32 && ch < 127) wxCityShown[n++] = toupper(ch);
  }
  wxCityShown[n] = 0;
  wxHasClk = clkValid;
  wxClkAt = timeNow();
  wxAt = millis();
  wxOk = true;
  return true;
}

// ---------------------------------------------------------------------
// Symbole (Bereich etwa 24 x 22, oben links bei x, y)
// ---------------------------------------------------------------------

void wxCloud(int x, int y) {
  disc(x + 6, y + 11, 4);
  disc(x + 12, y + 8, 6);
  disc(x + 18, y + 11, 4);
  box(x + 6, y + 11, 13, 4);
}

void wxSun(int cx, int cy, int r) {
  disc(cx, cy, r);
  float rot = millis() / 3000.0f;
  for (int i = 0; i < 8; i++) {
    float a = rot + i * 0.7854f;
    line(cx + (int)lroundf(cosf(a) * (r + 2)), cy + (int)lroundf(sinf(a) * (r + 2)),
         cx + (int)lroundf(cosf(a) * (r + 4)), cy + (int)lroundf(sinf(a) * (r + 4)));
  }
}

void wxDrawIcon(int x, int y, int code) {
  int phase = (int)((millis() / 200) % 4);
  if (code == 0) {
    wxSun(x + 12, y + 10, 5);
  } else if (code == 1 || code == 2) {
    wxSun(x + 8, y + 7, 3);
    wxCloud(x + 3, y + 5);
  } else if (code == 45 || code == 48) {
    wxCloud(x, y);
    for (int i = 0; i < 3; i++) hline(x + 3 + (i % 2) * 3, y + 17 + i * 2, 15);
  } else if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) {
    wxCloud(x, y);
    for (int i = 0; i < 3; i++) {
      int dx = x + 6 + i * 5;
      int dy = y + 16 + ((phase + i) % 4);
      line(dx, dy, dx - 1, dy + 2);
    }
  } else if ((code >= 71 && code <= 77) || code == 85 || code == 86) {
    wxCloud(x, y);
    for (int i = 0; i < 3; i++) pixel(x + 6 + i * 5 + (phase % 2), y + 16 + ((phase + i * 2) % 4));
  } else if (code >= 95) {
    wxCloud(x, y);
    if (phase < 2) {
      line(x + 13, y + 15, x + 10, y + 19);
      line(x + 10, y + 19, x + 14, y + 19);
      line(x + 14, y + 19, x + 11, y + 23);
    }
  } else {
    wxCloud(x + 1, y + 4);                              // 3 und alles andere: bewölkt
  }
}

// Hauptmenü-Symbol
void iconWeather(int ox) {
  static const int DEMO[3] = {0, 3, 61};                 // ohne Daten wechseln Sonne, Wolke und Regen
  int code = wxOk ? wxCode : DEMO[(millis() / 1500) % 3];
  wxDrawIcon(ox + 24, 6, code);
  font(FONT_SMALL);
  if (wxOk) {
    char b[8];
    snprintf(b, sizeof(b), "%dC", wxTemp);
    txtRaw(ox + (W - (int)strlen(b) * 4) / 2, 34, b);
  } else {
    txtC(34, "WEATHER");
  }
}

// ---------------------------------------------------------------------
// Bildschirm
// ---------------------------------------------------------------------

bool wxCityMatches() {
  char city[40];
  wxCityGet(city, sizeof(city));
  return strcmp(city, wxForCity) == 0;
}

void wxLoad(bool force) {
  if (netBusy()) return;
  if (!force && wxOk && wxCityMatches() && millis() - wxAt < WX_FRESH_MS) return;
  char city[40];
  wxCityGet(city, sizeof(city));
  if (!city[0] || !netHasCreds()) return;
  netState = NS_IDLE;
  netStart(NET_WEATHER);
}

void wxOpen() {
  setOrientation(false);
  mode = MODE_WEATHER;
  wxPage = 0;
  if (!netBusy() && !netRestorePending) netState = NS_IDLE;
  blockButton(0);
  wxLoad(false);
}

// Zeigt der Bildschirm gerade Wetterdaten (und nicht Laden, Fehler oder Hinweis)?
bool wxShowing() {
  char city[40];
  wxCityGet(city, sizeof(city));
  return wxOk && city[0] && netHasCreds() && netState != NS_ERROR && !netBusy();
}

void wxUpdate(float dt) {
  (void)dt;
  if (netBusy()) {
    if (btn.longPress) {
      netCancelReq = true;
      blockButton(0);
    }
    return;
  }
  if (netRestorePending) return;
  if (wxShowing()) {
    if (btn.tap) wxPage = (wxPage + 1) % WX_PAGES;
    if (btn.longPress) {
      blockButton(0);
      if (wxPage == WX_PAGES - 1) {                       // letzte Seite: Halten = neu laden
        wxPage = 0;
        wxLoad(true);
      } else {
        netState = NS_IDLE;
        goHome();
      }
    }
    return;
  }
  if (btn.longPress) {
    netState = NS_IDLE;
    blockButton(0);
    goHome();
    return;
  }
  if (btn.tap) wxLoad(true);
}

// ---------------------------------------------------------------------
// Die Seiten (unten bleibt Platz für die Seiten-Punkte)
// ---------------------------------------------------------------------

const char* const WX_DAYS[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

int wxMinutes(const char* hhmm) {
  if (hhmm[2] != ':') return -1;
  return atoi(hhmm) * 60 + atoi(hhmm + 3);
}

void wxPageNow() {
  char b[24];
  txtRaw(1, 6, wxCityShown);
  wxDrawIcon(2, 9, wxCode);
  font(FONT_BIG);
  snprintf(b, sizeof(b), "%dC", wxTemp);
  txtRaw(32, 23, b);
  font(FONT_SMALL);
  snprintf(b, sizeof(b), "%d/%d", wxMin, wxMax);
  txtRaw(32, 32, b);
}

void wxPageDetails() {
  char b[24];
  font(FONT_MID);                                         // größere Schrift: nur 4 Zeilen
  snprintf(b, sizeof(b), tr("FEELS %dC"), wxFeel);
  txtRaw(1, 8, b);
  snprintf(b, sizeof(b), tr("WIND %d/%d KMH"), wxWind, wxGust);
  txtRaw(1, 17, b);
  snprintf(b, sizeof(b), tr("RAIN %d%%"), wxDRain[0]);
  txtRaw(1, 26, b);
  snprintf(b, sizeof(b), "%d.%d MM", wxRain10 / 10, wxRain10 % 10);
  txtRaw(1, 35, b);
  font(FONT_SMALL);
}

void wxPageSun() {
  char b[24];
  font(FONT_MID);
  snprintf(b, sizeof(b), tr("UP %s"), wxRise);
  txtRaw(14, 10, b);
  snprintf(b, sizeof(b), tr("DOWN %s"), wxSet);
  txtRaw(14, 20, b);
  wxSun(6, 6, 2);
  font(FONT_SMALL);
  int a = wxMinutes(wxRise), z = wxMinutes(wxSet);
  if (a >= 0 && z > a) {
    snprintf(b, sizeof(b), tr("DAY %dH%02d"), (z - a) / 60, (z - a) % 60);
    txtRaw(1, 28, b);
  }
  snprintf(b, sizeof(b), "UV %d.%d", wxUv10 / 10, wxUv10 % 10);
  txtRaw(1, 35, b);
}

void wxPageDays() {
  char b[16];
  for (int d = 0; d < 3; d++) {
    int x = d * 24;
    const char* name = tr(WX_DAYS[wxDDow[d] % 7]);
    txtRaw(x + (24 - (int)strlen(name) * 4) / 2, 6, name);
    wxDrawIcon(x, 8, wxDCode[d]);
    snprintf(b, sizeof(b), "%d/%d", wxDMin[d], wxDMax[d]);
    txtRaw(x + (24 - (int)strlen(b) * 4) / 2, 34, b);
  }
}

void wxPageHours() {
  char b[16];
  for (int k = 0; k < 4; k++) {
    int x = k * 18;
    snprintf(b, sizeof(b), "%dH", wxHH[k]);
    txtRaw(x + (18 - (int)strlen(b) * 4) / 2, 6, b);
    font(FONT_MID);
    snprintf(b, sizeof(b), "%d", wxHT[k]);
    txtRaw(x + (18 - (int)strlen(b) * 5) / 2, 17, b);
    font(FONT_SMALL);
    frame(x + 5, 19, 8, 9);                               // Regen-Balken: gefüllt = wahrscheinlicher
    int h = clampi(wxHP[k], 0, 100) * 7 / 100;
    if (h > 0) box(x + 6, 27 - h, 6, h);
    snprintf(b, sizeof(b), "%d%%", wxHP[k]);
    txtRaw(x + (18 - (int)strlen(b) * 4) / 2, 35, b);
  }
}

void wxPageReload() {
  char b[24];
  font(FONT_MID);
  txtC(12, "RELOAD");
  font(FONT_SMALL);
  if (wxHasClk) {
    char tb[8];
    snprintf(tb, sizeof(tb), "%02d:%02d", (int)((wxClkAt / 3600) % 24), (int)((wxClkAt / 60) % 60));
    snprintf(b, sizeof(b), tr("UPD %s"), tb);
    txtRaw((W - (int)strlen(b) * 4) / 2, 22, b);
  }
  txtC(31, "HOLD = RELOAD");
}

void wxDraw() {
  char b[24];
  char city[40];
  wxCityGet(city, sizeof(city));
  display.clearBuffer();
  font(FONT_SMALL);
  if (netBusy()) {
    int k = (int)((millis() / 350) % 4);
    snprintf(b, sizeof(b), "%s%.*s", tr("LOADING"), k, "...");
    txtC(18, b);
    txtC(37, "HOLD = CANCEL");
  } else if (!netHasCreds()) {
    txtC(12, "NO WLAN");
    txtC(22, "SET UP IN");
    txtC(32, "SETTINGS>WLAN");
  } else if (!city[0]) {
    txtC(12, "NO CITY");
    txtC(22, "SET UP IN");
    txtC(32, "SETTINGS>WLAN");
  } else if (netState == NS_ERROR) {
    txtC(16, netErr);
    txtC(37, "TAP = RETRY");
  } else if (!wxOk) {
    txtC(18, "TAP = LOAD");
  } else {
    switch (wxPage) {
      case 0: wxPageNow(); break;
      case 1: wxPageDetails(); break;
      case 2: wxPageSun(); break;
      case 3: wxPageDays(); break;
      case 4: wxPageHours(); break;
      default: wxPageReload(); break;
    }
    font(FONT_SMALL);
    drawPageDots(WX_PAGES, wxPage);
  }
  if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
  present();
}
