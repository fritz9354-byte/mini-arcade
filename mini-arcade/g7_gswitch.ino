// =====================================================================
// G-SWITCH
// Tippen = Schwerkraft umdrehen (nur auf Boden oder Decke).
// Löchern und Blöcken ausweichen.
// =====================================================================

const int   GS_X         = 16;
const int   GS_PW        = 4;
const int   GS_PH        = 6;
const int   GS_FLOOR     = 35;       // Bodenlinie
const int   GS_CEIL      = 4;        // Deckenlinie
const int   GS_FLOOR_Y   = GS_FLOOR - GS_PH;
const int   GS_CEIL_Y    = GS_CEIL + 1;
const int   GS_PILLAR    = 13;
const float GS_GRAV      = 330.0f;
const float GS_MAXV      = 140.0f;
const float GS_SPEED_MIN = 40.0f;
const float GS_SPEED_MAX = 72.0f;
const float GS_ACCEL     = 1.2f;
const float GS_BUFFER    = 0.12f;
const int   GS_SEC       = 10;

GsSection gsS[GS_SEC];
float gsY = GS_FLOOR_Y, gsV = 0, gsDist = 0, gsSpeed = GS_SPEED_MIN, gsBuffer = 0, gsGenX = 0;
int gsDir = 1, gsScore = 0, gsLastSide = 1;
bool gsGround = true, gsNewBest = false, gsGenHaz = false;

void gsGen(int i) {
  GsSection& s = gsS[i];
  s.x = gsGenX;
  if (gsGenHaz) {
    // Gefahr meistens auf der anderen Seite als zuletzt
    int side = random(100) < 65 ? 3 - gsLastSide : gsLastSide;
    gsLastSide = side;
    s.haz = side;
    s.kind = random(100) < 35 ? 1 : 0;
    s.len = s.kind ? (int)random(5, 10) : (int)random(18, 20 + (int)(gsSpeed * 0.5f));
  } else {
    // Freie Strecke: lang genug, um sicher umzuschalten
    s.haz = 0;
    s.kind = 0;
    s.len = (int)(gsSpeed * 0.6f) + 6 + (int)random(0, 28);
  }
  gsGenHaz = !gsGenHaz;
  gsGenX += s.len;
}

void gsStart() {
  gsSpeed = GS_SPEED_MIN;
  gsGenX = -10;
  gsGenHaz = false;
  gsLastSide = 2;
  for (int i = 0; i < GS_SEC; i++) gsGen(i);
  gsS[0].len = 110;          // ruhiger Anfang
  gsGenX = -10;
  for (int i = 0; i < GS_SEC; i++) {
    gsS[i].x = gsGenX;
    gsGenX += gsS[i].len;
  }
  gsY = GS_FLOOR_Y;
  gsV = 0;
  gsDir = 1;
  gsGround = true;
  gsDist = 0;
  gsBuffer = 0;
  gsScore = 0;
  gsNewBest = false;
  setPhase(PH_READY);
}

int gsSecAt(float wx) {
  for (int i = 0; i < GS_SEC; i++) {
    if (wx >= gsS[i].x && wx < gsS[i].x + gsS[i].len) return i;
  }
  return -1;
}

// side 1 = Boden, 2 = Decke
bool gsSolid(int side, float wx) {
  int i = gsSecAt(wx);
  if (i < 0) return true;
  return !(gsS[i].haz == side && gsS[i].kind == 0);
}

bool gsSupported(int side) {
  float px = gsDist + GS_X;
  return gsSolid(side, px + 1) || gsSolid(side, px + GS_PW - 2);
}

void gsFlip() {
  gsDir = -gsDir;
  gsGround = false;
  gsV = 30.0f * gsDir;
  gsBuffer = 0;
}

void gsDie() {
  gsScore = (int)(gsDist / 8);
  gsNewBest = gsScore > bestGs;
  if (gsNewBest) {
    bestGs = gsScore;
    prefs.putInt("gsw", bestGs);
  }
  partsSpawn(GS_X + 2, clampf(gsY + 3, 2, H - 2));
  screenFlash(120);
  blockButton(1000);
  setPhase(PH_DEAD);
}

void gsUpdate(float dt) {
  if (phase == PH_READY) {
    if (btn.pressed) setPhase(PH_PLAY);
    return;
  }
  if (phase == PH_DEAD) {
    partsUpdate(dt);
    if (phaseMs() > 900) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      gsStart();
    }
    return;
  }

  // PH_PLAY
  gsSpeed = fminf(gsSpeed + GS_ACCEL * dt, GS_SPEED_MAX);
  gsDist += gsSpeed * dt;

  if (btn.pressed) {
    if (gsGround) gsFlip();
    else gsBuffer = GS_BUFFER;
  }
  if (gsBuffer > 0) gsBuffer -= dt;

  if (!gsGround) {
    float prevY = gsY;
    gsV = clampf(gsV + GS_GRAV * gsDir * dt, -GS_MAXV, GS_MAXV);
    gsY += gsV * dt;
    bool land = false;
    if (gsDir > 0 && prevY <= GS_FLOOR_Y + 0.01f && gsY >= GS_FLOOR_Y && gsSupported(1)) {
      gsY = GS_FLOOR_Y;
      land = true;
    }
    if (gsDir < 0 && prevY >= GS_CEIL_Y - 0.01f && gsY <= GS_CEIL_Y && gsSupported(2)) {
      gsY = GS_CEIL_Y;
      land = true;
    }
    if (land) {
      gsV = 0;
      gsGround = true;
      if (gsBuffer > 0) gsFlip();
    }
  } else if (!gsSupported(gsDir > 0 ? 1 : 2)) {
    gsGround = false;
  }

  int py = (int)(gsY + 0.5f);
  for (int i = 0; i < GS_SEC; i++) {
    const GsSection& s = gsS[i];
    if (s.kind != 1) continue;
    int sx = (int)(s.x - gsDist);
    int by = s.haz == 1 ? GS_FLOOR - GS_PILLAR : GS_CEIL + 1;
    if (rectHit(GS_X, py, GS_PW, GS_PH, sx, by, s.len, GS_PILLAR)) {
      gsDie();
      return;
    }
  }

  // Abschnitte, die links raus sind, wandern nach vorne
  for (int i = 0; i < GS_SEC; i++) {
    if (gsS[i].x + gsS[i].len < gsDist - 8) gsGen(i);
  }

  if (gsY > H + 4 || gsY < -GS_PH - 4) gsDie();
}

void gsDrawPlayer(int x, int y) {
  // Kleiner Roboter, an der Decke kopfüber
  static const char* const ROBOT[2][6] = {
    {".##.", "####", "##.#", "####", "#..#", "#..."},
    {".##.", "####", "##.#", "####", "#..#", "...#"},
  };
  int f = (gsGround && phase == PH_PLAY) ? ((int)(gsDist / 4)) % 2 : 0;
  for (int r = 0; r < GS_PH; r++) {
    int yy = gsDir > 0 ? y + r : y + GS_PH - 1 - r;
    for (int c = 0; c < GS_PW; c++) {
      if (ROBOT[f][r][c] == '#') pixel(x + c, yy);
    }
  }
}

void gsDrawWorld() {
  int d = (int)gsDist;

  // Sterne im Hintergrund
  int off = (int)(gsDist * 0.3f);
  for (int k = 0; k < 10; k++) {
    int x = ((k * 29 + 7) - off) % W;
    if (x < 0) x += W;
    pixel(x, 9 + (k * 11) % 22);
  }

  for (int i = 0; i < GS_SEC; i++) {
    const GsSection& s = gsS[i];
    int sx = (int)(s.x - gsDist);
    if (sx > W || sx + s.len < 0) continue;
    int x0 = sx < 0 ? 0 : sx;
    int x1 = sx + s.len > W ? W : sx + s.len;

    bool floorHole = s.haz == 1 && s.kind == 0;
    bool ceilHole = s.haz == 2 && s.kind == 0;
    if (!floorHole) {
      hline(sx, GS_FLOOR, s.len);
      for (int x = x0; x < x1; x++) {
        for (int y = GS_FLOOR + 2; y < H; y++) {
          if (((x + d + y) & 3) == 0) pixel(x, y);
        }
      }
    } else {
      vline(sx, GS_FLOOR, H - GS_FLOOR);
      vline(sx + s.len - 1, GS_FLOOR, H - GS_FLOOR);
    }
    if (!ceilHole) {
      hline(sx, GS_CEIL, s.len);
      for (int x = x0; x < x1; x++) {
        for (int y = 0; y < GS_CEIL - 1; y++) {
          if (((x + d - y) & 3) == 0) pixel(x, y);
        }
      }
    } else {
      vline(sx, 0, GS_CEIL + 1);
      vline(sx + s.len - 1, 0, GS_CEIL + 1);
    }

    if (s.kind == 1) {
      // Block mit Stacheln an der Spitze
      bool fl = s.haz == 1;
      int by = fl ? GS_FLOOR - GS_PILLAR + 2 : GS_CEIL + 1;
      int bh = GS_PILLAR - 2;
      frame(sx, by, s.len, bh);
      for (int x = x0; x < x1; x++) {
        for (int y = by + 1; y < by + bh - 1; y++) {
          if (((x + d + y) % 3) == 0) pixel(x, y);
        }
      }
      int tip = fl ? GS_FLOOR - GS_PILLAR : GS_CEIL + GS_PILLAR - 1;
      int base = fl ? tip + 1 : tip - 1;
      for (int x = sx + 1; x < sx + s.len - 1; x += 2) {
        pixel(x, tip);
        pixel(x, base);
        pixel(x + 1, base);
      }
    }
  }
}

void gsDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("DIST %dm"), gsScore);
    snprintf(b2, sizeof(b2), tr("BEST %dm"), bestGs);
    int medal = gsScore >= 800 ? 3 : (gsScore >= 400 ? 2 : (gsScore >= 200 ? 1 : 0));
    drawOverScreen("GAME OVER", buf, b2, gsNewBest, medal);
    return;
  }

  display.clearBuffer();
  gsDrawWorld();
  if (phase == PH_DEAD) partsDraw();
  else gsDrawPlayer(GS_X, (int)(gsY + 0.5f));

  font(FONT_SMALL);
  if (phase == PH_READY) {
    snprintf(buf, sizeof(buf), tr("BEST %dm"), bestGs);
    txtBoxC(13, buf);
    if (blink(500)) txtBoxC(22, "TAP = FLIP");
  } else {
    snprintf(buf, sizeof(buf), "%dm", (int)(gsDist / 8));
    txtBoxR(12, buf);
  }
  present();
}
