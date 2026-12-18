// =====================================================================
// CUBE DASH (von einem Freund nachgebaut)
// Das ganze Spiel liegt in geodash.h (Namensraum geo). Hier stehen nur die
// drei Funktionen für die Arcade. Eigenes Hauptmenü mit Level, Skins und
// Einstellungen; Verlassen: rechts nochmal tippen = BACK, dort Halten.
// =====================================================================

#include "geodash.h"

// Würfel (12 x 12, mit dem gewählten Skin) für das Vorschaubild in der Arcade,
// um den Winkel a gedreht. Oben links = (ox, oy).
void gdPreviewCube(int ox, int oy, float a) {
  float c = cosf(a), s = sinf(a);
  float cx = ox + 6, cy = oy + 6;
  for (int yy = oy - 3; yy <= oy + 14; yy++) {
    for (int xx = ox - 3; xx <= ox + 14; xx++) {
      float dx = xx + 0.5f - cx, dy = yy + 0.5f - cy;
      int iu = (int)floorf((dx * c + dy * s) / 2.0f + 3);
      int iv = (int)floorf((-dx * s + dy * c) / 2.0f + 3);
      if (iu >= 0 && iu < 6 && iv >= 0 && iv < 6 && geo::skinBit(geo::skin, iu, iv)) pixel(xx, yy);
    }
  }
}

void gdStart() {
  setPhase(PH_READY);
  geo::start();
}

void gdUpdate(float dt) {
  (void)dt;
  geo::update(held(), btn.pressed);
  if (geo::wantExit) {
    geo::wantExit = false;
    geo::flushBest();
    geo::loadAllBest();
    gameExit();
  }
}

void gdDraw() { geo::render(); }

int gdBestAll() { return geo::bestAll(); }

void gdLoadScores() {
  geo::loadSettings();                         // Skin für das Vorschaubild
  geo::loadAllBest();
}

void gdClearScores() { geo::resetAllBest(); }
