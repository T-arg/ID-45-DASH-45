#ifndef GAME_H
#define GAME_H

#include "menu.h"

static uint8_t lastLap = 1;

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
  if (countFrames < 90) drawNum(n, 56, 18, 4, 1, 1, TRUE);
  countFrames++;
  if (countFrames >= 120) { gameState = STATE_GAME_PLAYING; lastLap = 1; }
}

static void stateGamePlaying()
{
  if (arduboy.pressed(A_BUTTON) && arduboy.pressed(B_BUTTON)) { gameState = STATE_GAME_PAUSE; return; }
  if (arduboy.justPressed(DOWN_BUTTON)) camView ^= 1;
  updatePlayer(TRUE);
  updateRivals(TRUE);
  raceFrames++;
  if (shake) shake--;
  uint8_t lap = lapOf(pPos);
  if (lap != lastLap) { lastLap = lap; playBeep(660, 10); }
  renderRace();
  if (raceFrames < 24) drawTextC(PSTR("GO"), 18, 4, 1, TRUE);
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
  fillRectB(30, 20, 68, 26, 0);
  rectOutline(30, 20, 68, 26, 1);
  drawTextC(PSTR("PAUSED"), 24, 2, 1, TRUE);
  drawTextC(PSTR("A: GO  B: QUIT"), 38, 1, 1);
  if (arduboy.justPressed(A_BUTTON)) gameState = STATE_GAME_PLAYING;
  if (arduboy.justPressed(B_BUTTON)) statePrepForMainMenu();
}

static void stateGameOver()
{
  drawTextC(wrecked ? PSTR("WRECKED") : PSTR("FINISH"), 4, 3, 1, TRUE);
  if (!wrecked)
  {
    drawText(PSTR("PLACE"), 34, 26, 1, 1);
    drawNum(finishPlace, 58, 22, 2, 1, 1, TRUE); drawText(PSTR("/4"), 70, 26, 1, 1);
    drawText(PSTR("TIME"), 34, 38, 1, 1); drawTime(58, 38, 1);
  }
  else drawTextC(PSTR("YOUR POD IS SCRAP"), 28, 1, 1);
  drawTextC(PSTR("A: AGAIN  B: MENU"), 54, 1, 1);
  if (arduboy.justPressed(A_BUTTON)) { playBeep(800, 5); startRace(); }
  if (arduboy.justPressed(B_BUTTON)) { playBeep(300, 5); statePrepForMainMenu(); }
}

#endif
