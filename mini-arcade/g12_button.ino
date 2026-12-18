// =====================================================================
// ADDICTIVE BUTTON
// Auf den Knopf tippen. Die Zahl im Knopf zählt die Klicks und ist
// zugleich die Wahrscheinlichkeit in Prozent, dass der NÄCHSTE Klick
// alles auf 0 zurücksetzt. Wer 100 schafft, hat gewonnen.
// =====================================================================

int abN = 0;                   // Klicks = Risiko in Prozent
bool abNewBest = false;
bool abWon = false;

void abStart() {
  abN = 0;
  abNewBest = false;
  abWon = false;
  setPhase(PH_READY);
}

void abEnd(bool won) {
  abWon = won;
  abNewBest = abN > bestButton;
  if (abNewBest) {
    bestButton = abN;
    prefs.putInt("abN", bestButton);
  }
  partsSpawn(36, 16);
  screenFlash(120);
  blockButton(1000);
  setPhase(PH_DEAD);
}

// Ein Klick: mit abN Prozent Wahrscheinlichkeit geht alles verloren
void abClick() {
  if (random(0, 100) < abN) {
    abEnd(false);
    return;
  }
  abN++;
  partsSpawn(36, 12);
  if (abN >= 100) abEnd(true);
}

void abUpdate(float dt) {
  switch (phase) {
    case PH_READY:
      if (btn.pressed) {
        setPhase(PH_PLAY);
        abClick();
      }
      break;
    case PH_PLAY:
      partsUpdate(dt);
      if (btn.pressed) abClick();
      break;
    case PH_DEAD:
      partsUpdate(dt);
      if (phaseMs() > 800) setPhase(abWon ? PH_WIN : PH_OVER);
      break;
    default:
      if (btn.pressed) {
        blockButton(0);
        abStart();
      }
      break;
  }
}

// Der Knopf: oben die Platte (mit der Zahl), darunter der Körper, ganz unten
// der Sockel. down = eingedrückt, num < 0 = keine Zahl
void abDrawButton(int ox, bool down, int num) {
  int d = down ? 3 : 0;
  frame(ox + 18, 30, 36, 5);
  box(ox + 22, 24 + d, 28, 6 - d);
  box(ox + 20, 10 + d, 32, 14);
  color(0);
  hline(ox + 20, 23 + d, 32);
  pixel(ox + 20, 10 + d);
  pixel(ox + 51, 10 + d);
  if (num >= 0) {
    char b[8];
    snprintf(b, sizeof(b), "%d", num);
    font(FONT_BIG);
    txt(ox + 36 - textWidth(b) / 2, 20 + d, b);
  }
  color(1);
}

void abDraw() {
  char buf[20];
  if (phase == PH_OVER || phase == PH_WIN) {
    char b2[20];
    snprintf(buf, sizeof(buf), tr("REACHED %d"), abN);
    snprintf(b2, sizeof(b2), tr("BEST %d"), bestButton);
    int medal = abN >= 90 ? 3 : (abN >= 60 ? 2 : (abN >= 30 ? 1 : 0));
    drawOverScreen(abWon ? "YOU WIN!" : "RESET!", buf, b2, abNewBest, medal);
    return;
  }

  display.clearBuffer();
  // Bei hohem Risiko zittert der Knopf
  int shake = (phase == PH_PLAY && abN >= 60) ? (int)random(0, 3) - 1 : 0;
  bool down = btn.down && !btn.blocked && phase == PH_PLAY;
  abDrawButton(shake, down, (phase == PH_DEAD && !abWon) ? 0 : abN);
  if (phase != PH_READY) partsDraw();

  font(FONT_SMALL);
  if (phase == PH_READY) {
    if (blink(400)) txtBoxC(7, "TAP!");
    snprintf(buf, sizeof(buf), tr("BEST %d"), bestButton);
    txtBoxC(39, buf);
  } else if (phase == PH_PLAY) {
    snprintf(buf, sizeof(buf), tr("RISK %d%%"), abN);
    txtC(7, buf);
  }
  present();
}
