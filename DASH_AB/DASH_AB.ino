/*
  DASH 45: https://t-arg.github.io/ID-45-DASH-45/

  Arduboy version 2.0.0:  https://github.com/T-arg/ID-45-DASH-45

  MADE by TEAM a.r.g. : https://t-arg.github.io/

  2026 - JO3RI

  License: MIT : https://opensource.org/licenses/MIT

*/

//determine the game
#define GAME_ID 45

#pragma GCC optimize ("no-move-loop-invariants", "no-optimize-sibling-calls", "no-tree-sink", "no-split-wide-types", "no-reorder-blocks", "no-ipa-pure-const", "no-tree-fre", "no-gcse", "no-tree-loop-im")   // (smaller code: -168 B, DASH37 -84 B, DASH40-41 -94 B more; same frames)
#include "globals.h"
#include "fix.h"
#include "gfx.h"
#include "track.h"
#include "world.h"
#include "race.h"
#include "title.h"

ARDUBOY_NO_USB                             // no USB code (about 2.6 KB): uploads go through BOOT in the menu (or hold DOWN at power-on)

void setup()
{
  arduboy.boot();                          // no boot logo, audio or system buttons: saves flash
  arduboy.setFrameRate(FRAME_RATE);
#ifdef __AVR__
  arduboy.audio.begin();                   // the Arduboy's sound setting (on / off, kept in EEPROM)
  uint8_t e = eeprom_read_byte(SND_EE);
  sndBits = (e & 0xFC) == 0xD4 ? e & 3 : 3;              // SFX and MUSIC as kept (new: both on)
#ifndef FORCEPLAY
  if (!arduboy.audio.enabled()) sndBits = 0;            // (the Arduboy's own sound setting off: all off)
#endif
  if (sndBits) { arduboy.audio.on(); playSong(TRACK_COUNT); }   // (the silent song for the intro's beeps; the music comes with the logo)
#endif
#ifdef __AVR__
  eeprom_read_block(&sv, SV_EE, sizeof sv);              // (DASH40) the campaign, as kept
#endif
  if (sv.magic != SV_MAGIC) { memset(&sv, 0, sizeof sv); sv.magic = SV_MAGIC; }   // (new)
  if (loadKey == LOAD_KEY) { menu = 6; mSel = 3; }      // back from the bootloader without an upload: say so
  loadKey = 0;
#if defined(AUTODRIVE) || defined(STARTAT)
  startRace(); introF = IN_END;            // (test builds only: straight into the race, no intro)
#endif
}

#ifdef PROFILE
volatile uint8_t dbgE;                     // the simulator measures the cycles between two changes of this byte
#endif

void loop()
{
#ifndef PROFILE
  if (!arduboy.nextFrame()) return;
#endif
  arduboy.pollButtons();
  arduboy.clear();
#ifdef MOCKTEST
  mockUpdate();
  renderRace();
#else
  if (introF < IN_END) intro();                         // (DASH42) the ARDUBOY letters and the T-arg logo first
  else if (demo) titleScreen();
  else { updateRace(); renderRace(); }
  soundFrame();
#endif
  arduboy.display();
#ifdef PROFILE
  dbgE++;
#endif
}
