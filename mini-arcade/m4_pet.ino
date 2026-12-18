// =====================================================================
// PET
// Ein Tierchen zum Pflegen: Hunger, Spaß, Energie, Sauberkeit.
// Tippen = nächstes Symbol, Halten = ausführen.
// Symbole: Essen, Spielen, Licht (Schlafen), Putzen, Medizin, Werte,
//          Zahnrad = Pet-Einstellungen
// TIME: LIVE  = lebt immer weiter (auch im Schlafmodus),
//       PAUSE = die Zeit läuft nur, solange das Pet offen ist.
// Das Pet stirbt nicht, wird aber traurig und krank, wenn man es vergisst.
// =====================================================================

const uint8_t  PET_VERSION    = 1;
const uint32_t PET_HATCH      = 90;              // Sekunden bis zum Schlüpfen
const uint32_t PET_TO_KID     = 6UL * 3600;      // Baby -> Kind
const uint32_t PET_TO_ADULT   = 30UL * 3600;     // Kind -> Groß
const uint32_t PET_MAX_CATCH  = 3UL * 86400;     // höchstens 3 Tage nachrechnen
const uint32_t PET_SAVE_MS    = 30000UL;

enum { PA_FEED, PA_PLAY, PA_LIGHT, PA_CLEAN, PA_MED, PA_STATS, PA_SET, PA_COUNT };
enum { PS_MAIN, PS_GAME, PS_STATS };
enum { PAN_NONE, PAN_EAT, PAN_CLEAN, PAN_MED, PAN_HATCH, PAN_NO };

const char* const PET_STAGE_NAMES[4] = {"EGG", "BABY", "KID", "ADULT"};

const char* const PET_ICONS[PA_COUNT][8] = {
  {"..#.....", "...#....", ".##.##..", "#######.", "#######.", "#######.", ".#####..", "..#.#..."},
  {"..####..", ".#.##.#.", "#..##..#", "########", "#..##..#", ".#.##.#.", "..####..", "........"},
  {"..###...", ".##.....", "##......", "##......", "##......", ".##.....", "..###...", "........"},
  {"...#....", "..###...", ".#####..", "####.##.", "####.##.", ".#####..", "..###...", "........"},
  {"..###...", "..#.#...", "###.###.", "#.....#.", "###.###.", "..#.#...", "..###...", "........"},
  {"......#.", "......#.", "....#.#.", "....#.#.", "..#.#.#.", "..#.#.#.", "#.#.#.#.", "#######."},
  {"...##...", ".#.##.#.", "..####..", "###..###", "###..###", "..####..", ".#.##.#.", "...##..."},
};

const char* const PET_EGG[] = {
  "...####...", "..#....#..", ".#......#.", ".#..#...#.", "#..###...#", "#........#",
  "#.....##.#", "#....###.#", ".#......#.", ".#......#.", "..#....#..", "...####...",
};
// BLOB: runder Klecks mit Füßchen, als Großer mit Spross auf dem Kopf
const char* const PET_BLOB_BABY[] = {
  "...####...", ".########.", "##########", "##########",
  "##########", "##########", ".########.", "..##..##..",
};
const char* const PET_BLOB_KID[] = {
  ".....####.....", "...########...", "..##########..", ".############.",
  ".############.", "##############", "##############", ".############.",
  ".############.", "..##########..", "...##....##...", "..###....###..",
};
const char* const PET_BLOB_ADULT[] = {
  "......##.##.....", ".......###......", "....########....", "..############..",
  ".##############.", ".##############.", "################", "################",
  "################", "################", ".##############.", "..############..",
  "...###....###...",
};
// KUSCHELTIER: mit Öhrchen (und Schwanz, wird extra gezeichnet)
const char* const PET_CUDDLY_BABY[] = {
  ".##....##.", ".########.", "##########", "##########", "##########",
  "##########", ".########.", "..######..", "..##..##..",
};
const char* const PET_CUDDLY_KID[] = {
  ".###......###.", ".#.#......#.#.", ".############.", "##############",
  "##############", "##############", "##############", ".############.",
  ".############.", "..##########..", "..###....###..", ".####....####.",
};
const char* const PET_CUDDLY_ADULT[] = {
  ".###........###.", ".#.##......##.#.", ".##############.", "################",
  "################", "################", "################", "################",
  ".##############.", ".##############.", "..############..", "..####....####..",
  ".#####....#####.",
};
const char* const PET_POOP[] = {"..#..", ".###.", "#####", "#####"};
const char* const PET_HEART[] = {".#.#.", "#####", ".###.", "..#.."};
const int PET_S = 2;   // Pet wird doppelt so groß gezeichnet
const int PET_LOOKS = 2;
const char* const PET_LOOK_NAMES[PET_LOOKS] = {"BLOB", "CUDDLY"};

const PetShape PET_SHAPES[PET_LOOKS][4] = {
  {
    {PET_EGG,        12, 10, 0, 0, 0, 0, 0, 0},
    {PET_BLOB_BABY,   8, 10, 3, 6, 2, 4, 5, 3},
    {PET_BLOB_KID,   12, 14, 4, 9, 4, 6, 7, 5},
    {PET_BLOB_ADULT, 13, 16, 4, 11, 6, 7, 9, 7},
  },
  {
    {PET_EGG,          12, 10, 0, 0, 0, 0, 0, 0},
    {PET_CUDDLY_BABY,   9, 10, 3, 6, 3, 4, 6, 4},
    {PET_CUDDLY_KID,   12, 14, 4, 9, 4, 6, 7, 5},
    {PET_CUDDLY_ADULT, 13, 16, 4, 11, 5, 7, 8, 6},
  },
};

// Was dem Pet gerade fehlt (wird angezeigt, ohne in die Werte zu schauen)
enum { PN_NONE, PN_SICK, PN_FOOD, PN_TIRED, PN_DIRTY, PN_FUN };
// Verhalten: stehen, ein Stück laufen, umschauen, hüpfen, winken
enum { PB_IDLE, PB_WALK, PB_LOOK, PB_HOP, PB_WAVE };
enum { PE_OPEN, PE_CLOSED, PE_HAPPY, PE_SICK, PE_DOWN };
enum { PM_SMILE, PM_SAD, PM_FLAT, PM_OPEN, PM_EAT, PM_NONE };

PetData pet;

const PetShape* petShape() { return &PET_SHAPES[pet.look % PET_LOOKS][pet.stage]; }
bool petLive = true;
bool petDirty = false;
uint32_t petLastSave = 0, petBgLast = 0;

int petScreen = PS_MAIN, petSel = 0;
int petAnim = PAN_NONE;
uint32_t petAnimUntil = 0, petSayUntil = 0;
const char* petSay = "";
float petX = 24, petDir = 1, petTarget = 24;
int petBeh = PB_IDLE;
uint32_t petBehStart = 0, petBehUntil = 0;

// Mini-Spiel: Strich im Ziel stoppen (reagiert schon beim Drücken)
float pgPos = 0, pgVel = 70;
int pgRound = 0, pgHits = 0;
uint32_t pgWaitUntil = 0;
bool pgLastHit = false;

float clamp100(float v) { return v < 0 ? 0 : (v > 100 ? 100 : v); }

void petNew() {
  uint8_t look = pet.look % PET_LOOKS;   // Aussehen bleibt beim neuen Pet
  memset(&pet, 0, sizeof(pet));
  pet.look = look;
  pet.version = PET_VERSION;
  pet.food = pet.fun = pet.energy = pet.clean = 80;
  pet.poopTimer = 3600;
  strcpy(pet.name, "BLOB");
  pet.lastTime = timeNow();
  petDirty = true;
}

void petSave() {
  prefs.putBytes("pet", &pet, sizeof(pet));
  petLastSave = millis();
  petDirty = false;
}

void petLoad() {
  petLive = prefs.getInt("petLive", 1) != 0;
  bool ok = prefs.getBytesLength("pet") == sizeof(pet) && prefs.getBytes("pet", &pet, sizeof(pet)) == sizeof(pet);
  if (!ok || pet.version != PET_VERSION) {
    petNew();
    petSave();
  }
}

// Zeitsprung nicht nachrechnen (z. B. wenn die Uhr nur korrigiert wurde)
void petRebase() { pet.lastTime = timeNow(); }

// Wie schnell die Energie sinkt (Punkte pro Stunde). Früher 6, jetzt halb so schnell.
const float PET_ENERGY_DRAIN = 3.0f;

void petStep(uint32_t s) {
  float h = s / 3600.0f;
  if (pet.stage == 0) {
    // Das Ei brütet nur, während man zuschaut: so verpasst man das Schlüpfen nicht
    if (mode != MODE_PET) return;
    pet.age += s;
    if (pet.age >= PET_HATCH) {
      pet.stage = 1;
      pet.age = 0;
      if (mode == MODE_PET) {
        petAnim = PAN_HATCH;
        petAnimUntil = millis() + 1500;
        screenFlash(150);
      }
    }
    return;
  }
  pet.age += s;
  if (pet.stage == 1 && pet.age >= PET_TO_KID) pet.stage = 2;
  if (pet.stage == 2 && pet.age >= PET_TO_ADULT) pet.stage = 3;

  if (pet.asleep) {
    pet.energy += 25 * h;
    pet.food -= 3 * h;
    pet.fun -= 2 * h;
    if (pet.energy >= 100) {
      pet.energy = 100;
      pet.asleep = 0;     // ausgeschlafen
    }
  } else {
    pet.food -= 9 * h;
    pet.fun -= 7 * h;
    pet.energy -= PET_ENERGY_DRAIN * h;
    if (pet.energy <= 0) pet.asleep = 1;   // schläft vor Müdigkeit ein
  }
  if (pet.sick) {
    pet.fun -= 6 * h;
    pet.energy -= (PET_ENERGY_DRAIN * 0.5f) * h;
  }

  if (pet.poopTimer > s) {
    pet.poopTimer -= s;
  } else {
    if (pet.poop < 3) {
      pet.poop++;
      pet.clean -= 30;
    }
    pet.poopTimer = random(5400, 12600);
  }

  // Schmutz, Hunger oder viele Häufchen machen krank
  if (!pet.sick && (pet.clean < 25 || pet.food < 10 || pet.poop >= 3)) {
    if (random(100000) < (long)(35000 * h)) pet.sick = 1;
  }

  pet.food = clamp100(pet.food);
  pet.fun = clamp100(pet.fun);
  pet.energy = clamp100(pet.energy);
  pet.clean = clamp100(pet.clean);
}

void petSimulate(uint32_t sec) {
  if (sec > PET_MAX_CATCH) sec = PET_MAX_CATCH;
  while (sec > 0) {
    uint32_t s = sec > 60 ? 60 : sec;
    petStep(s);
    sec -= s;
  }
}

// Rechnet die vergangene Zeit nach
void petAdvance() {
  uint32_t now = timeNow();
  int32_t d = (int32_t)(now - pet.lastTime);
  if (d <= 0) {
    if (d < 0) pet.lastTime = now;
    return;
  }
  petSimulate((uint32_t)d);
  pet.lastTime = now;
  petDirty = true;
}

// Jede Runde aufrufen
void petBackground() {
  if (millis() - petBgLast < 1000) return;
  petBgLast = millis();
  if (petLive || mode == MODE_PET) petAdvance();
  if (petDirty && millis() - petLastSave >= PET_SAVE_MS) petSave();
}

bool petNeeds() {
  if (pet.stage == 0) return false;
  return pet.food < 25 || pet.fun < 25 || (pet.energy < 15 && !pet.asleep) || pet.poop > 0 || pet.sick;
}

void petSetLive(bool live) {
  petLive = live;
  prefs.putInt("petLive", live ? 1 : 0);
  petRebase();
}

void petOpen() {
  setOrientation(false);
  if (!petLive) petRebase();
  petAdvance();
  mode = MODE_PET;
  petScreen = PS_MAIN;
  petSel = 0;
  petAnim = PAN_NONE;
  blockButton(0);
}

void petTalk(const char* s) {
  petSay = s;
  petSayUntil = millis() + 1300;
}

void petStartAnim(int a, uint32_t ms) {
  petAnim = a;
  petAnimUntil = millis() + ms;
}

void petDo(int a) {
  if (a == PA_SET) {
    petAdvance();
    petSave();
    settingsOpenPage(SP_PET);
    return;
  }
  if (a == PA_STATS) {
    petScreen = PS_STATS;
    return;
  }
  if (pet.stage == 0) {
    petTalk("WAIT...");
    return;
  }
  switch (a) {
    case PA_FEED:
      if (pet.asleep) petTalk("ZZZ...");
      else if (pet.food >= 95) { petTalk("FULL!"); petStartAnim(PAN_NO, 800); }
      else { pet.food = clamp100(pet.food + 30); petStartAnim(PAN_EAT, 1500); petTalk("YUM!"); }
      break;
    case PA_PLAY:
      if (pet.asleep) petTalk("ZZZ...");
      else if (pet.energy < 10) { petTalk("TIRED"); petStartAnim(PAN_NO, 800); }
      else {
        petScreen = PS_GAME;
        pgRound = 0;
        pgHits = 0;
        pgPos = 0;
        pgVel = 60 + pet.stage * 10;
        pgWaitUntil = 0;
      }
      break;
    case PA_LIGHT:
      pet.asleep = !pet.asleep;
      petTalk(pet.asleep ? "NIGHT!" : "MORNING!");
      break;
    case PA_CLEAN:
      pet.poop = 0;
      pet.clean = 100;
      petStartAnim(PAN_CLEAN, 1000);
      petTalk("CLEAN!");
      break;
    case PA_MED:
      if (!pet.sick) { petTalk("NOT SICK"); petStartAnim(PAN_NO, 800); }
      else { pet.sick = 0; pet.fun = clamp100(pet.fun - 5); petStartAnim(PAN_MED, 1200); petTalk("BETTER!"); }
      break;
  }
  petSave();   // sofort speichern, damit nach RESET nichts fehlt
}

void petGameUpdate(float dt) {
  uint32_t now = millis();
  if (pgWaitUntil) {
    if ((int32_t)(now - pgWaitUntil) < 0) return;
    pgWaitUntil = 0;
    if (pgRound >= 3) {
      pet.fun = clamp100(pet.fun + pgHits * 12 + (pgHits == 3 ? 6 : 0));
      pet.energy = clamp100(pet.energy - 3);
      pet.food = clamp100(pet.food - 3);
      petSave();
      petScreen = PS_MAIN;
      blockButton(0);
      petTalk(pgHits >= 2 ? "YAY!" : "AWW...");
      return;
    }
  }
  pgPos += pgVel * dt;
  if (pgPos < 0) { pgPos = 0; pgVel = -pgVel; }
  if (pgPos > 56) { pgPos = 56; pgVel = -pgVel; }
  if (btn.pressed) {
    pgLastHit = fabsf(pgPos - 28) <= 5;
    if (pgLastHit) pgHits++;
    pgRound++;
    pgWaitUntil = now + 700;
    pgVel *= 1.2f;
  }
}

void petUpdate(float dt) {
  if (petScreen == PS_GAME) {
    petGameUpdate(dt);
    return;
  }
  if (petScreen == PS_STATS) {
    if (btn.tap || btn.longPress) petScreen = PS_MAIN;
    return;
  }
  if (btn.tap) petSel = (petSel + 1) % PA_COUNT;
  if (btn.longPress) petDo(petSel);

  if (petAnim != PAN_NONE && (int32_t)(millis() - petAnimUntil) >= 0) petAnim = PAN_NONE;

  // Verhalten, wenn es wach und nicht beschäftigt ist
  if (pet.stage > 0 && !pet.asleep && petAnim == PAN_NONE) {
    uint32_t now = millis();
    if (petBeh == PB_WALK) {
      float speed = pet.sick ? 4.0f : (petCurNeed() != PN_NONE ? 5.0f : (pet.fun > 60 ? 12.0f : 8.0f));
      float step = speed * dt;
      if (fabsf(petTarget - petX) <= step) {
        petX = petTarget;
        petBeh = PB_IDLE;
        petBehStart = now;
        petBehUntil = now + random(800, 2500);
      } else {
        petX += petTarget > petX ? step : -step;
      }
    }
    if ((int32_t)(now - petBehUntil) >= 0) petNextBehavior();
    petX = clampf(petX, 5, petMaxX());
  }
}

// Rechter Rand für das Pet (Platz für die Häufchen lassen)
float petMaxX() {
  int pw = petShape()->w * PET_S;
  int right = W - 6 - (pet.poop > 0 ? pet.poop * 7 + 2 : 0);
  return fmaxf(5.0f, (float)(right - pw));
}

void petWalkTo(float target) {
  petTarget = clampf(target, 5, petMaxX());
  petDir = petTarget >= petX ? 1 : -1;
  petBeh = PB_WALK;
  petBehUntil = millis() + 8000;
}

// Sucht die nächste Aktion aus. Braucht das Pet etwas, steht es meist
// still und kommt so weit nach links, dass die Gedankenblase Platz hat.
void petNextBehavior() {
  uint32_t now = millis();
  petBehStart = now;
  int r = random(100);
  if (petCurNeed() != PN_NONE) {
    float bubbleMax = W - 18 - petShape()->w * PET_S;
    if (petX > bubbleMax + 1 && bubbleMax >= 5) { petWalkTo(bubbleMax); return; }
    petBeh = PB_IDLE;
    petBehUntil = now + random(2000, 5000);
    return;
  }
  bool lonely = now - lastActivity > 15000;   // lange keiner gedrückt: winken
  if (lonely && r < 30) { petBeh = PB_WAVE; petBehUntil = now + 1600; return; }
  if (r < 35) { petBeh = PB_IDLE; petBehUntil = now + random(1000, 4000); return; }
  if (r < 50) { petBeh = PB_LOOK; petBehUntil = now + 1800; return; }
  if (r < (pet.fun > 60 ? 75 : 60)) {
    petBeh = random(2) ? PB_HOP : PB_WAVE;
    petBehUntil = now + (petBeh == PB_HOP ? 900 : 1400);
    return;
  }
  float d = random(8, 25);
  float dir = random(2) ? 1.0f : -1.0f;
  if (petX + dir * d > petMaxX() || petX + dir * d < 5) dir = -dir;
  petWalkTo(petX + dir * d);
}

int petCurNeed() {
  if (pet.stage == 0 || pet.asleep) return PN_NONE;
  uint8_t list[5];
  int n = 0;
  if (pet.sick) list[n++] = PN_SICK;
  if (pet.food < 25) list[n++] = PN_FOOD;
  if (pet.energy < 25) list[n++] = PN_TIRED;
  if (pet.clean < 40 || pet.poop > 0) list[n++] = PN_DIRTY;
  if (pet.fun < 25) list[n++] = PN_FUN;
  if (n == 0) return PN_NONE;
  return list[(millis() / 6000) % n];   // mehrere Wünsche wechseln sich ab
}

// Abwechselnd: 3 s nur Körpersprache, 3 s zusätzlich Gedankenblase
bool petShowBubble() {
  if (petCurNeed() == PN_NONE) return false;
  if (petAnim != PAN_NONE || (int32_t)(petSayUntil - millis()) > 0) return false;
  return millis() % 6000 >= 3000;
}

// Ein Pixel im Raster des Pets (k = Größe)
void petPx(int x, int y, int dx, int dy, int k) { box(x + dx * k, y + dy * k, k, k); }

// Gesicht: eye = PE_..., mouth = PM_..., fs = Verschiebung in Blickrichtung
void petDrawFace(int x, int y, const PetShape& s, int k, int eye, int mouth, int fs) {
  int e1 = s.ex1, e2 = s.ex2, ey = s.ey, mx = s.mx, my = s.my;
  x += fs;
  color(0);
  switch (eye) {
    case PE_CLOSED:
      petPx(x, y, e1 - 1, ey + 1, k); petPx(x, y, e1, ey + 1, k);
      petPx(x, y, e2, ey + 1, k); petPx(x, y, e2 + 1, ey + 1, k);
      break;
    case PE_SICK:
      for (int d = 0; d < 2; d++) {
        int e = d ? e2 : e1;
        petPx(x, y, e - 1, ey, k); petPx(x, y, e + 1, ey, k); petPx(x, y, e, ey + 1, k);
        petPx(x, y, e - 1, ey + 2, k); petPx(x, y, e + 1, ey + 2, k);
      }
      break;
    case PE_HAPPY:
      for (int d = 0; d < 2; d++) {
        int e = d ? e2 : e1;
        petPx(x, y, e, ey, k); petPx(x, y, e - 1, ey + 1, k); petPx(x, y, e + 1, ey + 1, k);
      }
      break;
    case PE_DOWN:   // schaut traurig nach unten
      petPx(x, y, e1, ey + 1, k);
      petPx(x, y, e2, ey + 1, k);
      break;
    default:
      petPx(x, y, e1, ey, k); petPx(x, y, e1, ey + 1, k);
      petPx(x, y, e2, ey, k); petPx(x, y, e2, ey + 1, k);
      color(1);
      pixel(x + e1 * k, y + ey * k);   // Glanzpunkt
      pixel(x + e2 * k, y + ey * k);
      color(0);
      break;
  }
  // Bäckchen (kleine Pünktchen), nicht wenn krank oder schlafend
  if (eye != PE_SICK && mouth != PM_NONE) {
    for (int d = 0; d < 2; d++) {
      int cx = x + (d ? e2 + 1 : e1 - 1) * k, cy = y + (ey + 2) * k;
      pixel(cx, cy + 1);
      pixel(cx + 1, cy);
    }
  }
  // Näschen beim Kuscheltier
  if (pet.look == 1) {
    pixel(x + mx * k + 1, y + (my - 1) * k);
    pixel(x + mx * k + 2, y + (my - 1) * k);
  }
  switch (mouth) {
    case PM_EAT:
      petPx(x, y, mx, my, k); petPx(x, y, mx + 1, my, k);
      if ((millis() / 200) % 2) { petPx(x, y, mx, my + 1, k); petPx(x, y, mx + 1, my + 1, k); }
      break;
    case PM_OPEN:
      petPx(x, y, mx, my, k); petPx(x, y, mx + 1, my, k);
      petPx(x, y, mx, my + 1, k); petPx(x, y, mx + 1, my + 1, k);
      break;
    case PM_FLAT:
      petPx(x, y, mx, my, k); petPx(x, y, mx + 1, my, k);
      break;
    case PM_SAD:
      petPx(x, y, mx, my, k); petPx(x, y, mx + 1, my, k);
      petPx(x, y, mx - 1, my + 1, k); petPx(x, y, mx + 2, my + 1, k);
      break;
    case PM_SMILE:
      petPx(x, y, mx, my, k); petPx(x, y, mx + 1, my, k);
      petPx(x, y, mx - 1, my - 1, k); petPx(x, y, mx + 2, my - 1, k);
      break;
    default:
      break;
  }
  color(1);
}

// Gedankenblase mit dem Symbol aus der Pet-Leiste
void petDrawBubble(int px, int pw, int top, int need) {
  int icon = PA_FEED;
  switch (need) {
    case PN_SICK: icon = PA_MED; break;
    case PN_TIRED: icon = PA_LIGHT; break;
    case PN_DIRTY: icon = PA_CLEAN; break;
    case PN_FUN: icon = PA_PLAY; break;
    default: break;
  }
  bool left = false;
  int bx = px + pw + 5;
  if (bx + 12 > W) { bx = px - 17; left = true; }
  if (bx < 0) { bx = W - 12; left = false; }
  int by = top + ((millis() / 500) % 2);
  color(0);
  box(bx - 1, by - 1, 14, 13);
  color(1);
  frame(bx, by, 12, 11);
  color(0);
  pixel(bx, by); pixel(bx + 11, by); pixel(bx, by + 10); pixel(bx + 11, by + 10);
  color(1);
  drawSprite(PET_ICONS[icon], 8, bx + 2, by + 2, false);
  // Pünktchen in Richtung Kopf
  if (left) { pixel(bx + 12, by + 11); pixel(bx + 14, by + 13); }
  else { pixel(bx - 1, by + 11); pixel(bx - 3, by + 13); }
}

// Zeichnet das geschlüpfte Pet mit Armen, Schwanz und Stimmung.
// x = linke Kante, ground = Unterkante, top = oberste freie Zeile,
// dir = Blickrichtung, beh/behMs = Verhalten und wie lange schon
void petDrawPet(int x, int ground, int top, int dir, int beh, uint32_t behMs, bool bubble) {
  uint32_t t = millis();
  const PetShape& s = *petShape();
  const int k = PET_S;
  int pw = s.w * k, ph = s.h * k;
  int need = petCurNeed();
  bool awake = !pet.asleep;

  // Körpersprache: zittern, Bauch knurrt, wanken
  int sx = 0;
  if (petAnim == PAN_NO) sx = ((t / 80) % 2) ? 1 : -1;
  else if (need == PN_SICK && t % 1500 < 600) sx = ((t / 60) % 2) ? 1 : -1;
  else if (need == PN_FOOD && t % 2500 < 400) sx = (t / 90) % 2;
  else if (need == PN_TIRED) sx = (t / 700) % 2;
  int room = clampi(ground - ph - top, 0, 4);
  int hop = 0;
  if (beh == PB_HOP) hop = (int)(fabsf(sinf(behMs / 450.0f * 3.1416f)) * room);
  else if (awake && need == PN_NONE && (t / 600) % 2) hop = room > 0 ? 1 : 0;   // atmen
  x += sx;
  int y = ground - ph - hop;

  drawSpriteBig(s.rows, s.h, x, y, k);

  // Arme: der vordere winkt, müde hängen sie tiefer
  int ay = y + s.ay * k + (need == PN_TIRED || need == PN_FUN ? 2 : 0);
  bool wave = beh == PB_WAVE && (t / 200) % 2;
  int lx = x - 3, rx = x + pw + 1;
  box(lx, (wave && dir < 0) ? ay - 5 : ay, 2, 4);
  box(rx, (wave && dir > 0) ? ay - 5 : ay, 2, 4);

  // Schwanz beim Kuscheltier, auf der Rückseite, wedelt wenn froh
  if (pet.look == 1) {
    int row = s.h - 3;
    const char* r = s.rows[row];
    int first = 0, last = strlen(r) - 1;
    while (r[first] == '.') first++;
    while (last > 0 && r[last] == '.') last--;
    int wag = (need == PN_NONE && awake) ? (int)((t / 250) % 2) : 0;
    int ty = y + row * k;
    int side = dir > 0 ? -1 : 1;
    int tx = dir > 0 ? x + first * k - 3 : x + (last + 1) * k + 1;
    box(tx, ty, 2, 2);
    if (pet.stage > 1) {
      box(tx + side * 2, ty - 2 + wag, 2, 2);
      box(tx + side * (2 - wag), ty - 4 + wag, 2, 2);
    }
  }

  // Gesicht
  bool happy = petAnim == PAN_EAT || petAnim == PAN_HATCH || beh == PB_HOP || beh == PB_WAVE ||
               (need == PN_NONE && (pet.fun > 80 || (int32_t)(petSayUntil - t) > 0));
  int eye = PE_OPEN, mouth = PM_SMILE;
  if (!awake) { eye = PE_CLOSED; mouth = PM_NONE; }
  else if (need == PN_SICK) { eye = PE_SICK; mouth = PM_SAD; }
  else if (need == PN_TIRED) {
    eye = (t % 3000) < 700 ? PE_OPEN : PE_CLOSED;
    uint32_t c = t % 4000;
    mouth = (c >= 1000 && c < 1800) ? PM_OPEN : PM_FLAT;   // gähnt
  }
  else if (need == PN_FOOD) mouth = (t % 1200) < 800 ? PM_OPEN : PM_FLAT;
  else if (need == PN_FUN) { eye = PE_DOWN; mouth = PM_SAD; }
  else if (need == PN_DIRTY) mouth = PM_FLAT;
  else if (happy) eye = PE_HAPPY;
  if (eye == PE_OPEN && (t % 3500) < 140) eye = PE_CLOSED;   // blinzeln
  if (petAnim == PAN_EAT) mouth = PM_EAT;
  petDrawFace(x, y, s, k, eye, mouth, dir);

  // Zeichen rund um das Pet
  if (need == PN_FOOD && t % 2500 < 400) {
    // Bauch knurrt
    int gx = rx + 3, gy = ay + 2;
    for (int i = 0; i < 4; i++) pixel(gx + i, gy - (i % 2));
  }
  if (need == PN_FUN && t % 3500 < 900) {
    // Seufzer steigt auf
    int sy = y + s.my * k - (int)((t % 3500) / 150);
    int sxp = dir > 0 ? rx + 3 : lx - 3;
    pixel(sxp, sy);
    pixel(sxp + 1, sy - 2);
  }
  if (need == PN_DIRTY) {
    // Fliegen kreisen um den Kopf
    for (int f = 0; f < 2; f++) {
      float a = t / 220.0f + f * 3.1416f;
      int fx = x + pw / 2 + (int)(cosf(a) * (pw / 2 + 4));
      int fy = y + 3 + (int)(sinf(a * 2) * 3);
      pixel(fx, fy);
      if (blink(80)) { pixel(fx - 1, fy - 1); pixel(fx + 1, fy - 1); }
    }
  }
  if (need == PN_SICK) {
    // Schweißtropfen
    int dx = dir > 0 ? x - 2 : x + pw + 1;
    int dy = y + 2 + (int)((t / 150) % 6);
    pixel(dx, dy);
    box(dx - 1, dy + 1, 3, 2);
  }
  if (need == PN_NONE && awake && pet.fun > 70 && t % 5000 < 1500) {
    // Herzchen steigt auf
    int hx = dir > 0 ? rx + 3 : lx - 7;
    int hy = y + 6 - (int)((t % 5000) / 250);
    if (hy >= top) drawSprite(PET_HEART, 4, hx, hy, false);
  }
  if (!awake) bdDrawZzz(dir > 0 ? x + pw + 3 : x - 13, y + 8);

  if (bubble) petDrawBubble(x, pw, top, need);
}

void petDrawIcons() {
  for (int i = 0; i < PA_COUNT; i++) {
    int x = 1 + i * 10;
    if (i == petSel) {
      box(x - 1, 0, 10, 9);
      color(0);
      drawSprite(PET_ICONS[i], 8, x, 1, false);
      color(1);
    } else {
      drawSprite(PET_ICONS[i], 8, x, 1, false);
    }
  }
  for (int x = 0; x < W; x += 2) pixel(x, 10);
}

void petDrawMain() {
  petDrawIcons();
  const PetShape& s = *petShape();
  int ground = 38;
  for (int x = 0; x < W; x += 3) pixel(x, ground + 1);

  // Häufchen rechts
  for (int k = 0; k < pet.poop; k++) {
    int px = 64 - k * 7;
    drawSprite(PET_POOP, 4, px, ground - 4, false);
    if (blink(400)) { pixel(px + 1, ground - 7); pixel(px + 3, ground - 8); }
  }

  const int k = PET_S;
  int pw = s.w * k, ph = s.h * k;
  int x = (int)petX;
  int y = ground - ph;

  if (pet.stage == 0) {
    // Ei wackelt, kurz vor dem Schlüpfen mit Riss
    int wob = ((millis() / 300) % 4 == 0) ? 1 : 0;
    x = (W - pw) / 2 + wob;
    drawSpriteBig(s.rows, s.h, x, y, k);
    if (pet.age > PET_HATCH * 6 / 10) {
      color(0);
      line(x + 3, y + 12, x + 7, y + 8);
      line(x + 7, y + 8, x + 11, y + 13);
      line(x + 11, y + 13, x + 16, y + 9);
      color(1);
    }
  } else {
    int dir = petDir > 0 ? 1 : -1;
    if (petBeh == PB_LOOK) dir = ((millis() - petBehStart) / 600) % 2 ? dir : -dir;
    petDrawPet(x, ground, 12, dir, petBeh, millis() - petBehStart, petShowBubble());
  }

  if (petAnim == PAN_EAT) {
    int left = (int)(petAnimUntil - millis()) / 300;   // Apfel wird kleiner
    int fx = x + (petDir < 0 ? -9 : pw + 4);
    for (int j = 0; j < left && j < 5; j++) hline(fx, ground - 2 - j, 4);
  }
  if (petAnim == PAN_CLEAN) {
    int sx = (int)(W - (petAnimUntil - millis()) * W / 1000);
    for (int yy = 12; yy < 39; yy += 2) pixel(sx, yy);
    vline(sx + 1, 12, 27);
  }
  if (petAnim == PAN_MED && blink(150)) {
    int mx = x + pw + 5;
    hline(mx - 1, y + 2, 5);
    vline(mx + 1, y, 5);
  }

  font(FONT_SMALL);
  if (petAnim == PAN_HATCH) txtBoxC(20, "HELLO!");
  else if ((int32_t)(petSayUntil - millis()) > 0) txtBoxC(20, petSay);
}

void petBar(int y, const char* label, float v) {
  txt(0, y, label);
  frame(22, y - 5, 48, 5);
  box(23, y - 4, (int)(v * 46 / 100), 3);
}

void petDrawStats() {
  char buf[24];
  font(FONT_SMALL);
  if (pet.stage == 0) {
    snprintf(buf, sizeof(buf), tr("EGG  %d%%"), (int)(pet.age * 100 / PET_HATCH));
    txt(0, 6, buf);
  } else {
    uint32_t h = pet.age / 3600;
    snprintf(buf, sizeof(buf), "%s %s %lud%luh", pet.name, tr(PET_STAGE_NAMES[pet.stage]),
             (unsigned long)(h / 24), (unsigned long)(h % 24));
    txt(0, 6, buf);
  }
  petBar(15, "FOOD", pet.food);
  petBar(23, "FUN", pet.fun);
  petBar(31, "ENRG", pet.energy);
  petBar(39, "CLEAN", pet.clean);
  if (pet.sick && blink(400)) txt(56, 6, "SICK");
}

void petDrawGame() {
  char buf[16];
  font(FONT_SMALL);
  txtC(6, pgRound < 3 ? "STOP IN THE MIDDLE" : "DONE!");
  frame(6, 16, 60, 9);
  for (int yy = 17; yy < 24; yy += 2) box(30, yy, 10, 1);
  int mx = 7 + (int)pgPos;
  box(mx, 14, 2, 13);
  snprintf(buf, sizeof(buf), tr("%d/3  HITS %d"), pgRound, pgHits);
  txtC(33, buf);
  if (pgWaitUntil) txtBoxC(23, pgLastHit ? "HIT!" : "MISS");
  if (!pgWaitUntil) txtC(39, "TAP = STOP");
}

void petDraw() {
  display.clearBuffer();
  if (petScreen == PS_GAME) petDrawGame();
  else if (petScreen == PS_STATS) petDrawStats();
  else petDrawMain();
  present();
}

// Großes Pet für das Hauptmenü: zeigt dieselbe Stimmung wie im Pet-Bereich
void iconPet(int ox) {
  uint32_t t = millis();
  const PetShape& s = *petShape();
  const int k = PET_S;
  int pw = s.w * k;
  int x = ox + 36 - pw / 2;
  hline(ox + 6, 34, 60);
  for (int i = 0; i < pet.poop && i < 3; i++) drawSprite(PET_POOP, 4, ox + 1 + i * 6, 30, false);
  if (pet.stage == 0) {
    int wob = (t % 2000 < 600) ? ((t / 100) % 2 ? 1 : -1) : 0;
    drawSpriteBig(s.rows, s.h, x + wob, 34 - s.h * k, k);
    return;
  }
  // kleine Vorstellung: umschauen, ab und zu winken oder hüpfen
  uint32_t c = t % 8000;
  int beh = PB_IDLE;
  uint32_t behMs = 0;
  if (petCurNeed() == PN_NONE && !pet.asleep) {
    if (c < 1400) { beh = PB_WAVE; behMs = c; }
    else if (c >= 4000 && c < 4900) { beh = PB_HOP; behMs = c - 4000; }
  }
  int dir = (t / 4000) % 2 ? -1 : 1;
  petDrawPet(x, 34, 3, dir, beh, behMs, petShowBubble());
}
