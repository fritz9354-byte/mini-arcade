// =====================================================================
// VORSCHAUBILDER (animiert, ganze Breite, ox = Verschiebung beim Wischen)
// Unten (ab y = 36) bleibt Platz für die Seiten-Punkte.
// =====================================================================

// Weiche Kurve 0..1 -> 0..1
float smooth01(float f) {
  f = clampf(f, 0.0f, 1.0f);
  return f * f * (3.0f - 2.0f * f);
}

int fbPreviewGap(int k) {
  static const int8_t GAPS[3] = {12, 22, 17};
  return GAPS[((k % 3) + 3) % 3];
}

void iconFlappy(int ox) {
  const int FLOOR = 34;
  uint32_t step = millis() / 60;
  int s = step % 36;
  int k0 = step / 36;
  hline(ox, FLOOR, W);
  for (int i = 0; i < 3; i++) {
    int px = ox + 24 + i * 36 - s;
    int gy = fbPreviewGap(k0 + i);
    int top = gy - 7, bot = gy + 7;
    frame(px, -1, 7, top - 2);
    box(px - 1, top - 3, 9, 3);
    box(px - 1, bot, 9, 3);
    frame(px, bot + 3, 7, FLOOR - bot - 3);
  }
  // Vogel fliegt zur Lücke der nächsten Röhre
  int bx = 14;
  int next = 0;
  while (24 + next * 36 - s + 8 <= bx) next++;
  int d = 24 + next * 36 - s - bx;
  float f = smooth01((28.0f - d) / 20.0f);
  int from = fbPreviewGap(k0 + next - 1), to = fbPreviewGap(k0 + next);
  int by = (int)(from + (to - from) * f) - 3 + (blink(300) ? 0 : 1);
  int x = ox + bx;
  box(x, by + 1, 6, 4);
  hline(x + 1, by, 4);
  color(0);
  pixel(x + 4, by + 1);
  color(1);
  pixel(x + 6, by + 2);
  pixel(x + 6, by + 3);
  pixel(x + 7, by + 3);
  if (blink(150)) line(x + 1, by + 1, x - 1, by - 1);
  else line(x + 1, by + 4, x - 1, by + 6);
}

void iconDino(int ox) {
  static const char* const DINO[2][10] = {
    {"...#####", "...##.##", "...#####", ".#######", "######..", "#######.", ".#####..", ".#####..", "..#.#...", "..#....."},
    {"...#####", "...##.##", "...#####", ".#######", "######..", "#######.", ".#####..", ".#####..", "..#.#...", "....#..."},
  };
  const int FLOOR = 34;
  uint32_t t = millis();
  uint32_t c = t % 2000;
  // Wolken und Steinchen
  int cl = (t / 120) % 90;
  int cx = ox + 70 - cl;
  hline(cx + 3, 5, 4); pixel(cx + 2, 6); pixel(cx + 7, 6); hline(cx, 7, 10);
  hline(ox, FLOOR, W);
  int ps = (t / 25) % 12;
  for (int x = -ps; x < W + 12; x += 12) {
    pixel(ox + x + 2, FLOOR + 1);
    pixel(ox + x + 8, FLOOR + 1);
  }
  // Kaktus läuft durch, der Dino springt rechtzeitig
  int kx = ox + 76 - (int)(c * 0.05f);
  box(kx + 2, FLOOR - 11, 4, 11);
  box(kx, FLOOR - 8, 2, 4);
  box(kx + 6, FLOOR - 10, 2, 4);
  int jump = 0;
  if (c > 840 && c < 1640) jump = (int)(15 * sinf((c - 840) / 800.0f * 3.1416f));
  int frameNo = jump > 0 ? 0 : (t / 120) % 2;
  drawSpriteBig(DINO[frameNo], 10, ox + 6, FLOOR - 20 - jump, 2);
}

void iconDash(int ox) {
  const int FLOOR = 33;
  uint32_t t = millis();
  uint32_t c = t % 1500;
  hline(ox, FLOOR, W);
  int ps = (t / 20) % 8;
  for (int x = -ps; x < W + 8; x += 8) line(ox + x, FLOOR + 2, ox + x + 2, FLOOR + 1);
  // Stachel
  static const uint8_t HS[12] = {2, 4, 6, 8, 10, 12, 12, 10, 8, 6, 4, 2};
  int sx = ox + 76 - (int)(c * 0.0613f);
  for (int i = 0; i < 12; i++) vline(sx + i, FLOOR - HS[i], HS[i]);
  // Würfel springt und dreht sich pro Sprung um 90 Grad (landet flach, ohne Ruck)
  float jump = 0, f = 0;
  if (c > 600 && c < 1400) {
    f = (c - 600) / 800.0f;
    jump = 18.0f * sinf(f * 3.1416f);
  } else if (c >= 1400) {
    f = 1.0f;
  }
  float ang = ((t / 1500) % 4 + f) * 1.5708f;
  gdPreviewCube(ox + 14, FLOOR - 12 - (int)lroundf(jump), ang);
}

void iconHook(int ox) {
  uint32_t t = millis();
  int ax = ox + 36, ay = 4;
  circle(ax, ay, 2);
  circle(ox + 8, 8, 1);
  circle(ox + 64, 8, 1);
  float a = 1.0f * sinf(t * 6.2832f / 1800.0f);
  int hx = ax + (int)lroundf(sinf(a) * 16);
  int hy = ay + (int)lroundf(cosf(a) * 16);
  line(ax, ay, hx, hy);
  // Strichmännchen hängt am Seil, Beine schlenkern
  int bx = hx - 3;
  circle(bx, hy + 3, 2);
  line(bx, hy + 5, bx, hy + 10);
  line(bx, hy + 6, hx, hy);
  line(bx, hy + 6, bx - 3, hy + 9);
  int k = a > 0 ? 1 : -1;
  line(bx, hy + 10, bx - 2 + k, hy + 14);
  line(bx, hy + 10, bx + 2 + k, hy + 14);
}

void iconCana(int ox) {
  static const int8_t BW[4] = {28, 22, 30, 24};
  static const int8_t BR[4] = {20, 25, 18, 23};
  const int GAP = 8, CYCLE = 136;
  uint32_t t = millis();
  int scroll = (int)((t * 30UL / 1000UL) % CYCLE);
  // Häuser
  int s = -scroll;
  for (int rep = 0; rep < 2; rep++) {
    for (int i = 0; i < 4; i++) {
      int x = ox + s;
      if (x < ox + W && x + BW[i] > ox) {
        frame(x, BR[i], BW[i], 36 - BR[i]);
        for (int y = BR[i] + 3; y < 34; y += 3) {
          for (int wx = 3; wx < BW[i] - 2; wx += 4) pixel(x + wx, y);
        }
      }
      s += BW[i] + GAP;
    }
  }
  // Läufer: rennt auf den Dächern und springt über die Lücken
  const int RX = 20;
  int q = ((scroll + RX - 4) % CYCLE + CYCLE) % CYCLE;
  int start = 0, i = 0;
  while (i < 3 && q >= start + BW[i] + GAP) { start += BW[i] + GAP; i++; }
  int e = start + BW[i];
  float y = BR[i];
  bool air = false;
  if (q >= e - 8) {
    float f = (q - (e - 8)) / 16.0f;
    int nr = BR[(i + 1) % 4];
    y = BR[i] + (nr - BR[i]) * f - sinf(f * 3.1416f) * 9.0f;
    air = true;
  }
  int x = ox + RX, fy = (int)y;
  box(x + 2, fy - 9, 2, 2);
  line(x + 3, fy - 7, x + 2, fy - 4);
  if (air) {
    line(x + 3, fy - 6, x + 5, fy - 8);
    line(x + 3, fy - 6, x, fy - 7);
    line(x + 2, fy - 4, x + 4, fy - 3);
    pixel(x + 4, fy - 2);
    line(x + 2, fy - 4, x, fy - 2);
  } else if ((t / 110) % 2 == 0) {
    line(x + 3, fy - 6, x + 5, fy - 5);
    line(x + 3, fy - 6, x + 1, fy - 5);
    line(x + 2, fy - 4, x + 4, fy - 1);
    line(x + 2, fy - 4, x, fy - 1);
  } else {
    line(x + 3, fy - 6, x + 4, fy - 4);
    line(x + 2, fy - 4, x + 2, fy - 1);
    line(x + 2, fy - 4, x + 4, fy - 2);
  }
}

void iconStack(int ox) {
  static const int8_t BX[5] = {22, 24, 25, 27, 27};
  static const int8_t BWD[5] = {28, 26, 24, 21, 20};
  hline(ox + 14, 35, 44);
  for (int i = 0; i < 5; i++) box(ox + BX[i], 31 - i * 4, BWD[i], 3);
  // Neuer Block schwingt hin und her
  uint32_t t = millis();
  int mx = ox + 27 + (int)lroundf(sinf(t / 380.0f) * 18);
  box(mx, 11, 20, 3);
  // Perfekt-Rahmen blitzt ab und zu auf
  uint32_t c = t % 2400;
  if (c < 300) {
    int e = 1 + c / 100;
    frame(ox + BX[4] - e, 15 - e, BWD[4] + 2 * e, 3 + 2 * e);
  }
}

void iconGs(int ox) {
  static const char* const ROBOT[2][6] = {
    {".##.", "####", "##.#", "####", "#..#", "#..."},
    {".##.", "####", "##.#", "####", "#..#", "...#"},
  };
  const int CEIL = 3, FLOOR = 33;
  uint32_t t = millis();
  uint32_t c = t % 2000;
  hline(ox, CEIL, W);
  hline(ox, FLOOR, W);
  int ps = (t / 17) % 4;
  for (int x = -ps; x < W + 4; x += 4) {
    pixel(ox + x, CEIL - 2);
    pixel(ox + x + 2, FLOOR + 2);
  }
  // Hindernisse: unten, während der Roboter oben ist, und umgekehrt
  for (int k = 0; k < 2; k++) {
    int mid = k == 0 ? 400 : 1400;
    int dt = (int)mid - (int)c;
    if (dt < -1000) dt += 2000;
    if (dt >= 1000) dt -= 2000;
    int bx = ox + 17 + (int)(dt * 0.06f);
    if (k == 0) box(bx, FLOOR - 7, 6, 7);
    else box(bx, CEIL + 1, 6, 7);
  }
  // Roboter wechselt zwischen Decke und Boden
  const int TOP = CEIL + 1, BOT = FLOOR - 12;
  int y;
  bool up;
  if (c < 800) { y = TOP; up = true; }
  else if (c < 1000) { y = TOP + (int)((BOT - TOP) * smooth01((c - 800) / 200.0f)); up = c < 900; }
  else if (c < 1800) { y = BOT; up = false; }
  else { y = BOT - (int)((BOT - TOP) * smooth01((c - 1800) / 200.0f)); up = c >= 1900; }
  bool ground = c < 800 || (c >= 1000 && c < 1800);
  int f = ground ? (t / 120) % 2 : 0;
  for (int r = 0; r < 6; r++) {
    int yy = up ? y + (5 - r) * 2 : y + r * 2;
    for (int col = 0; col < 4; col++) {
      if (ROBOT[f][r][col] == '#') box(ox + 16 + col * 2, yy, 2, 2);
    }
  }
}

void iconFish(int ox) {
  uint32_t t = millis();
  // Wellen
  int wv = (t / 120) % 8;
  for (int x = 0; x < W; x++) pixel(ox + x, 8 + (((x + wv) % 8) < 4 ? 0 : 1));
  // Meeresgrund mit Seegras
  for (int x = 1; x < W; x += 3) pixel(ox + x, 34);
  for (int k = 0; k < 3; k++) {
    int sx = ox + 8 + k * 26;
    int sw = ((t / 400) + k) % 2;
    vline(sx, 30, 4);
    pixel(sx + (sw ? 1 : -1), 29);
    pixel(sx + (sw ? 1 : -1), 28);
  }
  // Angelschnur mit Haken wippt auf und ab
  int hx = ox + 36;
  int hy = 20 + (int)lroundf(sinf(t / 700.0f) * 8);
  vline(hx, 0, hy - 2);
  pixel(hx, hy);
  pixel(hx + 1, hy + 1);
  pixel(hx + 2, hy);
  pixel(hx + 2, hy - 1);
  // Fische schwimmen in verschiedenen Tiefen
  int a = (int)((t * 14UL / 1000UL) % 92);
  int b = (int)((t * 9UL / 1000UL) % 92);
  int d = (int)((t * 6UL / 1000UL) % 92);
  drawSprite(FI_SPR_SMALL, 3, ox + a - 10, 14, false);
  drawSprite(FI_SPR_MID, 5, ox + 80 - b, 20, true);
  drawSprite(FI_SPR_DEEP, 5, ox + d - 12, 27, false);
}

// Schlange läuft im Kreis und frisst Futter auf ihrem Weg
void iconSnake(int ox) {
  const int CW = 16, CH = 8, L = 2 * (CW - 1) + 2 * (CH - 1);   // 44 Felder Rundweg
  const int X0 = ox + 12, Y0 = 6;
  int s = (millis() / 130) % L;
  int px[8], py[8];
  for (int i = 0; i < 8; i++) {
    int k = (i == 7) ? ((s / 11) + 1) * 11 % L : (s - i + L) % L;   // 7 = Futter
    int cx, cy;
    if (k < CW - 1) { cx = k; cy = 0; }
    else if (k < CW - 1 + CH - 1) { cx = CW - 1; cy = k - (CW - 1); }
    else if (k < 2 * (CW - 1) + CH - 1) { cx = CW - 1 - (k - (CW - 1 + CH - 1)); cy = CH - 1; }
    else { cx = 0; cy = CH - 1 - (k - (2 * (CW - 1) + CH - 1)); }
    px[i] = X0 + cx * 3;
    py[i] = Y0 + cy * 3;
  }
  snDrawFood(px[7], py[7]);
  for (int i = 0; i < 7; i++) {
    int dx = i < 6 ? (px[i + 1] - px[i]) / 3 : 0;
    int dy = i < 6 ? (py[i + 1] - py[i]) / 3 : 0;
    snDrawSeg(px[i], py[i], dx, dy);
  }
}

// Schiff pendelt unten und schießt, oben platzt ab und zu ein Gegner
void iconShooter(int ox) {
  uint32_t t = millis();
  shDrawStars(ox, t / 1000.0f);
  int sx = ox + 32 + (int)lroundf(sinf(t / 700.0f) * 20.0f);
  drawSprite(SH_SPR_SHIP, 5, sx, 30, false);
  for (int k = 0; k < 3; k++) {
    int y = 26 - (int)(((t / 6) + k * 9) % 27);
    vline(sx + 3, y, 3);
  }
  int bob = (int)lroundf(sinf(t / 500.0f) * 3.0f);
  int gone = (t / 800) % 4;           // dieser Gegner ist gerade geplatzt (3 = keiner)
  for (int k = 0; k < 3; k++) {
    int ex = ox + 14 + k * 18 + bob;
    if (k == gone) {
      if (t % 800 < 250) circle(ex + 2, 6, 1 + (t % 800) / 60);
      continue;
    }
    drawSprite(SH_SPR_SMALL, 4, ex, 4, false);
  }
}

// Keks wackelt, ab und zu wird geklickt
void iconCookie(int ox) {
  uint32_t t = millis();
  int bob = (int)lroundf(sinf(t / 400.0f) * 2.0f);
  bool click = (t % 1200) < 120;
  ckDrawCookie(ox + 36, 18 + bob, click ? 11 : 13);
  if (t % 1200 < 600) {
    font(FONT_SMALL);
    txt(ox + 52, 8 - (int)((t % 1200) / 100), "+1");
  }
}

// Knopf wird gedrueckt, die Zahl im Knopf zaehlt hoch, Funken spritzen
void iconButton(int ox) {
  uint32_t t = millis();
  uint32_t age = t % 300;
  abDrawButton(ox, age < 120, (int)((t / 300) % 100));
  if (age < 250) {
    for (int k = -2; k <= 2; k++) {
      int x = ox + 36 + k * (int)age / 16;
      int y = 9 - (int)age / 30 + (int)(age * age / 8000);
      pixel(x, y);
    }
  }
}

// Figur laeuft hin und her, springt ueber die Luecke bis zum Portal
void iconBounce(int ox) {
  uint32_t t = millis();
  float ph = (t % 4000) / 4000.0f;
  float tri = ph < 0.5f ? ph * 2.0f : (1.0f - ph) * 2.0f;
  int px = 6 + (int)(tri * 52.0f);
  int dir = ph < 0.5f ? 1 : -1;
  hline(ox, 34, 30);
  hline(ox + 40, 34, 32);
  frame(ox + 66, 30, 4, 4);
  if (blink(200)) box(ox + 67, 31, 2, 2);
  int h = 0;
  if (px >= 20 && px <= 42) h = (int)(sinf((px - 20) / 22.0f * 3.1416f) * 12.0f);
  box(ox + px, 30 - h, 3, 4);
  color(0);
  pixel(ox + px + (dir > 0 ? 2 : 0), 31 - h);
  color(1);
}

// Schleim lädt auf (wird platt) und hüpft von Säule zu Säule
void iconSquishy(int ox) {
  uint32_t t = millis() % 2200;
  sqDrawPlat(ox + 4, 28, 22, -1);
  sqDrawPlat(ox + 44, 24, 24, -1);
  int cx = ox + 14, cy = 28, w = 8, h = 6;
  if (t < 800) {
    float c = t / 800.0f;
    w = 8 + (int)(3.0f * c);
    h = 6 - (int)(3.0f * c);
  } else if (t < 1500) {
    float f = (t - 800) / 700.0f;
    cx = ox + 14 + (int)(f * 40.0f);
    cy = (int)(28.0f - 4.0f * f - 4.0f * f * (1.0f - f) * 14.0f);
    w = 6;
    h = 8;
  } else {
    cx = ox + 54;
    cy = 24;
  }
  sqDrawBlob(cx, cy, w, h);
}

// Drei Walzen drehen und bleiben nacheinander auf der Sieben stehen
void iconSlots(int ox) {
  uint32_t t = millis() % 2800;
  for (int i = 0; i < 3; i++) {
    float pos = 8.0f;
    if (t < 1200UL + 400UL * i) pos = fmodf(t * 0.015f + i * 3.0f, 12.0f);
    smDrawReel(ox + 4 + i * 22, pos);
  }
  box(ox, 14, 2, 3);
  box(ox + 70, 14, 2, 3);
}

// Laeufer wechselt die Schiene, ein Zug faehrt auf der anderen vorbei
void iconSubway(int ox) {
  uint32_t t = millis();
  int lane = (t / 1300) % 2;
  uint32_t u = t % 1300;
  sbDrawRails(t * 0.04f);
  int tx = ox + 72 - (int)(u * 96UL / 1300UL);
  sbDrawTrain(tx, SB_FLOOR[1 - lane], 24);
  float e = fminf(1.0f, u / 150.0f);
  float fromY = SB_FLOOR[1 - lane];
  float y = fromY + (SB_FLOOR[lane] - fromY) * e;
  sbDrawRunner(ox + 14, (int)y, (t / 120) % 2);
}

// Huehnchen huepft von unten nach oben ueber die Strasse, ein Auto faehrt vorbei
void iconCrossy(int ox) {
  uint32_t t = millis();
  uint32_t c = t % 2400;
  for (int x = 0; x < W; x += 2) {
    pixel(ox + x, 13);
    pixel(ox + x, 22);
  }
  int carx = ox + (int)((t / 12) % 110) - 20;
  box(carx, 15, 14, 6);
  color(0);
  box(carx + 9, 16, 3, 3);
  color(1);
  int k = c < 400 ? 0 : (c < 850 ? 1 : (c < 1300 ? 2 : 3));
  int lift = 0;
  if (c >= 400 && c < 1300) {
    uint32_t ph = (c - 400) % 450;
    if (ph < 150) lift = (int)(sinf(ph / 150.0f * 3.1416f) * 3.0f);
  }
  int py = 31 - k * 8 - lift;
  int px = ox + 34;
  box(px, py - 5, 5, 5);
  pixel(px + 2, py - 6);
  pixel(px + 5, py - 3);
  color(0);
  pixel(px + 3, py - 3);
  color(1);
}

// Punkt laeuft auf dem Ring, ein Block fliegt durchs Bild
void iconCircle(int ox) {
  uint32_t t = millis();
  int cx = ox + 36, cy = 17, r = 13;
  circle(cx, cy, r);
  uint32_t s = t % 4800;
  float a = (s < 2400 ? s : 4800 - s) / 400.0f;
  disc(cx + (int)lroundf(cosf(a) * r), cy + (int)lroundf(sinf(a) * r), 2);
  box(ox + (int)((t % 1600) * 80UL / 1600UL) - 8, 6, 9, 4);
  box(ox + 52, (int)((t % 2000) * 44UL / 2000UL) - 9, 4, 9);
}

// Maennchen springt zwischen zwei Waenden hoch, an den Waenden sitzen Stacheln
void iconWall(int ox) {
  uint32_t t = millis();
  vline(ox + 25, 0, 36);
  vline(ox + 46, 0, 36);
  for (int y = 0; y < 36; y += 4) {
    pixel(ox + 19 + ((y / 4) & 1) * 3, y);
    pixel(ox + 48 + ((y / 4) & 1) * 3, y);
  }
  for (int i = 0; i < 8; i++) {
    int w = 3 - abs(2 * i - 7) * 3 / 8;
    if (w < 1) w = 1;
    hline(ox + 26, 4 + i, w);
    hline(ox + 46 - w, 22 + i, w);
  }
  int side = (t / 1000) % 2;
  float u = (t % 1000) / 1000.0f;
  float f = u < 0.3f ? u / 0.3f : 1.0f;
  float xa = 26, xb = 42;
  int x = (int)(side == 0 ? xa + (xb - xa) * f : xb - (xb - xa) * f);
  int y = 18 - (int)(8.0f * sinf(f * 1.5708f)) + (u > 0.3f ? (int)((u - 0.3f) * 8.0f) : 0);
  box(ox + x, y, 4, 4);
}

// Motorrad faehrt die Rampe hoch und springt ueber die Luecke
void iconRider(int ox) {
  uint32_t t = millis() % 2400;
  line(ox, 31, ox + 30, 31);
  line(ox + 30, 31, ox + 44, 24);
  line(ox + 62, 31, ox + 72, 31);
  vline(ox + 62, 31, 4);
  float f = t / 2400.0f;
  float x = 4.0f + f * 62.0f;
  float y = 31.0f;
  float ang = 0.0f;
  if (x >= 30.0f && x < 44.0f) {
    y = 31.0f - (x - 30.0f) * 0.5f;
    ang = 0.46f;
  } else if (x >= 44.0f && x < 62.0f) {
    float u = (x - 44.0f) / 18.0f;
    y = 24.0f - 7.0f * 4.0f * u * (1.0f - u) + 7.0f * u;
    ang = 0.46f - u * 0.5f;
  }
  rdDrawCar(ox + (int)x, (int)y, ang);
}

// Zwei Schlaeger, der Ball fliegt hin und her
void iconPong(int ox) {
  uint32_t t = millis();
  float f = (t % 2400) / 2400.0f;
  float tri = f < 0.5f ? f * 2.0f : (1.0f - f) * 2.0f;
  int bx = ox + 8 + (int)(tri * 54.0f);
  int by = 6 + (int)(fabsf(sinf(t / 450.0f)) * 22.0f);
  for (int y = 0; y < 36; y += 4) vline(ox + 36, y, 2);
  int ly = by - 4, ry = by - 5;
  if (ly < 1) ly = 1;
  if (ly > 24) ly = 24;
  if (ry < 1) ry = 1;
  if (ry > 24) ry = 24;
  box(ox + 3, ly, 2, 10);
  box(ox + 67, ry, 2, 10);
  box(bx, by, 2, 2);
}

// Gitter, X und O erscheinen nacheinander
void iconTtt(int ox) {
  static const uint8_t ORDER[8] = {4, 0, 2, 6, 8, 1, 7, 3};
  uint32_t t = millis();
  int k = (int)((t % 4000) / 450);
  vline(ox + 32, 3, 30);
  vline(ox + 42, 3, 30);
  hline(ox + 22, 13, 30);
  hline(ox + 22, 23, 30);
  for (int i = 0; i < k && i < 8; i++) {
    int cx = ox + 27 + (ORDER[i] % 3) * 10;
    int cy = 8 + (ORDER[i] / 3) * 10;
    if (i % 2 == 0) {
      line(cx - 2, cy - 2, cx + 2, cy + 2);
      line(cx - 2, cy + 2, cx + 2, cy - 2);
    } else {
      circle(cx, cy, 3);
    }
  }
}

// Galgen, das Maennchen entsteht, rechts das gesuchte Wort
void iconHangman(int ox) {
  int stage = (int)((millis() / 700) % 8);
  hline(ox + 6, 32, 16);
  vline(ox + 10, 4, 28);
  hline(ox + 10, 4, 10);
  vline(ox + 20, 4, 3);
  if (stage >= 1) circle(ox + 20, 10, 3);
  if (stage >= 2) vline(ox + 20, 13, 8);
  if (stage >= 3) line(ox + 20, 15, ox + 16, 19);
  if (stage >= 4) line(ox + 20, 15, ox + 24, 19);
  if (stage >= 5) line(ox + 20, 21, ox + 16, 27);
  if (stage >= 6) line(ox + 20, 21, ox + 24, 27);
  for (int i = 0; i < 4; i++) hline(ox + 34 + i * 9, 24, 6);
  font(FONT_MID);
  txt(ox + 36 + 9, 22, "A");
  if (blink(500)) txt(ox + 36 + 27, 22, "O");
}

// Steine, Ball und Schlaeger
void iconBreakout(int ox) {
  uint32_t t = millis();
  for (int r = 0; r < 3; r++) {
    for (int c = 0; c < 7; c++) {
      if (r == 0 && c == (int)((t / 600) % 7)) continue;
      box(ox + 5 + c * 9, 4 + r * 4, 8, 3);
    }
  }
  float f = (t % 1800) / 1800.0f;
  float tri = f < 0.5f ? f * 2.0f : (1.0f - f) * 2.0f;
  float g = (t % 1100) / 1100.0f;
  float tri2 = g < 0.5f ? g * 2.0f : (1.0f - g) * 2.0f;
  int bx = ox + 6 + (int)(tri * 58.0f);
  int by = 18 + (int)(tri2 * 12.0f);
  box(bx, by, 2, 2);
  box(ox + 5 + (int)(tri * 52.0f), 33, 14, 2);
}

// Scheibe mit wanderndem Fadenkreuz
void iconDart(int ox) {
  uint32_t t = millis();
  for (int i = 0; i < 4; i++) circle(ox + 36, 17, 16 - i * 5);
  disc(ox + 36, 17, 1);
  vline(ox + 36 + (int)(sinf(t / 600.0f) * 22.0f), 0, 35);
  hline(ox + 8, 17 + (int)(sinf(t / 450.0f) * 15.0f), 56);
}

// Tisch mit Bumpern, Kugel und Flippern
void iconPinball(int ox) {
  uint32_t t = millis();
  frame(ox + 22, 0, 28, 36);
  circle(ox + 30, 10, 3);
  circle(ox + 42, 10, 3);
  circle(ox + 36, 19, 3);
  disc(ox + 36 + (int)(sinf(t / 500.0f) * 9.0f), 12 + (int)(fabsf(sinf(t / 280.0f)) * 12.0f), 2);
  bool up = (t / 450) % 2;
  line(ox + 27, 30, ox + 34, up ? 28 : 33);
  line(ox + 45, 30, ox + 38, up ? 28 : 33);
}

// Aufgaben werden nacheinander abgehakt
void iconTodo(int ox) {
  int k = (int)((millis() / 700) % 5);
  for (int r = 0; r < 3; r++) {
    int y = 6 + r * 10;
    frame(ox + 12, y, 7, 7);
    if (k > r) {
      line(ox + 13, y + 3, ox + 15, y + 5);
      line(ox + 15, y + 5, ox + 18, y + 1);
    }
    hline(ox + 24, y + 3, 24 + r * 6);
  }
}

// Morsezeichen erscheinen nacheinander (SOS)
void iconMorse(int ox) {
  static const char SOS[] = "...---...";
  char tmp[12];
  int k = (int)((millis() / 250) % 11);
  if (k > 9) k = 9;
  strncpy(tmp, SOS, k);
  tmp[k] = 0;
  moDrawCode(ox + 6, 12, tmp, true);
  font(FONT_BIG);
  if (k >= 9 && blink(300)) txtC(30, "SOS");
}

// Zahnrad dreht sich (auch für das Hauptmenü)
void iconSettings(int ox) {
  // Zahnrad: Körper (Radius 9) mit 8 anliegenden Zähnen (bis Radius 13), Loch in der Mitte, dreht sich langsam
  int cx = ox + 36, cy = 17;
  float rot = millis() / 2500.0f;
  const float TOOTH = 8.0f;                      // Anzahl Zähne
  for (int dy = -13; dy <= 13; dy++) {
    for (int dx = -13; dx <= 13; dx++) {
      float r2 = (float)(dx * dx + dy * dy);
      if (r2 > 13.5f * 13.5f || r2 <= 3.5f * 3.5f) continue;   // außen und Loch
      bool on = r2 <= 9.5f * 9.5f;
      if (!on) {
        float ang = atan2f((float)dy, (float)dx) + rot;
        float f = ang * TOOTH / 6.2832f;
        f -= floorf(f);
        on = f < 0.5f;                           // Zahn: halbe Teilung breit
      }
      if (on) pixel(cx + dx, cy + dy);
    }
  }
}

// Seiten-Punkte ganz unten am Rand. active = Nummer der aktiven Seite
void drawPageDots(int count, int active) {
  int x0 = (W - (count * 5 - 2)) / 2;
  for (int i = 0; i < count; i++) {
    if (i == active) box(x0 + i * 5, 37, 3, 3);
    else pixel(x0 + i * 5 + 1, 38);
  }
}

// =====================================================================
// SPIELE-LISTE
// Neue Spiele einfach hier eintragen.
// =====================================================================

int bestFlappyNum() { return bestFlappy; }
int bestDinoNum() { return bestDino; }

// Cube Dash: bester Fortschritt in %
int bestDashNum() { return gdBestAll(); }

// Rope Swing: Anzahl geschaffter Level
int bestHookNum() {
  int c = 0;
  for (int i = 0; i < 3; i++) if (bestHookT[i] > 0) c++;
  return c;
}

int bestCanaNum() { return bestCana; }
int bestStackNum() { return bestStack; }
int bestGsNum() { return bestGs; }
int bestFishNum() { return bestFish[fiMode]; }
int bestSnakeNum() { return bestSnake; }
int bestShootNum() { return bestShoot; }
int bestButtonNum() { return bestButton; }
int bestBounceNum() { return bestBounce; }
int bestSquishyNum() { return bestSquishy; }
int bestSlotsNum() { return bestSlots; }
int bestSubwayNum() { return bestSubway; }
int bestCrossyNum() { return bestCrossy; }
int bestCircleNum() { return bestCircle; }
int bestWallNum() { return bestWall; }
int bestRiderNum() { return bestRider; }
int bestPongNum() { return bestPong; }
int bestTttNum() { return bestTtt; }
int bestHangNum() { return bestHang; }
int bestBreakNum() { return bestBreak; }
int bestDartNum() { return bestDart; }
int bestPinballNum() { return bestPinball; }
int bestTodoNum() { return 0; }
int bestCookieNum() { return ckCookies > 2000000000UL ? 2000000000 : (int)ckCookies; }

const GameDef GAMES[] = {
  {"FLAP",     "",       false, iconFlappy, fbStart, fbUpdate, fbDraw, bestFlappyNum},
  {"DINO",     "RUNNER", false, iconDino,   dnStart, dnUpdate, dnDraw, bestDinoNum},
  {"CUBE", "DASH",     false, iconDash,   gdStart, gdUpdate, gdDraw, bestDashNum},
  {"ROPE",     "SWING",  false, iconHook,   hkStart, hkUpdate, hkDraw, bestHookNum},
  {"ROOFTOP",  "RUN",      false, iconCana,   cbStart, cbUpdate, cbDraw, bestCanaNum},
  {"STACK",    "",       true,  iconStack,  stStart, stUpdate, stDraw, bestStackNum},
  {"G-SWITCH", "",       false, iconGs,     gsStart, gsUpdate, gsDraw, bestGsNum},
  {"FISHING",  "",       true,  iconFish,   fiStart, fiUpdate, fiDraw, bestFishNum},
  {"SNAKE",    "",       false, iconSnake,  snStart, snUpdate, snDraw, bestSnakeNum},
  {"SPACE",    "SHOOTER", false, iconShooter, shStart, shUpdate, shDraw, bestShootNum},
  {"COOKIE",   "",        false, iconCookie, ckStart, ckUpdate, ckDraw, bestCookieNum},
  {"ADDICTIVE", "BUTTON", false, iconButton, abStart, abUpdate, abDraw, bestButtonNum},
  {"ONE BUTTON", "BOUNCE", false, iconBounce, bnStart, bnUpdate, bnDraw, bestBounceNum},
  {"SQUISHY",  "JUMP",    false, iconSquishy, sqStart, sqUpdate, sqDraw, bestSquishyNum},
  {"SLOT",     "MACHINE", false, iconSlots,   smStart, smUpdate, smDraw, bestSlotsNum},
  {"TRAIN",    "RUN",     false, iconSubway,  sbStart, sbUpdate, sbDraw, bestSubwayNum},
  {"CHICKEN",  "HOP",     false, iconCrossy,  crStart, crUpdate, crDraw, bestCrossyNum},
  {"CIRCLE",   "RUNNER",  false, iconCircle,  ciStart, ciUpdate, ciDraw, bestCircleNum},
  {"WALL",     "JUMP",    true,  iconWall,    wkStart, wkUpdate, wkDraw, bestWallNum},
  {"STUNT",    "CAR",     false, iconRider,   rdStart, rdUpdate, rdDraw, bestRiderNum},
  {"PONG",     "VS BOT",  false, iconPong,    pgStart, pgUpdate, pgDraw, bestPongNum},
  {"TIC TAC",  "TOE",     false, iconTtt,     ttStart, ttUpdate, ttDraw, bestTttNum},
  {"HANGMAN",  "",        false, iconHangman, hmStart, hmUpdate, hmDraw, bestHangNum},
  {"BREAKOUT", "",        false, iconBreakout, brStart, brUpdate, brDraw, bestBreakNum},
  {"DART",     "",        false, iconDart,    dtStart, dtUpdate, dtDraw, bestDartNum},
  {"PINBALL",  "",        true,  iconPinball, pbStart, pbUpdate, pbDraw, bestPinballNum},
  {"TO-DO",    "LIST",    false, iconTodo,    tdStart, tdUpdate, tdDraw, bestTodoNum},
};
const int GAME_COUNT = sizeof(GAMES) / sizeof(GAMES[0]);
// Seiten: erst alle Spiele, dann Zufallsspiel, zuletzt die Arcade-Einstellungen
const int PAGE_RANDOM = GAME_COUNT;
const int PAGE_SET = GAME_COUNT + 1;
const int PAGES = GAME_COUNT + 2;
const uint32_t ALL_GAMES = (1UL << GAME_COUNT) - 1;

int menuIndex = 0;
int curGame = 0;
float menuSlide = 0;

// Seite sichtbar? (Einstellungs-Seite immer)
bool pageOn(int i) {
  if (i == PAGE_RANDOM) return !randomOff;
  return i >= GAME_COUNT || !(gameOff & (1UL << i));
}

int nextPage(int i) {
  for (int k = 1; k <= PAGES; k++) {
    int j = (i + k) % PAGES;
    if (pageOn(j)) return j;
  }
  return PAGE_SET;
}

int visibleGames() {
  int c = 0;
  for (int i = 0; i < GAME_COUNT; i++) if (pageOn(i)) c++;
  return c;
}

// =====================================================================
// ARCADE-MENÜ
// Tippen = nächstes Spiel, Halten = starten.
// Vorletzte Seite = Zufallsspiel, letzte Seite = SETTINGS.
// =====================================================================

void startGame(int g) {
  curGame = g;
  prefs.putInt("last", g);
  setOrientation(GAMES[g].portrait);
  mode = MODE_GAME;
  blockButton(0);
  screenFlash(60);
  GAMES[g].start();
}

void arcadeOpen() {
  menuIndex = clampi(prefs.getInt("last", 0), 0, PAGES - 1);
  if (!pageOn(menuIndex)) menuIndex = nextPage(menuIndex);
  menuSlide = 1.0f;
  mode = MODE_MENU;
}

// End-Bildschirm (verloren oder Level geschafft): Halten = zurück zur
// Spiel-Auswahl. Tippen = wie bisher weiter, aber erst beim Loslassen,
// damit ein langer Druck nicht schon neu startet.
// Zurück zur Spiel-Auswahl (auf das gerade gespielte Spiel)
void gameExit() {
  blockButton(0);
  setOrientation(false);
  arcadeOpen();
}

void gameUpdate(float dt) {
  if (phase == PH_OVER || phase == PH_WIN) {
    if (btn.longPress) {
      gameExit();
      return;
    }
    btn.pressed = btn.tap;
  }
  GAMES[curGame].update(dt);
}
void gameDraw() { GAMES[curGame].draw(); }

// Nach dem Aufwachen beginnt ein angefangenes Spiel von vorn
void gameWake() {
  if (phase == PH_PLAY || phase == PH_DEAD) GAMES[curGame].start();
}

void menuUpdate(float dt) {
  if (menuSlide > 0) menuSlide = fmaxf(0.0f, menuSlide - dt * 7.0f);
  if (btn.tap) {
    menuIndex = nextPage(menuIndex);
    menuSlide = 1.0f;
  }
  if (btn.longPress) {
    if (menuIndex < GAME_COUNT) startGame(menuIndex);
    else if (menuIndex == PAGE_RANDOM) randomOpen();
    else settingsOpenPage(SP_ARCADE);
  }
}

void menuDraw() {
  char buf[12];
  display.clearBuffer();
  // Neue Seite wischt von rechts herein
  int ox = (int)(menuSlide * W);

  if (menuIndex < GAME_COUNT) {
    GAMES[menuIndex].icon(ox);
    // Rekord oben links, nur als Zahl
    int best = GAMES[menuIndex].best();
    if (best > 0) {
      font(FONT_SMALL);
      snprintf(buf, sizeof(buf), "%d", best);
      color(0);
      box(ox, 0, textWidth(buf) + 1, 7);
      color(1);
      txt(ox, 5, buf);
    }
  } else if (menuIndex == PAGE_RANDOM) {
    iconRandom(ox);
  } else {
    iconSettings(ox);
  }

  // Punkte nur für sichtbare Seiten
  int active = 0, p = 0;
  for (int i = 0; i < PAGES; i++) {
    if (!pageOn(i)) continue;
    if (i == menuIndex) active = p;
    p++;
  }
  color(0);
  box(0, 36, W, 4);
  color(1);
  drawPageDots(p, active);

  if (held() && holdMs() > 60) drawHoldBar(LONG_PRESS_MS);
  present();
}

// =====================================================================
// SPIELE EIN-/AUSBLENDEN (Unterseite der Arcade-Einstellungen)
// Tippen = nächstes Spiel, Halten = an/aus
// Einträge: alle Spiele, dann RANDOM (PAGE_RANDOM), dann BACK (PAGE_SET)
// =====================================================================

int gameSel = 0;

// Gibt false zurück, wenn die Liste verlassen wurde
bool gameListUpdate() {
  if (btn.tap) gameSel = (gameSel + 1) % PAGES;
  if (!btn.longPress) return true;
  if (gameSel == PAGE_SET) {
    blockButton(0);
    return false;
  }
  if (gameSel == PAGE_RANDOM) {
    randomOff = !randomOff;
    prefs.putInt("rndOff", randomOff ? 1 : 0);
    return true;
  }
  uint32_t bit = 1UL << gameSel;
  if (!(gameOff & bit) && visibleGames() <= 1) {
    settingsMessage("MIN 1 GAME");
    return true;
  }
  gameOff ^= bit;
  prefs.putUInt("goff", gameOff);
  return true;
}

void gameListDraw() {
  char buf[16];
  font(FONT_BIG);
  snprintf(buf, sizeof(buf), tr("GAMES %d/%d"), visibleGames(), GAME_COUNT);
  txtC(9, buf);
  hline(0, 11, W);

  font(FONT_MID);
  int first = gameSel > 2 ? gameSel - 2 : 0;
  for (int r = 0; r < 3; r++) {
    int i = first + r;
    if (i >= PAGES) break;
    int y = 20 + r * 8;
    if (i == gameSel) txt(1, y, ">");
    if (i == PAGE_SET) {
      txt(8, y, "BACK");
      continue;
    }
    txt(8, y, i == PAGE_RANDOM ? "RANDOM" : GAMES[i].name1);
    frame(64, y - 6, 6, 6);
    if (pageOn(i)) box(66, y - 4, 2, 2);
  }
}

// =====================================================================
// ZUFALLSSPIEL
// Wie die Map-Auswahl bei Stumble Guys: Die Spiele rauschen schnell
// vorbei, werden immer langsamer und bleiben auf einem stehen.
// Es kommen nur Spiele vor, die in den Arcade-Settings an sind.
// =====================================================================

// Vorschau: ein Würfel hüpft und rollt, dann bleibt er liegen
void iconRandom(int ox) {
  static const uint16_t PIPS[6] = {0x010, 0x101, 0x111, 0x145, 0x155, 0x16D};
  uint32_t now = millis();
  uint32_t t = now % 2000;
  bool rolling = t < 1200;
  int face = rolling ? (now / 90) % 6 : ((now / 2000) * 7 + 3) % 6;
  int lift = 0;
  if (rolling) {
    float f = t / 1200.0f;
    lift = (int)(fabsf(sinf(f * 9.42f)) * 8.0f * (1.0f - f));
  }
  int cx = ox + 36, cy = 20 - lift;
  hline(ox + 22, 33, 29);
  frame(cx - 10, cy - 10, 21, 21);
  color(0);
  pixel(cx - 10, cy - 10); pixel(cx + 10, cy - 10);
  pixel(cx - 10, cy + 10); pixel(cx + 10, cy + 10);
  color(1);
  pixel(cx - 9, cy - 9); pixel(cx + 9, cy - 9);
  pixel(cx - 9, cy + 9); pixel(cx + 9, cy + 9);
  for (int b = 0; b < 9; b++) {
    if (PIPS[face] & (1 << b)) box(cx + (b % 3 - 1) * 6 - 1, cy + (b / 3 - 1) * 6 - 1, 3, 3);
  }
  font(FONT_BIG);
  bool side = (now / 400) % 2;
  txt(ox + (side ? 6 : 8), 22, "?");
  txt(ox + (side ? 62 : 60), 18, "?");
}

int rndList[32];          // Nummern der erlaubten Spiele
int rndN = 0;
int rndPos = 0;           // aktuelle Stelle in rndList
int rndPrev = -1;         // vorherige Stelle (wird gerade rausgeschoben)
int rndStep = 0;
int rndSteps = 0;
uint32_t rndAt = 0;       // Zeitpunkt des letzten Wechsels
uint32_t rndIv = 0;       // Wartezeit bis zum nächsten Wechsel (ms)
bool rndLanded = false;
uint32_t rndLandAt = 0;

// Erst ganz schnell, am Ende immer langsamer
uint32_t rndInterval(int k) {
  float f = (float)k / rndSteps;
  return 45 + (uint32_t)(380.0f * f * f * f);
}

uint32_t rndSlideMs() {
  uint32_t s = rndIv * 7 / 10;
  return s > 180 ? 180 : s;
}

void randomOpen() {
  rndN = 0;
  for (int i = 0; i < GAME_COUNT; i++) {
    if (pageOn(i)) rndList[rndN++] = i;
  }
  if (rndN == 0) return;
  if (rndN == 1) {
    startGame(rndList[0]);
    return;
  }
  rndPos = random(0, rndN);
  rndPrev = -1;
  rndStep = 0;
  rndSteps = 18 + random(0, rndN);    // zufälliger Start + zufällige Länge = fair
  rndIv = rndInterval(0);
  rndAt = millis();
  rndLanded = false;
  mode = MODE_RANDOM;
  blockButton(0);
}

void randomUpdate(float dt) {
  (void)dt;
  uint32_t now = millis();
  if (rndStep < rndSteps) {
    if (now - rndAt >= rndIv) {
      rndPrev = rndPos;
      rndPos = (rndPos + 1) % rndN;
      rndStep++;
      rndAt = now;
      rndIv = rndInterval(rndStep);
    }
  } else if (!rndLanded) {
    if (now - rndAt >= rndSlideMs()) {
      rndLanded = true;
      rndLandAt = now;
      screenFlash(80);
    }
  } else if (now - rndLandAt > 1400) {
    startGame(rndList[rndPos]);
  }
}

void randomDraw() {
  char buf[24];
  display.clearBuffer();

  // Neues Spiel schiebt sich von rechts herein, das alte nach links hinaus
  uint32_t slide = rndSlideMs();
  float f = slide > 0 ? smooth01((millis() - rndAt) / (float)slide) : 1.0f;
  int ox = (int)((1.0f - f) * W);
  if (rndPrev >= 0 && ox > 0) GAMES[rndList[rndPrev]].icon(ox - W);
  GAMES[rndList[rndPos]].icon(ox);

  // Zeiger oben in der Mitte
  color(0);
  box(30, 0, 13, 6);
  color(1);
  for (int r = 0; r < 5; r++) hline(32 + r, r, 9 - 2 * r);

  // Name unten, am Ende blinkend und mit Rahmen
  const GameDef& g = GAMES[rndList[rndPos]];
  if (g.name2[0]) snprintf(buf, sizeof(buf), "%s %s", g.name1, g.name2);
  else snprintf(buf, sizeof(buf), "%s", g.name1);
  font(FONT_SMALL);
  color(0);
  box(0, 33, W, 7);
  color(1);
  hline(0, 33, W);
  if (f >= 1.0f || ox < W / 2) txtC(39, buf);
  if (rndLanded && blink(150)) {
    color(2);                 // XOR: Balken umdrehen
    box(0, 34, W, 6);
    color(1);
  }
  if (rndLanded) frame(0, 0, W, 34);
  present();
}
