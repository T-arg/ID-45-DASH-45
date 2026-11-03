/*
  DASH 45
  Arduboy version 0.2

  3D pod racer in the style of WIPEOUT.
  Own 3D engine: lines and rings on a black road, white cockpit. The road is faked 3D: only lines, no filled polygons.
  Cockpit, text, numbers and menu words are sprites (sprites.h, made by tools/gen_sprites.py).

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
  stateMenuConf,
};

#ifdef PROFILE
volatile uint8_t dbgS, dbgE, dbgPh;
#endif
void setup()
{
  arduboy.boot();
  arduboy.audio.on();
  arduboy.setFrameRate(FRAME_RATE);
  gb = arduboy.getBuffer();
  statePrepForMainMenu();
#ifdef PROFILE
#ifdef DRVTRK
  trackNo = DRVTRK; podNo = 0;
#endif
#ifndef MENUTEST
#ifdef PLAYFIRST
  ATM.play(dashTitle); musicNow = 1;
#endif
  startRace();
#ifndef COUNTTEST
  gameState = STATE_GAME_PLAYING; raceFrames = 100;
#endif
#endif
#endif
#ifdef MENUSTATE
  gameState = MENUSTATE;
#endif
#ifdef SWEEP
  trackNo = SWEEP; startRace();
  for (int16_t pos = 0; pos < TRACK_LEN * 4; pos++) for (int8_t lat = -54; lat <= 54; lat += 27)
  {
    pPos = ((int32_t)(pos / 4) << 8) + (pos % 4) * 64; pLat = lat * 16; pV = 60; heading = 0; camView = 1; raceFrames = 100;
    arduboy.clear(); renderRace();
    dbgE++;
  }
  for (;;) {}
#endif
}

void loop() {
  if (!(arduboy.nextFrame())) return;
  arduboy.pollButtons();
  musicUpdate();
#ifdef PROFILE
  dbgS++;
#ifndef AUTODRIVE
#ifdef STILL
  pV = 0; pVl = 0;
#else
  pV = 55; pVl = 0;
#endif
#endif
#endif
  arduboy.clear();
  ((FunctionPointer) pgm_read_word (&mainGameLoop[gameState]))();
#ifdef STATEDUMP
  memcpy(gb + 1000, &pPos, 4); memcpy(gb + 1004, &pLat, 2); memcpy(gb + 1006, &heading, 2); memcpy(gb + 1008, &pV, 2); memcpy(gb + 1010, &pVl, 2);
#endif
#ifdef PROFILE
  dbgE++;
#endif
  arduboy.display();
}

