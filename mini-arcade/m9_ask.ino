// =====================================================================
// CHATBOT (Hauptmenü > ASK)
// Dienst: Groq (groq.com, kostenlose Stufe, Schnittstelle im OpenAI-Format).
// Den Schlüssel gibt man im Handy-Formular ein (prefs "aKey"). Das Modell steht in ASK_MODEL
// (oder prefs "aModel"): Wenn Groq es einmal umbenennt, hier ändern.
// Ablauf: ASK öffnen > Frage tippen/morsen > OK > Gerät fragt (WLAN-Task, NET_ASK) > Antwort lesen.
// Antwort: Tippen = nächste Seite, am Ende Tippen = neue Frage, Halten = zurück.
// Jede Frage steht für sich (kein Gedächtnis).
// =====================================================================

#include <HTTPClient.h>
#include <WiFiClientSecure.h>

const char* const ASK_MODEL = "llama-3.1-8b-instant";
const char* const ASK_URL = "https://api.groq.com/openai/v1/chat/completions";
const int ASK_Q_MAX = 100;
const int ASK_A_MAX = 640;
const int ASK_COLS = 18;                               // Zeichen pro Zeile (FONT_SMALL)
const int ASK_ROWS = 5;                                // Zeilen pro Seite
const int ASK_LINES_MAX = 60;

char askQ[ASK_Q_MAX + 1] = "";
char askA[ASK_A_MAX] = "";
uint16_t askLineAt[ASK_LINES_MAX];
uint8_t askLineLen[ASK_LINES_MAX];
int askLines = 0, askPage = 0;
bool askShow = false;                                  // true = Antwort liegt vor
volatile bool askGot = false;

bool askHasKey() {
  // Wichtig: nicht in einen kleinen Puffer lesen, denn Preferences liefert bei zu kleinem Puffer gar nichts
  return prefs.getString("aKey", "").length() > 0;
}

// ---------------------------------------------------------------------
// Abruf (läuft im WLAN-Task)
// ---------------------------------------------------------------------

String askJsonEsc(const char* s) {
  String r;
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') {
      r += '\\';
      r += (char)c;
    } else if (c < 32) {
      r += ' ';
    } else {
      r += (char)c;
    }
  }
  return r;
}

// Ein Zeichen (Unicode-Nummer) als einfaches ASCII ablegen
int askPutCode(char* out, int n, int max, unsigned cp) {
  const char* rep = NULL;
  switch (cp) {
    case 0xE4: rep = "ae"; break;
    case 0xF6: rep = "oe"; break;
    case 0xFC: rep = "ue"; break;
    case 0xC4: rep = "Ae"; break;
    case 0xD6: rep = "Oe"; break;
    case 0xDC: rep = "Ue"; break;
    case 0xDF: rep = "ss"; break;
    case 0x2018: case 0x2019: rep = "'"; break;
    case 0x201C: case 0x201D: rep = "\""; break;
    case 0x2013: case 0x2014: rep = "-"; break;
    case 0x2026: rep = "..."; break;
    default: break;
  }
  if (rep) {
    for (int i = 0; rep[i] && n < max - 1; i++) out[n++] = rep[i];
  } else if (cp >= 32 && cp < 127) {
    if (n < max - 1 && cp != '*') out[n++] = (char)cp;
  } else if (n < max - 1) {
    out[n++] = '?';
  }
  return n;
}

// Text des JSON-Strings ab Position start lesen, bis zum schließenden Anführungszeichen
int askDecode(const String& b, int start, char* out, int max) {
  int n = 0, i = start, L = b.length();
  while (i < L && n < max - 1) {
    unsigned char c = (unsigned char)b[i];
    if (c == '"') break;
    if (c == '\\' && i + 1 < L) {
      char e = b[i + 1];
      i += 2;
      if (e == 'n') {
        out[n++] = '\n';
      } else if (e == 't') {
        out[n++] = ' ';
      } else if (e == 'u' && i + 4 <= L) {
        unsigned v = (unsigned)strtoul(b.substring(i, i + 4).c_str(), NULL, 16);
        i += 4;
        n = askPutCode(out, n, max, v);
      } else if (e != 'r') {
        out[n++] = e;                                  // \" \\ \/
      }
      continue;
    }
    if (c < 0x80) {
      if (c == '\n') out[n++] = '\n';
      else n = askPutCode(out, n, max, c);
      i++;
    } else {
      int len = c >= 0xF0 ? 4 : (c >= 0xE0 ? 3 : (c >= 0xC0 ? 2 : 1));
      unsigned cp = len == 2 ? (c & 0x1F) : (len == 3 ? (c & 0x0F) : (len == 4 ? (c & 0x07) : 0x3F));
      for (int k = 1; k < len && i + k < L; k++) cp = (cp << 6) | ((unsigned char)b[i + k] & 0x3F);
      n = askPutCode(out, n, max, len == 4 ? 0x1F600 : cp);
      i += len;
    }
  }
  out[n] = 0;
  return n;
}

// Antwort in Zeilen zu je ASK_COLS Zeichen umbrechen (an Leerzeichen)
void askWrap() {
  askLines = 0;
  int len = strlen(askA);
  int i = 0;
  while (i < len && askLines < ASK_LINES_MAX) {
    while (i < len && askA[i] == ' ') i++;             // Leerzeichen am Zeilenanfang weg
    if (i >= len) break;
    int end = i, lastSp = -1;
    while (end < len && end - i < ASK_COLS && askA[end] != '\n') {
      if (askA[end] == ' ') lastSp = end;
      end++;
    }
    int cut = end;
    int next = end;
    if (end < len && askA[end] == '\n') {
      next = end + 1;
    } else if (end < len && askA[end] != ' ' && lastSp > i) {
      cut = lastSp;                                    // Wort nicht mitten durch trennen
      next = lastSp + 1;
    } else if (end < len && askA[end] == ' ') {
      next = end + 1;
    }
    askLineAt[askLines] = i;
    askLineLen[askLines] = cut - i;
    askLines++;
    i = next;
  }
  if (askLines == 0) {
    askLineAt[0] = 0;
    askLineLen[0] = 0;
    askLines = 1;
  }
}

// Eine Anfrage an Groq. Rückgabe: HTTP-Code, bei Verbindungsfehlern negativ (tlsErr = mbedtls-Fehler)
int askRequest(const char* model, const char* key, String& resp, int* heapK) {
  String body = String("{\"model\":\"") + model + "\",\"max_tokens\":150,\"temperature\":0.5,\"messages\":["
                "{\"role\":\"system\",\"content\":\"Answer in at most 3 short sentences. Plain text only, no markdown, no lists. "
                "Reply in the language of the question.\"},"
                "{\"role\":\"user\",\"content\":\"" + askJsonEsc(askQ) + "\"}]}";
  WiFiClientSecure cli;
  cli.useBuiltinCACertBundle();                         // Zertifikat von Groq wird geprüft (dafür muss die Uhrzeit stimmen)
  HTTPClient http;
  http.setTimeout(15000);
  http.setUserAgent("MiniArcade/1.0");
  *heapK = 0;
  if (!http.begin(cli, ASK_URL)) return -1;
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Authorization", String("Bearer ") + key);
  int code = http.POST(body);
  if (code < 0) {
    *heapK = (int)(ESP.getMaxAllocHeap() / 1024);         // größter freier Speicherblock (für die Fehlersuche)
  } else {
    resp = http.getString();
  }
  http.end();
  return code;
}

bool askFetchJob() {
  char key[100];
  key[0] = 0;
  prefs.getString("aKey", key, sizeof(key));
  key[sizeof(key) - 1] = 0;
  if (!key[0]) {
    netSetErr("NO KEY");
    return false;
  }
  if (!netEnsureSysTime()) {
    IPAddress ip;
    netSetErr(netCancelReq ? "CANCELLED" : (WiFi.hostByName("pool.ntp.org", ip) ? "NO TIME" : "NO DNS"));
    return false;
  }
  // Modelle der Reihe nach probieren, wenn Groq eines nicht (mehr) kennt (Fehler 404 oder 400)
  char custom[40];
  custom[0] = 0;
  prefs.getString("aModel", custom, sizeof(custom));
  custom[sizeof(custom) - 1] = 0;
  const char* models[3] = {custom[0] ? custom : ASK_MODEL, "llama-3.3-70b-versatile", "openai/gpt-oss-20b"};
  String resp;
  int code = -1, heapK = 0;
  for (int k = 0; k < 3 && !netCancelReq; k++) {
    resp = "";
    code = askRequest(models[k], key, resp, &heapK);
    if (code != 404 && code != 400) break;
  }
  if (code < 0) {
    if (netCancelReq) {
      netSetErr("CANCELLED");
      return false;
    }
    // Zur Unterscheidung: erreichbar, wenn man das Zertifikat nicht prüft (es wird nichts gesendet)? Dann liegt es an der Prüfung.
    bool reach;
    {
      WiFiClientSecure probe;
      probe.setInsecure();
      reach = probe.connect("api.groq.com", 443);
      probe.stop();
    }
    if (reach) {
      netSetErr("CERT ERROR");
    } else {
      char e[24];
      snprintf(e, sizeof(e), "NET E%d H%dK", code, heapK);
      netSetErr(e);
    }
    return false;
  }
  if (code == 401 || code == 403) {
    netSetErr("BAD KEY");
    return false;
  }
  if (code == 429) {
    netSetErr("LIMIT REACHED");
    return false;
  }
  if (code != 200) {
    // Andere Fehler: Groqs eigene Meldung als Text anzeigen, damit man sieht, was los ist
    snprintf(askA, ASK_A_MAX, "HTTP %d: ", code);
    int n = strlen(askA);
    int m = resp.indexOf("\"message\":\"");
    if (m >= 0) askDecode(resp, m + 11, askA + n, ASK_A_MAX - n);
    askGot = true;
    return true;
  }
  int m = resp.indexOf("\"message\"");
  int c = m < 0 ? -1 : resp.indexOf("\"content\":\"", m);
  if (c < 0) {
    netSetErr("NO ANSWER");
    return false;
  }
  askDecode(resp, c + 11, askA, ASK_A_MAX);
  askGot = true;
  return true;
}

// ---------------------------------------------------------------------
// Bildschirm
// ---------------------------------------------------------------------

// Frage abschicken (wird von der Tastatur aufgerufen)
void askSubmit(const char* q) {
  strncpy(askQ, q, ASK_Q_MAX);
  askQ[ASK_Q_MAX] = 0;
  askShow = false;
  askA[0] = 0;
  askPage = 0;
  askGot = false;
  setOrientation(false);
  mode = MODE_ASK;
  blockButton(0);
  netState = NS_IDLE;
  if (!netStart(NET_ASK)) {
    netState = NS_ERROR;
    netSetErr(netHasCreds() ? "WAIT..." : "NO WLAN");
  }
}

void askNewQuestion(const char* start) {
  keysOpen(KT_ASK, "QUESTION", start, ASK_Q_MAX);
}

void askOpen() {
  setOrientation(false);
  mode = MODE_ASK;
  askShow = false;
  if (!netBusy() && !netRestorePending) netState = NS_IDLE;
  blockButton(0);
  if (netHasCreds() && askHasKey()) askNewQuestion("");
}

void askUpdate(float dt) {
  (void)dt;
  if (netBusy()) {
    if (btn.longPress) {
      netCancelReq = true;
      blockButton(0);
    }
    return;
  }
  if (netRestorePending) return;
  if (netState == NS_DONE) {
    netState = NS_IDLE;
    if (askGot) {
      askGot = false;
      askWrap();
      askPage = 0;
      askShow = true;
    }
  }
  if (btn.longPress) {
    netState = NS_IDLE;
    blockButton(0);
    goHome();
    return;
  }
  if (!btn.tap) return;
  if (askShow) {
    int pages = (askLines + ASK_ROWS - 1) / ASK_ROWS;
    if (askPage + 1 < pages) askPage++;
    else askNewQuestion("");
  } else if (netState == NS_ERROR) {
    netState = NS_IDLE;
    askNewQuestion(askQ);                              // Frage nochmal bearbeiten
  } else {
    goHome();                                          // kein WLAN oder Schlüssel eingerichtet
  }
}

void askDraw() {
  char b[24];
  display.clearBuffer();
  font(FONT_SMALL);
  if (netBusy() || netRestorePending) {
    int k = (int)((millis() / 350) % 4);
    snprintf(b, sizeof(b), "%s%.*s", tr(netState == NS_WORK ? "THINKING" : "CONNECTING"), k, "...");
    txtC(18, b);
    txtC(37, "HOLD = CANCEL");
  } else if (askShow) {
    int first = askPage * ASK_ROWS;
    for (int r = 0; r < ASK_ROWS && first + r < askLines; r++) {
      int i = first + r;
      int n = askLineLen[i];
      if (n > 19) n = 19;
      memcpy(b, askA + askLineAt[i], n);
      b[n] = 0;
      txtRaw(0, 6 + r * 7, b);
    }
    if ((askPage + 1) * ASK_ROWS < askLines) {         // weitere Seite: kleiner Pfeil unten rechts
      line(66, 37, 70, 37);
      line(67, 38, 69, 38);
      pixel(68, 39);
    }
  } else if (netState == NS_ERROR) {
    txtC(14, netErr);
    txtC(37, "TAP = RETRY");
  } else {
    if (!netHasCreds()) txtC(12, "NO WLAN");
    else txtC(12, "NO KEY");
    txtC(22, "SET UP IN");
    txtC(32, "SETTINGS>WLAN");
  }
  if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
  present();
}

// Hauptmenü-Symbol: Sprechblase mit "?" und wandernden Punkten
void iconAsk(int ox) {
  frame(ox + 20, 4, 32, 21);
  line(ox + 27, 25, ox + 25, 29);
  line(ox + 25, 29, ox + 32, 25);
  if (blink(900)) {
    font(FONT_BIG);
    txtRaw(ox + 33, 20, "?");
  } else {
    int k = (int)((millis() / 250) % 4);
    for (int i = 0; i < 3 && i < k; i++) disc(ox + 28 + i * 8, 14, 1);
  }
  font(FONT_SMALL);
  txtRaw(ox + 30, 34, tr("ASK"));
}
