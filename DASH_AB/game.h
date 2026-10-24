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
  if (countFrames < 90) drawBig(n, 58, 14);                            // 3, 2, 1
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
  if (shake) shake--;
  uint8_t lap = lapOf(pPos);
  if (lap != lastLap) { lastLap = lap; playBeep(660, 10); }
  renderRace();
  if (raceFrames < 24) { drawBig(10, 50, 14); drawBig(11, 66, 14); }   // GO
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
  drawTextC(PSTR("PAUSED"), 26);
  drawTextC(PSTR("A: GO  B: QUIT"), 38);
  if (arduboy.justPressed(A_BUTTON)) gameState = STATE_GAME_PLAYING;
  if (arduboy.justPressed(B_BUTTON)) statePrepForMainMenu();
}

static void drawTime(int16_t x, int16_t y)
{
  uint32_t s = raceFrames / FRAME_RATE;
  drawNum(s / 60, x, y);
  drawChar(':', x + 4, y);
  drawNum(s % 60, x + 8, y, 1, 2);
}

static void stateGameOver()
{
  drawTextC(wrecked ? PSTR("WRECKED") : PSTR("FINISH"), 6);
  if (!wrecked)
  {
    drawText(PSTR("PLACE"), 34, 28);
    drawBig(finishPlace > 9 ? 9 : finishPlace, 58, 22); drawText(PSTR("/4"), 72, 28);
    drawText(PSTR("TIME"), 34, 46); drawTime(58, 46);
  }
  else drawTextC(PSTR("YOUR POD IS SCRAP"), 28);
  drawTextC(PSTR("A: AGAIN  B: MENU"), 56);
  if (arduboy.justPressed(A_BUTTON)) { playBeep(800, 5); startRace(); }
  if (arduboy.justPressed(B_BUTTON)) { playBeep(300, 5); statePrepForMainMenu(); }
}

#endif
