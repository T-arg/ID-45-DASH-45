#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>
#include <Arduboy2.h>
#include <Arduboy2Beep.h>

#include "font.h"
#include "sintab.h"
#include "models.h"
#include "tracks.h"

#define NOINLINE __attribute__((noinline))   // keeps big stack frames from piling up inside each other

// profiling only (see tools): markers the cycle counter in the simulator reads
#ifdef PROFILE
extern volatile uint8_t dbgPh;
#define PH(x) dbgPh = (x)
#else
#define PH(x)
#endif

// constants /////////////////////////////////////////////////////////////////

#define FRAME_RATE                   30

//define menu states
#define STATE_MENU_MAIN              0
#define STATE_MENU_INFO              1
#define STATE_MENU_TRACK             2
#define STATE_MENU_POD               3

//define game states
#define STATE_GAME_COUNT             4
#define STATE_GAME_PLAYING           5
#define STATE_GAME_PAUSE             6
#define STATE_GAME_OVER              7

//title menu items
#define MENU_PLAY                    0
#define MENU_INFO                    1

#define FALSE                        0
#define TRUE                         1

#define LAPS                         3
#define NUM_RIVALS                   0      // rivals are switched off for now (set to 3 to bring them back)
#define POD_COUNT                    3

// globals ///////////////////////////////////////////////////////////////////

Arduboy2Base arduboy;
BeepPin1 beep;

byte gameState = STATE_MENU_MAIN;
byte menuSelection = MENU_PLAY;
byte trackNo = 0;
byte podNo = 0;

void playBeep(uint16_t hz, byte frames)      // sound is switched off for now
{
  (void)hz; (void)frames;
}

#endif
