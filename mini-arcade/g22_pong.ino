// =====================================================================
// PONG GEGEN BOT
// Knopf halten = dein Schläger (links) fährt nach oben, loslassen = nach unten.
// Der Bot (rechts) macht absichtlich Fehler und ist nicht ganz so schnell.
// Wer zuerst 7 Punkte hat, gewinnt. Rekord = Anzahl gewonnener Spiele.
// =====================================================================

const int   PG_WIN = 7;
const float PG_PH = 10.0f;            // Schlägerhöhe
const float PG_SPEED = 48.0f;         // Tempo deines Schlägers (px/s)
const float PG_SERVE = 52.0f;         // Ball-Tempo beim Aufschlag
const float PG_MAXV = 96.0f;

float pgY = 15, pgBotY = 15;          // obere Kante der Schläger
float pgBX = 36, pgBY = 20, pgVX = 0, pgVY = 0;
float pgSpeed = PG_SERVE, pgErr = 0, pgServeT = 0;
int pgP = 0, pgB = 0;
bool pgWon = false, pgNewBest = false;

void pgServe(int dir) {
  pgBX = 36;
  pgBY = 19;
  pgSpeed = PG_SERVE;
  float a = ((int)random(0, 81) - 40) / 100.0f;
  pgVX = dir * pgSpeed * cosf(a);
  pgVY = pgSpeed * sinf(a);
  pgServeT = 0.8f;
}

void pgStart() {
  pgY = 15;
  pgBotY = 15;
  pgP = 0;
  pgB = 0;
  pgErr = 0;
  pgWon = false;
  pgNewBest = false;
  pgBX = 36;
  pgBY = 19;
  pgVX = 0;
  pgVY = 0;
  pgServeT = 0;
  setPhase(PH_READY);
}

void pgEnd(bool won) {
  pgWon = won;
  pgNewBest = won;
  if (won) {
    bestPong++;
    prefs.putInt("pgW", bestPong);
  }
  screenFlash(100);
  blockButton(1000);
  setPhase(PH_DEAD);
}

// Ball trifft einen Schläger: Winkel hängt davon ab, wo er trifft
void pgHit(bool left) {
  float py = left ? pgY : pgBotY;
  float off = ((pgBY + 1.0f) - (py + PG_PH / 2.0f)) / (PG_PH / 2.0f);
  off = clampf(off, -1.0f, 1.0f);
  pgSpeed = fminf(pgSpeed + 4.0f, PG_MAXV);
  float a = off * 0.9f;
  pgVX = (left ? 1.0f : -1.0f) * pgSpeed * cosf(a);
  pgVY = pgSpeed * sinf(a);
  if (left) {
    pgBX = 6;
    pgErr = (float)((int)random(-8, 9));     // so ungenau trifft der Bot den nächsten Ball
  } else {
    pgBX = 64;
  }
}

void pgUpdate(float dt) {
  if (phase == PH_DEAD) {
    if (phaseMs() > 900) setPhase(PH_OVER);
    return;
  }
  if (phase == PH_OVER) {
    if (btn.pressed) {
      blockButton(0);
      pgStart();
    }
    return;
  }
  if (phase == PH_READY) {
    if (btn.pressed) {
      setPhase(PH_PLAY);
      pgServe(random(0, 2) ? 1 : -1);
    }
    return;
  }

  pgY += (held() ? -PG_SPEED : PG_SPEED) * dt;
  pgY = clampf(pgY, 0.0f, 40.0f - PG_PH);

  // Bot: folgt dem Ball (mit Fehler), sonst zur Mitte
  float target = pgVX > 0 ? pgBY + 1.0f + pgErr - PG_PH / 2.0f : 20.0f - PG_PH / 2.0f;
  float bs = (30.0f + fminf(pgP * 3.0f, 12.0f)) * dt;
  float d = target - pgBotY;
  pgBotY += clampf(d, -bs, bs);
  pgBotY = clampf(pgBotY, 0.0f, 40.0f - PG_PH);

  if (pgServeT > 0) {
    pgServeT -= dt;
    return;
  }

  pgBX += pgVX * dt;
  pgBY += pgVY * dt;
  if (pgBY < 0) {
    pgBY = 0;
    pgVY = fabsf(pgVY);
  }
  if (pgBY > 38) {
    pgBY = 38;
    pgVY = -fabsf(pgVY);
  }
  if (pgVX < 0 && pgBX <= 5.0f && pgBX >= 1.0f && pgBY + 2 >= pgY && pgBY <= pgY + PG_PH) pgHit(true);
  if (pgVX > 0 && pgBX + 2 >= 67.0f && pgBX + 2 <= 71.0f && pgBY + 2 >= pgBotY && pgBY <= pgBotY + PG_PH) pgHit(false);

  if (pgBX < -3) {
    pgB++;
    if (pgB >= PG_WIN) pgEnd(false);
    else pgServe(-1);
  } else if (pgBX > 74) {
    pgP++;
    if (pgP >= PG_WIN) pgEnd(true);
    else pgServe(1);
  }
}

void pgDraw() {
  char buf[20];
  if (phase == PH_OVER) {
    char b1[20], b2[20];
    snprintf(b1, sizeof(b1), "%d : %d", pgP, pgB);
    snprintf(b2, sizeof(b2), tr("WINS %d"), bestPong);
    drawOverScreen(pgWon ? "YOU WIN!" : "YOU LOSE", b1, b2, pgWon, pgWon ? 2 : 0);
    return;
  }

  display.clearBuffer();
  for (int y = 0; y < 40; y += 4) vline(36, y, 2);
  box(3, (int)pgY, 2, (int)PG_PH);
  box(67, (int)pgBotY, 2, (int)PG_PH);
  if (phase != PH_DEAD) box((int)pgBX, (int)pgBY, 2, 2);

  font(FONT_BIG);
  snprintf(buf, sizeof(buf), "%d", pgP);
  txt(22, 10, buf);
  snprintf(buf, sizeof(buf), "%d", pgB);
  txt(43, 10, buf);

  if (phase == PH_READY) {
    font(FONT_SMALL);
    txtBoxC(20, "HOLD = UP");
    txtBoxC(28, "RELEASE = DOWN");
  }
  present();
}
