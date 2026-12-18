// =====================================================================
// SPACE SHOOTER
// Das Schiff fährt von selbst nach rechts, gedrückt halten = nach links.
// Es schießt automatisch. Gegner kommen von oben.
// 5 Leben: Ein Gegner, der durchkommt oder das Schiff trifft, kostet eins.
// =====================================================================

const int   SH_SHIP_W   = 7;
const int   SH_SHIP_Y   = 34;          // Schiff: y 34..38
const float SH_MOVE     = 42.0f;       // Pixel pro Sekunde
const float SH_FIRE_IV  = 0.3f;        // Sekunden zwischen zwei Schüssen
const float SH_SHOT_V   = 95.0f;
const float SH_HURT_T   = 1.5f;        // unverwundbar nach einem Treffer
const float SH_BOOM_T   = 0.25f;
const int   SH_MAX_E    = 8;
const int   SH_MAX_S    = 6;
const int   SH_MAX_B    = 4;

const char* const SH_SPR_SHIP[5]  = {"...#...", "..###..", "#.###.#", "#######", "##.#.##"};
const char* const SH_SPR_SMALL[4] = {".###.", "#.#.#", "#####", ".#.#."};
const char* const SH_SPR_ZIG[4]   = {"#.#.#", ".###.", "##.##", "#...#"};
const char* const SH_SPR_BIG[5]   = {"..###..", ".#####.", "##.#.##", "#######", "#.#.#.#"};
const int8_t SH_W[3]   = {5, 5, 7};
const int8_t SH_H[3]   = {4, 4, 5};
const int8_t SH_HP[3]  = {1, 1, 3};
const int8_t SH_PTS[3] = {1, 2, 3};

const int8_t SH_STAR_X[8]  = {5, 14, 23, 31, 40, 52, 60, 67};
const int8_t SH_STAR_Y0[8] = {3, 27, 12, 35, 8, 20, 30, 15};

ShEnemy shEn[SH_MAX_E];
ShShot shShots[SH_MAX_S];
ShBoom shBooms[SH_MAX_B];
float shX = 32;
float shFireT = 0, shSpawnT = 0, shTime = 0, shStars = 0, shHurtT = 0;
int shLives = 5;
int shScore = 0;
bool shNewBest = false;

const char* const* shSprite(uint8_t type) {
  if (type == SH_BIG) return SH_SPR_BIG;
  if (type == SH_ZIG) return SH_SPR_ZIG;
  return SH_SPR_SMALL;
}

// Zickzack-Gegner schwingen um ihre Grund-Position
float shEnemyX(const ShEnemy& e) {
  if (e.type == SH_ZIG) return e.x + sinf(e.t * 3.0f) * 6.0f;
  return e.x;
}

// Sterne ziehen nach unten (zwei Geschwindigkeiten)
void shDrawStars(int ox, float s) {
  for (int i = 0; i < 8; i++) {
    float spd = (i % 2) ? 12.0f : 6.0f;
    int y = ((int)(SH_STAR_Y0[i] + s * spd)) % H;
    pixel(ox + SH_STAR_X[i], y);
  }
}

void shStart() {
  shX = (W - SH_SHIP_W) / 2;
  for (int i = 0; i < SH_MAX_E; i++) shEn[i].active = false;
  for (int i = 0; i < SH_MAX_S; i++) shShots[i].active = false;
  for (int i = 0; i < SH_MAX_B; i++) shBooms[i].t = 0;
  shFireT = 0.2f;
  shSpawnT = 1.0f;
  shTime = 0;
  shHurtT = 0;
  shLives = 5;
  shScore = 0;
  shNewBest = false;
  setPhase(PH_READY);
}

void shBoom(float x, float y, float t) {
  int slot = 0;
  for (int i = 0; i < SH_MAX_B; i++) {
    if (shBooms[i].t <= 0) { slot = i; break; }
  }
  shBooms[slot].x = x;
  shBooms[slot].y = y;
  shBooms[slot].t = t;
}

void shSpawn() {
  for (int i = 0; i < SH_MAX_E; i++) {
    if (shEn[i].active) continue;
    ShEnemy& e = shEn[i];
    int r = random(0, 100);
    if (shTime > 25 && r < 20) e.type = SH_BIG;
    else if (shTime > 10 && r < 45) e.type = SH_ZIG;
    else e.type = SH_SMALL;
    int w = SH_W[e.type];
    if (e.type == SH_ZIG) e.x = random(7, W - w - 6);
    else e.x = random(1, W - w);
    e.y = -SH_H[e.type];
    e.vy = 6.0f + fminf(shTime * 0.08f, 6.0f) + random(0, 3);
    if (e.type == SH_BIG) e.vy *= 0.7f;
    e.t = random(0, 628) / 100.0f;
    e.hp = SH_HP[e.type];
    e.active = true;
    return;
  }
}

void shHurt() {
  if (shHurtT > 0) return;
  shLives--;
  screenFlash(100);
  shHurtT = SH_HURT_T;
  if (shLives > 0) return;
  shNewBest = shScore > bestShoot;
  if (shNewBest) {
    bestShoot = shScore;
    prefs.putInt("shoot", bestShoot);
  }
  partsSpawn(shX + 3, SH_SHIP_Y + 2);
  screenFlash(150);
  blockButton(1000);
  setPhase(PH_DEAD);
}

void shUpdateBooms(float dt) {
  for (int i = 0; i < SH_MAX_B; i++) {
    if (shBooms[i].t > 0) shBooms[i].t -= dt;
  }
}

void shUpdate(float dt) {
  shStars += dt;

  if (phase == PH_READY) {
    if (btn.pressed) setPhase(PH_PLAY);
    return;
  }

  if (phase == PH_DEAD) {
    partsUpdate(dt);
    shUpdateBooms(dt);
    if (phaseMs() > 1000) setPhase(PH_OVER);
    return;
  }

  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      shStart();
    }
    return;
  }

  // PH_PLAY
  shTime += dt;
  if (shHurtT > 0) shHurtT -= dt;
  shUpdateBooms(dt);

  // Lenken: von selbst nach rechts, gedrückt nach links, am Rand anhalten
  shX += (held() ? -SH_MOVE : SH_MOVE) * dt;
  shX = clampf(shX, 1.0f, (float)(W - 1 - SH_SHIP_W));

  // Automatisch schießen
  shFireT -= dt;
  if (shFireT <= 0) {
    shFireT += SH_FIRE_IV;
    for (int i = 0; i < SH_MAX_S; i++) {
      if (shShots[i].active) continue;
      shShots[i].x = shX + 3;
      shShots[i].y = SH_SHIP_Y - 3;
      shShots[i].active = true;
      break;
    }
  }
  for (int i = 0; i < SH_MAX_S; i++) {
    if (!shShots[i].active) continue;
    shShots[i].y -= SH_SHOT_V * dt;
    if (shShots[i].y < -3) shShots[i].active = false;
  }

  // Neue Gegner, mit der Zeit immer öfter
  shSpawnT -= dt;
  if (shSpawnT <= 0) {
    shSpawn();
    shSpawnT = fmaxf(0.9f, 1.8f - shTime * 0.008f) * (random(80, 121) / 100.0f);
  }

  for (int i = 0; i < SH_MAX_E; i++) {
    ShEnemy& e = shEn[i];
    if (!e.active) continue;
    e.t += dt;
    e.y += e.vy * dt;
    int ex = (int)shEnemyX(e);
    int ey = (int)e.y;
    int w = SH_W[e.type], h = SH_H[e.type];

    for (int s = 0; s < SH_MAX_S; s++) {
      if (!shShots[s].active) continue;
      if (!rectHit((int)shShots[s].x, (int)shShots[s].y, 1, 3, ex, ey, w, h)) continue;
      shShots[s].active = false;
      e.hp--;
      if (e.hp == 0) {
        e.active = false;
        shScore += SH_PTS[e.type];
        shBoom(ex + w / 2, ey + h / 2, SH_BOOM_T);
      } else {
        shBoom(shShots[s].x, ey + h, 0.1f);
      }
      break;
    }
    if (!e.active) continue;

    if (rectHit((int)shX, SH_SHIP_Y + 1, SH_SHIP_W, 4, ex, ey, w, h)) {
      e.active = false;
      shBoom(ex + w / 2, ey + h / 2, SH_BOOM_T);
      shHurt();
      if (phase != PH_PLAY) return;
    } else if (e.y > H) {
      e.active = false;
      shHurt();
      if (phase != PH_PLAY) return;
    }
  }
}

void shDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("SCORE %d"), shScore);
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestShoot);
    int medal = shScore >= 100 ? 3 : (shScore >= 60 ? 2 : (shScore >= 30 ? 1 : 0));
    drawOverScreen("GAME OVER", buf, b2, shNewBest, medal);
    return;
  }

  display.clearBuffer();
  shDrawStars(0, shStars);

  for (int i = 0; i < SH_MAX_E; i++) {
    if (!shEn[i].active) continue;
    drawSprite(shSprite(shEn[i].type), SH_H[shEn[i].type], (int)shEnemyX(shEn[i]), (int)shEn[i].y, false);
  }
  for (int i = 0; i < SH_MAX_S; i++) {
    if (shShots[i].active) vline((int)shShots[i].x, (int)shShots[i].y, 3);
  }
  for (int i = 0; i < SH_MAX_B; i++) {
    if (shBooms[i].t <= 0) continue;
    int r = 1 + (int)((SH_BOOM_T - shBooms[i].t) * 12.0f);
    circle((int)shBooms[i].x, (int)shBooms[i].y, r);
  }

  if (phase == PH_DEAD) {
    partsDraw();
  } else if (shHurtT <= 0 || blink(100)) {
    drawSprite(SH_SPR_SHIP, 5, (int)shX, SH_SHIP_Y, false);
  }

  if (phase == PH_READY) {
    font(FONT_SMALL);
    txtBoxC(9, "HOLD = LEFT");
    txtBoxC(17, "LET GO = RIGHT");
    if (blink(400)) txtBoxC(28, "TAP = START");
  } else {
    for (int i = 0; i < shLives; i++) box(1 + i * 4, 1, 3, 2);
    font(FONT_SMALL);
    snprintf(buf, sizeof(buf), "%d", shScore);
    txtBoxR(6, buf);
  }
  present();
}
