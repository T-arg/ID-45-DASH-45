/*
  DASH 45
  Arduboy version 0.1

  3D pod racer in the style of WIPEOUT.
  Own 3D engine: white planes and black lines, no dither, no sprites.
  Even the words are drawn by the engine (3x5 stroke font).

  STARTED by TEAM a.r.g.
  2026 - JO3RI - Onebit

  Game License: MIT : https://opensource.org/licenses/MIT

*/

//determine the game
#define GAME_ID 45

#include "globals.h"
#include "gfx.h"
#include "road.h"
#include "model.h"
#include "race.h"
#include "menu.h"
#include "game.h"

typedef void (*FunctionPointer) ();
const FunctionPointer PROGMEM  mainGameLoop[] =
{
  stateMenuMain,
  stateMenuInfo,
  stateMenuTrack,
  stateMenuPod,
  stateGameCount,
  stateGamePlaying,
  stateGamePause,
  stateGameOver,
};

#ifdef PROFILE
volatile uint8_t dbgS, dbgE, dbgPh;
#endif
void setup()
{
  arduboy.boot();
  arduboy.audio.off();
  arduboy.setFrameRate(FRAME_RATE);
  gb = arduboy.getBuffer();
  statePrepForMainMenu();
#ifdef PROFILE
  startRace(); gameState = STATE_GAME_PLAYING; raceFrames = 100;
#endif
}

#ifdef BENCH2
static uint8_t benchI;
void loop() {
  if (!(arduboy.nextFrame())) return;
  uint8_t op = benchI++ % 12;
  int16_t qx[4] = { 50, 80, 82, 48 }, qy[4] = { 30, 28, 40, 42 };
  int16_t wx[8] = { 10, 40, 70, 118, 120, 80, 40, 8 }, wy[8] = { 50, 46, 44, 46, 56, 52, 52, 56 };
  int16_t pxs[5] = { 40, 60, 75, 60, 38 }, pys[5] = { 20, 15, 30, 42, 38 };
  dbgS++;
  arduboy.clear();
  for (uint8_t r = 0; r < 10; r++)
  {
    switch (op)
    {
      case 1: polyFill(qx, qy, 4, 1); break;
      case 2: polyFill(wx, wy, 8, 1); break;
      case 3: line(10, 10, 50, 40, 1); break;
      case 4: line(10, 10, 100, 10, 1); break;
      case 5: planeFill(pxs, pys, 5); break;
      case 6: fillRectB(0, 56, 50, 8, 0); rectOutline(16, 58, 32, 4, 1); break;
      case 7: drawChar('A', 10, 10, 1, 1, false); break;
      case 8: drawText(PSTR("LAP"), 10, 10, 1, 1); break;
      case 9: drawNum(123, 10, 10, 1, 1, 1); break;
      case 10: for (uint8_t x = 50; x < 80; x++) colFill(x, 30, 42, 1); break;
      case 11: for (uint8_t x = 50; x < 80; x++) colFill(x, 33, 36, 1); break;
    }
  }
  dbgE++;
  arduboy.display();
}
#elif defined(BENCH)
static const int16_t benchZ[6] = { 10, 100, 140, 190, 260, 400 };
static uint8_t benchI;
void loop() {
  if (!(arduboy.nextFrame())) return;
  uint8_t i = benchI++ % 6;
  dbgS++;
  arduboy.clear();
  drawModel(BENCH_POD, 0, -6, benchZ[i], 20, 0, 235, BENCH_MID, 16);
  dbgE++;
  arduboy.display();
}
#else
void loop() {
  if (!(arduboy.nextFrame())) return;
  arduboy.pollButtons();
#ifdef PROFILE
  dbgS++; pV = 55; pVl = 0; if (pLat > 600) pLat = 600; if (pLat < -600) pLat = -600;
#endif
  arduboy.clear();
  ((FunctionPointer) pgm_read_word (&mainGameLoop[gameState]))();
#ifdef PROFILE
  dbgE++;
#endif
  arduboy.display();
}
#endif
