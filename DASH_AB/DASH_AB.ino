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

void setup()
{
  arduboy.boot();
  arduboy.audio.begin();
  beep.begin();
  arduboy.setFrameRate(FRAME_RATE);
  gb = arduboy.getBuffer();
  statePrepForMainMenu();
}

void loop() {
  if (!(arduboy.nextFrame())) return;
  arduboy.pollButtons();
  beep.timer();
  arduboy.clear();
  ((FunctionPointer) pgm_read_word (&mainGameLoop[gameState]))();
  arduboy.display();
}
