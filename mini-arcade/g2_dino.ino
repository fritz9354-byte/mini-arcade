// =====================================================================
// DINO RUNNER
// Tippen = Sprung, Halten = höherer Sprung
// =====================================================================

const int   DN_X            = 8;
const int   DN_STAND_Y      = GROUND - 10;
const float DN_GRAVITY      = 220.0f;
const float DN_HOLD_GRAVITY = 77.0f;    // weniger Schwerkraft, solange man hält
const float DN_HOLD_TIME    = 0.15f;
const float DN_JUMP         = -62.0f;
const float DN_BUFFER       = 0.12f;    // Druck kurz vor der Landung zählt
const int   DN_MAX_OBS      = 4;

DnObstacle dnObs[DN_MAX_OBS];
float dnY = DN_STAND_Y, dnV = 0, dnSpeed = 42, dnScore = 0, dnScroll = 0;
float dnJumpTime = 0, dnBuffer = 0, dnUntilSpawn = 0;
float dnCloudX[2] = {20, 58};
int dnCloudY[2] = {8, 14};
bool dnAir = false, dnNight = false, dnNewBest = false;

void dnObsRect(int i, int& x, int& y, int& w, int& h) {
  x = (int)dnObs[i].x;
  switch (dnObs[i].type) {
    case DN_SMALL:    w = 5;  h = 6;  y = GROUND - 6;  break;
    case DN_BIG:      w = 5;  h = 10; y = GROUND - 10; break;
    case DN_DOUBLE:   w = 11; h = 7;  y = GROUND - 7;  break;
    case DN_BIRD_LOW: w = 7;  h = 5;  y = GROUND - 9;  break;
    default:          w = 7;  h = 5;  y = GROUND - 20; break;
  }
}

void dnSpawn() {
  for (int i = 0; i < DN_MAX_OBS; i++) {
    if (dnObs[i].active) continue;
    int r = (int)random(100);
    uint8_t t;
    if (dnScore > 150 && r < 22) t = random(2) ? DN_BIRD_LOW : DN_BIRD_HIGH;
    else if (r < 55) t = DN_SMALL;
    else if (r < 80) t = DN_BIG;
    else t = DN_DOUBLE;
    dnObs[i].x = W + 4;
    dnObs[i].type = t;
    dnObs[i].active = true;
    return;
  }
}

void dnStart() {
  dnY = DN_STAND_Y;
  dnV = 0;
  dnAir = false;
  dnSpeed = 42;
  dnScore = 0;
  dnScroll = 0;
  dnJumpTime = 0;
  dnBuffer = 0;
  dnUntilSpawn = 40;
  dnNight = false;
  dnNewBest = false;
  for (int i = 0; i < DN_MAX_OBS; i++) dnObs[i].active = false;
  setPhase(PH_READY);
}

void dnJump() {
  dnV = DN_JUMP;
  dnAir = true;
  dnJumpTime = 0;
  dnBuffer = 0;
}

bool dnHit() {
  int top = (int)dnY;
  for (int i = 0; i < DN_MAX_OBS; i++) {
    if (!dnObs[i].active) continue;
    int x, y, w, h;
    dnObsRect(i, x, y, w, h);
    // Kopf und Körper getrennt prüfen (fairer als ein großes Rechteck)
    if (rectHit(DN_X + 3, top, 5, 4, x + 1, y, w - 2, h)) return true;
    if (rectHit(DN_X + 1, top + 4, 5, 6, x + 1, y, w - 2, h)) return true;
  }
  return false;
}

void dnUpdate(float dt) {
  if (phase == PH_READY) {
    if (btn.pressed) {
      setPhase(PH_PLAY);
      dnJump();
    }
    return;
  }
  if (phase == PH_DEAD) {
    if (phaseMs() > 700) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      dnStart();
    }
    return;
  }

  // PH_PLAY
  if (btn.pressed) {
    if (dnAir) dnBuffer = DN_BUFFER;
    else dnJump();
  }
  if (dnBuffer > 0) dnBuffer -= dt;

  if (dnAir) {
    dnJumpTime += dt;
    bool boost = held() && dnV < 0 && dnJumpTime < DN_HOLD_TIME;
    dnV += (boost ? DN_HOLD_GRAVITY : DN_GRAVITY) * dt;
    dnY += dnV * dt;
    if (dnY >= DN_STAND_Y) {
      dnY = DN_STAND_Y;
      dnV = 0;
      dnAir = false;
      if (dnBuffer > 0) dnJump();
    }
  }

  dnSpeed = fminf(42.0f + dnScore * 0.05f, 75.0f);
  float move = dnSpeed * dt;
  dnScroll += move;
  dnScore += move * 0.25f;

  for (int i = 0; i < 2; i++) {
    dnCloudX[i] -= move * 0.2f;
    if (dnCloudX[i] < -12) {
      dnCloudX[i] = W + (float)random(5, 30);
      dnCloudY[i] = (int)random(4, 16);
    }
  }

  for (int i = 0; i < DN_MAX_OBS; i++) {
    if (!dnObs[i].active) continue;
    dnObs[i].x -= move;
    if (dnObs[i].x < -14) dnObs[i].active = false;
  }

  dnUntilSpawn -= move;
  if (dnUntilSpawn <= 0) {
    dnSpawn();
    dnUntilSpawn = dnSpeed * (0.85f + random(0, 70) / 100.0f) + 14;
  }

  // Tag/Nacht-Wechsel alle 300 Punkte
  bool night = ((int)dnScore / 300) % 2 == 1;
  if (night != dnNight) {
    dnNight = night;
    screenFlash(60);
  }

  if (dnHit()) {
    int s = (int)dnScore;
    dnNewBest = s > bestDino;
    if (dnNewBest) {
      bestDino = s;
      prefs.putInt("dino2", bestDino);
    }
    screenFlash(150);
    blockButton(1000);
    setPhase(PH_DEAD);
  }
}

void dnDrawDino(int x, int y, bool dead) {
  box(x + 3, y, 5, 4);          // Kopf
  box(x + 1, y + 3, 5, 5);      // Körper
  pixel(x, y + 4);              // Schwanz
  pixel(x, y + 5);
  pixel(x + 6, y + 5);          // Arm
  color(0);
  pixel(x + 5, y + 1);          // Auge
  if (dead) {
    pixel(x + 6, y + 1);
    pixel(x + 7, y + 3);
  }
  color(1);
  if (dnAir || dead) {
    vline(x + 2, y + 8, 2);
    vline(x + 4, y + 8, 2);
  } else if (((int)(dnScroll / 3)) % 2 == 0) {
    vline(x + 2, y + 8, 2);
    pixel(x + 4, y + 8);
  } else {
    pixel(x + 2, y + 8);
    vline(x + 4, y + 8, 2);
  }
}

void dnDrawCactus(int x, int h) {
  int top = GROUND - h;
  box(x + 1, top, 3, h);
  color(0);
  pixel(x + 1, top);
  pixel(x + 3, top);
  color(1);
  vline(x, top + 2, h / 2 - 1);
  vline(x + 4, top + 1, h / 2 - 1);
}

void dnDrawBird(int x, int y) {
  hline(x + 1, y + 2, 6);
  hline(x + 2, y + 3, 4);
  pixel(x, y + 2);
  pixel(x + 1, y + 1);
  if ((millis() / 160) % 2) line(x + 3, y + 2, x + 5, y);
  else line(x + 3, y + 3, x + 5, y + 4);
}

void dnDrawCloud(int x, int y) {
  hline(x + 3, y, 4);
  pixel(x + 2, y + 1);
  pixel(x + 7, y + 1);
  hline(x, y + 2, 10);
}

void dnDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("SCORE %d"), (int)dnScore);
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestDino);
    drawOverScreen("GAME OVER", buf, b2, dnNewBest, 0);
    return;
  }

  display.clearBuffer();
  for (int i = 0; i < 2; i++) dnDrawCloud((int)dnCloudX[i], dnCloudY[i]);
  drawGround(dnScroll);

  for (int i = 0; i < DN_MAX_OBS; i++) {
    if (!dnObs[i].active) continue;
    int x, y, w, h;
    dnObsRect(i, x, y, w, h);
    if (dnObs[i].type == DN_DOUBLE) {
      dnDrawCactus(x, 7);
      dnDrawCactus(x + 6, 7);
    } else if (dnObs[i].type == DN_BIRD_LOW || dnObs[i].type == DN_BIRD_HIGH) {
      dnDrawBird(x, y);
    } else {
      dnDrawCactus(x, h);
    }
  }

  dnDrawDino(DN_X, (int)dnY, phase == PH_DEAD);

  font(FONT_SMALL);
  snprintf(buf, sizeof(buf), "%05d", (int)dnScore);
  txt(W - textWidth(buf) - 1, 6, buf);
  snprintf(buf, sizeof(buf), "HI %05d", bestDino);
  txt(1, 6, buf);
  if (phase == PH_READY && blink(500)) {
    txtC(16, "TAP = JUMP");
    txtC(23, "HOLD = HIGH");
  }

  if (dnNight) invertScreen();
  present();
}
