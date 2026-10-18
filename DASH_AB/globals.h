#ifndef GLOBALS_H
#define GLOBALS_H

#include <Arduino.h>
#include <Arduboy2.h>
#include <Arduboy2Beep.h>

#include "font.h"
#include "sintab.h"
#include "models.h"
#include "tracks.h"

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
#define MENU_SDFX                    1
#define MENU_INFO                    2

#define FALSE                        0
#define TRUE                         1

#define LAPS                         3
#define NUM_RIVALS                   3
#define POD_COUNT                    3

// globals ///////////////////////////////////////////////////////////////////

Arduboy2Base arduboy;
BeepPin1 beep;

byte gameState = STATE_MENU_MAIN;
byte menuSelection = MENU_PLAY;
byte trackNo = 0;
byte podNo = 0;

void playBeep(uint16_t hz, byte frames)
{
  if (arduboy.audio.enabled()) beep.tone(beep.freq(hz), frames);
}

#endif
