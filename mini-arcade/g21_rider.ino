// =====================================================================
// STUNT CAR (kleines Stunt-Auto)
// Das Auto fährt von selbst über eine Strecke mit Rampen und Lücken.
// Halten am Boden = Gas geben. Halten in der Luft = Rückwärtssalto.
// Ohne Halten richtet sich das Auto in der Luft von selbst auf und
// landet nach jeder Rampe sicher auf den Rädern.
// Landet es schief auf dem Dach oder fällt in eine Lücke, ist es vorbei.
// Für jeden ganzen Salto gibt es Bonuspunkte (sauber gelandet doppelt).
// Tipp: Für einen Salto nur etwa 0,8 s halten, dann loslassen.
// Die Werte hier oben wurden mit einer Simulation auf Machbarkeit geprüft.
// =====================================================================

const float RD_G = 120.0f;            // Schwerkraft in der Luft (px/s²)
const float RD_ACC = 70.0f;           // Gas (px/s²)
const float RD_DRAG = 18.0f;          // Bremsen ohne Gas
const float RD_SLOPE_G = 110.0f;      // Hang bremst / beschleunigt
const float RD_VMIN = 22.0f;
const float RD_VMAX = 78.0f;
const float RD_SPIN = 7.5f;           // Saltotempo (rad/s)
const float RD_LEVEL = 6.0f;          // so schnell richtet sich das Auto auf (rad/s)
const float RD_OK = 0.5f;             // so schief darf man landen (rad)
const int   RD_N = 48;

RdSeg rdS[RD_N];
int rdCount = 0, rdJumps = 0, rdBonus = 0, rdPop = 0;
float rdEndX = 0, rdEndY = 0;
float rdX = 0, rdY = 0, rdV = 0, rdAng = 0, rdVx = 0, rdVy = 0, rdRot = 0;
float rdCamY = 0, rdPopT = 0;
bool rdAir = false, rdNewBest = false;

int rdScore() { return (int)(rdX / 10.0f) + rdBonus; }

void rdAdd(float len, float dy, bool solid) {
  if (rdCount >= RD_N) return;
  RdSeg& s = rdS[rdCount++];
  s.x0 = rdEndX;
  s.y0 = rdEndY;
  s.x1 = rdEndX + len;
  s.y1 = rdEndY + dy;
  s.solid = solid;
  rdEndX += len;
  rdEndY += dy;
}

// Ein neues Streckenstück anhängen (vorher alte Stücke hinter dem Auto löschen)
void rdGenPiece() {
  int keep = 0;
  while (keep < rdCount && rdS[keep].x1 < rdX - 40) keep++;
  if (keep > 0) {
    for (int i = keep; i < rdCount; i++) rdS[i - keep] = rdS[i];
    rdCount -= keep;
  }
  int s = rdJumps;
  int r = (int)random(0, 100);
  if (r < 62 || s < 3) {
    // Rampe, Lücke, Landefläche
    int rise = 6 + (int)random(0, 4);
    int gmax = (int)fminf(10.0f + s * 1.0f, 24.0f);
    rdAdd(40 + (int)random(0, 21), 0, true);
    rdAdd(14, -rise, true);
    rdAdd(8 + (int)random(0, gmax - 8 + 1), 0, false);
    rdEndY += rise + (int)random(-3, 4);
    rdAdd(60, 0, true);
  } else if (r < 82 || s < 5) {
    // Hügel
    rdAdd(30, 0, true);
    rdAdd(16, -8, true);
    rdAdd(16, 8, true);
    rdAdd(20, 0, true);
  } else {
    // große Rampe für Saltos: längere Flugzeit, tiefer liegende Landefläche
    rdAdd(60, 0, true);
    rdAdd(12, -10, true);
    rdAdd(22 + (int)random(0, 9), 0, false);
    rdEndY += 10 + (int)random(2, 10);
    rdAdd(70, 0, true);
  }
}

bool rdGround(float x, float* gy) {
  for (int i = 0; i < rdCount; i++) {
    const RdSeg& s = rdS[i];
    if (x >= s.x0 && x <= s.x1) {
      if (!s.solid) return false;
      *gy = s.y0 + (s.y1 - s.y0) * (x - s.x0) / (s.x1 - s.x0);
      return true;
    }
  }
  return false;
}

// Steigung des Bodens als Winkel (Nase oben = positiv)
float rdSlope(float x) {
  for (int i = 0; i < rdCount; i++) {
    const RdSeg& s = rdS[i];
    if (x >= s.x0 && x <= s.x1 && s.solid) return atan2f(s.y0 - s.y1, s.x1 - s.x0);
  }
  return 0.0f;
}

float rdNorm(float a) {
  while (a > 3.1416f) a -= 6.2832f;
  while (a < -3.1416f) a += 6.2832f;
  return a;
}

void rdStart() {
  rdCount = 0;
  rdEndX = -20;
  rdEndY = 30;
  rdAdd(120, 0, true);
  for (int guard = 0; guard < 12 && rdEndX < 200; guard++) rdGenPiece();
  rdX = 0;
  rdY = 30;
  rdV = RD_VMIN;
  rdAng = 0;
  rdVx = 0;
  rdVy = 0;
  rdRot = 0;
  rdAir = false;
  rdJumps = 0;
  rdBonus = 0;
  rdPop = 0;
  rdPopT = 0;
  rdNewBest = false;
  rdCamY = rdY - 26;
  setPhase(PH_READY);
}

void rdCrash() {
  rdNewBest = rdScore() > bestRider;
  if (rdNewBest) {
    bestRider = rdScore();
    prefs.putInt("rdR", bestRider);
  }
  partsSpawn(16, rdY - rdCamY - 3);
  screenFlash(120);
  blockButton(1000);
  setPhase(PH_DEAD);
}

void rdUpdate(float dt) {
  if (phase == PH_DEAD) {
    partsUpdate(dt);
    if (phaseMs() > 900) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      rdStart();
    }
    return;
  }
  if (phase == PH_READY) {
    if (btn.pressed) setPhase(PH_PLAY);
    return;
  }

  bool hold = held();
  if (rdPopT > 0) rdPopT -= dt;

  if (!rdAir) {
    float sl = rdSlope(rdX);
    if (hold) rdV += RD_ACC * dt;
    else rdV -= RD_DRAG * dt;
    rdV -= RD_SLOPE_G * sinf(sl) * dt;
    rdV = clampf(rdV, RD_VMIN, RD_VMAX);
    float nx = rdX + rdV * cosf(sl) * dt;
    float gy = 0;
    bool g = rdGround(nx, &gy);
    float extrap = rdY - tanf(sl) * (nx - rdX);
    if (!g || gy > extrap + 0.3f) {            // Rampe oder Kuppe verlassen: abheben
      rdAir = true;
      rdVx = rdV * cosf(sl);
      rdVy = -rdV * sinf(sl);
      rdX = nx;
      if (!g) rdY = extrap;
      rdAng = sl;
      rdRot = 0;
    } else {
      rdX = nx;
      rdY = gy;
      rdAng += (sl - rdAng) * fminf(1.0f, dt * 15.0f);
    }
  } else {
    rdVy += RD_G * dt;
    rdX += rdVx * dt;
    rdY += rdVy * dt;
    if (hold) {
      rdAng += RD_SPIN * dt;
      rdRot += RD_SPIN * dt;
    } else {
      // Von selbst aufrichten: zur Neigung des Bodens, auf dem wir landen werden
      float look = rdX + rdVx * 0.25f;
      float lg = 0;
      float tg = rdGround(look, &lg) ? rdSlope(look) : 0.0f;
      float d = rdNorm(tg - rdAng);
      float stp = RD_LEVEL * dt;
      rdAng += clampf(d, -stp, stp);
    }
    float gy = 0;
    if (rdGround(rdX, &gy) && rdY >= gy) {
      if (rdY > gy + 6.0f) {                   // gegen die Kante der Landefläche
        rdCrash();
        return;
      }
      float sl = rdSlope(rdX);
      float d = rdNorm(rdAng - sl);
      if (fabsf(d) > RD_OK) {                  // auf dem Dach oder zu schief
        rdCrash();
        return;
      }
      int flips = (int)(rdRot / 6.2832f + 0.35f);
      if (flips > 0) {
        rdPop = flips * (fabsf(d) < 0.15f ? 4 : 2);
        rdBonus += rdPop;
        rdPopT = 1.2f;
        screenFlash(50);
      }
      rdAng = sl;
      rdV = clampf(rdVx / cosf(sl), RD_VMIN, RD_VMAX);
      rdY = gy;
      rdAir = false;
      rdJumps++;
    }
    if (rdY - rdCamY > 60.0f) {                // in die Lücke gefallen
      rdCrash();
      return;
    }
  }

  for (int guard = 0; guard < 6 && rdEndX < rdX + 160; guard++) rdGenPiece();
  rdCamY += (rdY - 26 - rdCamY) * fminf(1.0f, dt * 4.0f);
}

// Punkt im Auto-Koordinatensystem: u = nach vorn, p = nach oben (Pixel), Ursprung = Boden unter der Mitte
void rdCarPt(int sx, int sy, float ang, float u, float p, int* ox, int* oy) {
  float ca = cosf(ang), sa = sinf(ang);
  *ox = sx + (int)lroundf(u * ca - p * sa);
  *oy = sy + (int)lroundf(-u * sa - p * ca);
}

void rdDrawCar(int sx, int sy, float ang) {
  static const float BODY[8][2] = {{-5, 1.5f}, {5, 1.5f}, {5, 4.5f}, {3.5f, 4.5f}, {2.5f, 7}, {-1.5f, 7}, {-2.5f, 4.5f}, {-5, 4.5f}};
  int px[8], py[8];
  for (int i = 0; i < 8; i++) rdCarPt(sx, sy, ang, BODY[i][0], BODY[i][1], &px[i], &py[i]);
  for (int i = 0; i < 8; i++) line(px[i], py[i], px[(i + 1) % 8], py[(i + 1) % 8]);
  int wx, wy;
  rdCarPt(sx, sy, ang, -3.5f, 2.0f, &wx, &wy);
  disc(wx, wy, 2);
  rdCarPt(sx, sy, ang, 3.5f, 2.0f, &wx, &wy);
  disc(wx, wy, 2);
  rdCarPt(sx, sy, ang, 0.5f, 5.0f, &wx, &wy);
  pixel(wx, wy);
}

void rdDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("SCORE %d"), rdScore());
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestRider);
    int s = rdScore();
    int medal = s >= 300 ? 3 : (s >= 150 ? 2 : (s >= 60 ? 1 : 0));
    drawOverScreen("CRASH!", buf, b2, rdNewBest, medal);
    return;
  }

  display.clearBuffer();
  float camX = rdX - 16.0f;
  for (int i = 0; i < rdCount; i++) {
    const RdSeg& s = rdS[i];
    if (!s.solid) continue;
    int x0 = (int)lroundf(s.x0 - camX), x1 = (int)lroundf(s.x1 - camX);
    if (x1 < 0 || x0 > W) continue;
    int y0 = (int)lroundf(s.y0 - rdCamY), y1 = (int)lroundf(s.y1 - rdCamY);
    line(x0, y0, x1, y1);
    line(x0, y0 + 1, x1, y1 + 1);
    for (int xx = x0 < 0 ? 0 : x0; xx <= x1 && xx < W; xx += 3) {
      int ys = y0 + (x1 > x0 ? (y1 - y0) * (xx - x0) / (x1 - x0) : 0);
      pixel(xx, ys + 4);
      pixel(xx + 1, ys + 7);
    }
    if (i + 1 < rdCount && !rdS[i + 1].solid) vline(x1, y1, 7);
    if (i > 0 && !rdS[i - 1].solid) vline(x0, y0, 7);
  }

  if (phase != PH_DEAD) {
    rdDrawCar(16, (int)lroundf(rdY - rdCamY), rdAng);
  } else {
    partsDraw();
  }

  font(FONT_SMALL);
  if (phase == PH_READY) {
    txtBoxC(8, "HOLD = GAS");
    txtBoxC(16, "AIR: HOLD = FLIP");
  } else {
    snprintf(buf, sizeof(buf), "%d", rdScore());
    txtBoxR(6, buf);
    if (rdPopT > 0) {
      snprintf(buf, sizeof(buf), tr("FLIP +%d"), rdPop);
      txtBoxC(20, buf);
    }
  }
  present();
}
