// =====================================================================
// FLAP (Flug-Spiel)
// Tippen = Flügelschlag
// =====================================================================

const int   FB_X        = 16;
const int   FB_PIPE_W   = 8;
const int   FB_SPACING  = 42;
const float FB_GRAVITY  = 125.0f;
const float FB_FLAP     = -37.0f;
const float FB_MAX_FALL = 60.0f;

FbPipe fbPipes[3];
float fbY = 16, fbV = 0, fbSpeed = 18, fbScroll = 0;
int fbScore = 0;
int fbLastGap = 18;
bool fbNewBest = false;

// Die Lücke wird mit der Zeit enger (18 -> 13 Pixel)
int fbGapHeight() {
  int g = 18 - fbScore / 6;
  return g < 13 ? 13 : g;
}

// Neue Röhre: Lücke springt höchstens 9 Pixel weit (fair)
void fbNewPipe(int i, float x) {
  int gh = fbGapHeight();
  int y = fbLastGap + (int)random(-9, 10);
  y = clampi(y, 4 + gh / 2, GROUND - 5 - gh / 2);
  fbLastGap = y;
  fbPipes[i].x = x;
  fbPipes[i].gapY = y;
  fbPipes[i].gapH = gh;
  fbPipes[i].scored = false;
}

void fbStart() {
  fbY = 16;
  fbV = 0;
  fbSpeed = 18;
  fbScroll = 0;
  fbScore = 0;
  fbLastGap = 18;
  fbNewBest = false;
  for (int i = 0; i < 3; i++) fbNewPipe(i, W + 24 + i * FB_SPACING);
  setPhase(PH_READY);
}

bool fbHit() {
  int by = (int)fbY;
  if (by + 5 >= GROUND) return true;
  for (int i = 0; i < 3; i++) {
    int px = (int)fbPipes[i].x;
    int top = fbPipes[i].gapY - fbPipes[i].gapH / 2;
    int bot = top + fbPipes[i].gapH;
    // Körper des Vogels: 6 x 4 Pixel (Flügel und Schnabel zählen nicht)
    if (rectHit(FB_X, by + 1, 6, 4, px, 0, FB_PIPE_W, top - 3)) return true;
    if (rectHit(FB_X, by + 1, 6, 4, px - 1, top - 3, FB_PIPE_W + 2, 3)) return true;
    if (rectHit(FB_X, by + 1, 6, 4, px - 1, bot, FB_PIPE_W + 2, 3)) return true;
    if (rectHit(FB_X, by + 1, 6, 4, px, bot + 3, FB_PIPE_W, GROUND - bot - 3)) return true;
  }
  return false;
}

void fbUpdate(float dt) {
  if (phase == PH_READY) {
    fbY = 16 + sinf(millis() / 160.0f) * 2.0f;
    fbScroll += fbSpeed * dt;
    if (btn.pressed) {
      setPhase(PH_PLAY);
      fbV = FB_FLAP;
    }
    return;
  }

  if (phase == PH_DEAD) {
    // Vogel fällt noch zu Boden
    fbV = fminf(fbV + FB_GRAVITY * dt, FB_MAX_FALL);
    fbY = fminf(fbY + fbV * dt, (float)(GROUND - 5));
    if (phaseMs() > 800) setPhase(PH_OVER);
    return;
  }

  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      fbStart();
    }
    return;
  }

  // PH_PLAY
  if (btn.pressed) fbV = FB_FLAP;
  fbV = fminf(fbV + FB_GRAVITY * dt, FB_MAX_FALL);
  fbY += fbV * dt;
  if (fbY < 0) {
    fbY = 0;
    if (fbV < 0) fbV = 0;
  }
  fbScroll += fbSpeed * dt;

  for (int i = 0; i < 3; i++) {
    fbPipes[i].x -= fbSpeed * dt;
    if (!fbPipes[i].scored && fbPipes[i].x + FB_PIPE_W < FB_X) {
      fbPipes[i].scored = true;
      fbScore++;
      fbSpeed = fminf(18.0f + fbScore * 0.4f, 28.0f);
    }
  }

  for (int i = 0; i < 3; i++) {
    if (fbPipes[i].x < -FB_PIPE_W - 2) {
      float farX = fbPipes[0].x;
      for (int k = 1; k < 3; k++) {
        if (fbPipes[k].x > farX) farX = fbPipes[k].x;
      }
      fbNewPipe(i, farX + FB_SPACING);
    }
  }

  if (fbHit()) {
    fbNewBest = fbScore > bestFlappy;
    if (fbNewBest) {
      bestFlappy = fbScore;
      prefs.putInt("flappy", bestFlappy);
    }
    screenFlash(120);
    blockButton(1000);
    setPhase(PH_DEAD);
  }
}

void fbDrawPipe(int i) {
  int px = (int)fbPipes[i].x;
  if (px > W + 2 || px < -FB_PIPE_W - 2) return;
  int top = fbPipes[i].gapY - fbPipes[i].gapH / 2;
  int bot = top + fbPipes[i].gapH;
  // obere Röhre mit Kappe
  frame(px, -1, FB_PIPE_W, top - 2);
  vline(px + 2, 0, top - 3);
  box(px - 1, top - 3, FB_PIPE_W + 2, 3);
  // untere Röhre mit Kappe
  box(px - 1, bot, FB_PIPE_W + 2, 3);
  frame(px, bot + 3, FB_PIPE_W, GROUND - bot - 2);
  vline(px + 2, bot + 3, GROUND - bot - 3);
}

void fbDrawBird(int x, int y) {
  box(x, y + 1, 6, 4);
  hline(x + 1, y, 4);
  color(0);
  pixel(x + 4, y + 1);
  color(1);
  pixel(x + 6, y + 2);
  pixel(x + 6, y + 3);
  pixel(x + 7, y + 3);
  bool wingUp = (phase == PH_READY) ? blink(150) : fbV < 0;
  if (wingUp) line(x + 1, y + 1, x - 1, y - 1);
  else line(x + 1, y + 4, x - 1, y + 6);
}

void fbDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("SCORE %d"), fbScore);
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestFlappy);
    int medal = fbScore >= 30 ? 3 : (fbScore >= 20 ? 2 : (fbScore >= 10 ? 1 : 0));
    drawOverScreen("GAME OVER", buf, b2, fbNewBest, medal);
    return;
  }

  display.clearBuffer();
  for (int i = 0; i < 3; i++) fbDrawPipe(i);
  fbDrawBird(FB_X, (int)fbY);
  drawGround(fbScroll);

  if (phase == PH_READY) {
    font(FONT_SMALL);
    snprintf(buf, sizeof(buf), tr("BEST %d"), bestFlappy);
    txtC(7, buf);
    if (blink(400)) txtC(31, "TAP = FLAP");
  } else {
    font(FONT_MID);
    snprintf(buf, sizeof(buf), "%d", fbScore);
    txtBoxC(8, buf);
  }
  present();
}
