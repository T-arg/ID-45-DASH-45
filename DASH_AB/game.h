#ifndef GAME_H
#define GAME_H

#include "menu.h"

static uint8_t lastLap = 1;
#ifdef SWEEP
volatile uint16_t swF;
#endif

static void stateGameCount()
{
  updatePlayer(FALSE);
  updateRivals(FALSE);
  renderRace();
  if (countFrames % 30 == 0)
  {
    if (countFrames < 90) playBeep(440, 6); else playBeep(880, 14);
  }
  uint8_t n = 3 - countFrames / 30;
  if (countFrames < 90) drawText(num(n), TXT_C, 14, true);              // 3, 2, 1
  countFrames++;
  if (countFrames >= 120) { gameState = STATE_GAME_PLAYING; lastLap = 1; }
}

static void stateGamePlaying()
{
  if (arduboy.pressed(A_BUTTON) && arduboy.pressed(B_BUTTON)) { gameState = STATE_GAME_PAUSE; return; }
#ifdef SWEEP
  swF++; pPos = (int32_t)swF * 64 + 256L * 40; pLat = (int16_t)(((swF / 480) % 3) - 1) * 480; pV = 55; heading = 0;
#else
  updatePlayer(TRUE);
#endif
  updateRivals(TRUE);
  raceFrames++;
  uint8_t lap = lapOf(pPos);
  if (lap != lastLap) { lastLap = lap; playBeep(660, 10); }
  renderRace();
  if (raceFrames < 24) drawText(PSTR("GO"), TXT_C, 14);                 // GO
  bool finished = (pPos - raceStart) >= START_BEHIND * 256L + (int32_t)LAPS * TRACK_LEN * 256;
  if (finished || pShield == 0)
  {
    wrecked = !finished;
    finishPlace = placeOf();
    playBeep(wrecked ? 100 : 990, 20);
    gameState = STATE_GAME_OVER;
  }
}

static void stateGamePause()
{
  renderRace();
  fillRectB(24, 18, 80, 28, 0);
  rectOutline(24, 18, 80, 28, 1);
  drawText(PSTR("PAUSED"), TXT_C, 23);
  drawText(PSTR("B GO  A QUIT"), TXT_C, 34);
  if (arduboy.justPressed(B_BUTTON)) gameState = STATE_GAME_PLAYING;
  if (arduboy.justPressed(A_BUTTON)) statePrepForMainMenu();
}

static void stateGameOver()
{
  drawText(wrecked ? PSTR("WRECKED") : PSTR("FINISH"), TXT_C, 6);
  if (!wrecked)
  {
    drawText(PSTR("PLACE"), 20, 24); drawText(num(finishPlace > 9 ? 9 : finishPlace), 56, 24, true); drawText(PSTR("OF 4"), 68, 24);
    drawText(PSTR("TIME"), 20, 36); drawTime(56, 36);
  }
  else drawText(PSTR("YOUR POD IS SCRAP"), TXT_C, 28);
  drawText(PSTR("B AGAIN  A MENU"), TXT_C, 56);
  if (arduboy.justPressed(B_BUTTON)) { playBeep(800, 5); startRace(); }
  if (arduboy.justPressed(A_BUTTON)) { playBeep(300, 5); statePrepForMainMenu(); }
}

#endif
