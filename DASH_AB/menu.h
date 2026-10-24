#ifndef MENU_H
#define MENU_H

// The menus. Title: a spinning 3D pod and three sprite placeholders at the bottom (PLAY, INFO, CONF): left / right to select,
// A or B to confirm. All words and numbers are sprites (sprites.h). Track select drives the real road with an auto pilot.

#include "race.h"

#ifndef MPX                                                            // where the pod turns on the title screen
#define MPX 0
#define MPY -6
#define MPZ 135
#define MPP 244
#endif

static int32_t demoPos = 0;
static uint16_t menuFrame = 0;
static int16_t spin = 0;

static void demoRoad(int16_t horizon, int16_t camH, bool sun = FALSE)
{
  uint16_t seg = (uint16_t)segOf(demoPos);
  int8_t cv = curvAt(seg);
  demoPos += 80;
  heading += (int16_t)(((int32_t)cv * CURVE_K * 80) >> 8);
  horizonY = horizon;
  int16_t weave = (int16_t)sinA((uint8_t)(menuFrame * 2)) >> 2;
  trkInv = 0;
  bankOn = 0;
  buildRoad(demoPos - 1600, weave, camH);
  bankOn = 1;
  if (sun) drawSun(heading);
  drawRoad(FALSE);
}

static void statePrepForMainMenu()
{
  menuSelection = MENU_PLAY;
  demoPos = (int32_t)TRACK_LEN * 256 * 2 + 30 * 256;
  spin = 0;
  gameState = STATE_MENU_MAIN;
}

static void stateMenuMain()
{
  menuFrame++;
  spin += 2;
  horizonY = 22;
  drawModel(podNo, MPX, MPY, MPZ, (uint8_t)spin, 0, MPP, 400);          // the pod, turning in the black void
  for (uint8_t i = 0; i < 3; i++)                                       // the placeholders: frame i * 2 is normal, i * 2 + 1 selected
    blit(10 + i * 38, 52, sprMenu, i * 2 + (menuSelection == i ? 1 : 0), 0);

  if (arduboy.justPressed(RIGHT_BUTTON) && menuSelection < MENU_CONF) menuSelection++;
  if (arduboy.justPressed(LEFT_BUTTON) && menuSelection > MENU_PLAY)  menuSelection--;
  if (arduboy.justPressed(A_BUTTON | B_BUTTON))
  {
    if (menuSelection == MENU_PLAY) { gameState = STATE_MENU_TRACK; demoPos = (int32_t)TRACK_LEN * 256 * 2 + 30 * 256; }
    else if (menuSelection == MENU_INFO) gameState = STATE_MENU_INFO;
    else gameState = STATE_MENU_CONF;
  }
}

static void stateMenuInfo()
{
  drawTextC(PSTR("DASH 45"), 4);
  drawText(PSTR("A: GAS     B: BRAKE"), 8, 18);
  drawText(PSTR("UP: BOOST"), 8, 26);
  drawText(PSTR("LEFT RIGHT: STEER"), 8, 34);
  drawText(PSTR("A AND B TOGETHER: PAUSE"), 8, 42);
  drawTextC(PSTR("TEAM A.R.G. 2026 JO3RI"), 56);
  if (arduboy.justPressed(A_BUTTON | B_BUTTON)) { playBeep(800, 5); statePrepForMainMenu(); }
}

static void stateMenuConf()                                             // placeholder: the settings come later
{
  drawTextC(PSTR("CONFIG"), 4);
  drawTextC(PSTR("COMING SOON"), 28);
  drawTextC(PSTR("B: BACK"), 56);
  if (arduboy.justPressed(A_BUTTON | B_BUTTON)) { playBeep(800, 5); statePrepForMainMenu(); menuSelection = MENU_CONF; }
}

static void stateMenuTrack()
{
  menuFrame++;
  demoRoad(30, 54);
  fillRectB(0, 0, 128, 21, 0);
  drawTextC((const char *)pgm_read_word(&trackName[trackNo]), 3);
  drawText(PSTR("TRACK"), 31, 15); drawNum(trackNo + 1, 55, 15); drawText(PSTR("/3"), 59, 15); drawText(PSTR("LAPS 3"), 75, 15);
  fillRectB(0, 56, 128, 8, 0);
  drawText(PSTR("<"), 3, 58); drawText(PSTR(">"), 122, 58);
  drawTextC(PSTR("A: SELECT  B: BACK"), 58);
  if (arduboy.justPressed(RIGHT_BUTTON) && trackNo < TRACK_COUNT - 1) { playBeep(500, 3); trackNo++; }
  if (arduboy.justPressed(LEFT_BUTTON) && trackNo > 0) { playBeep(500, 3); trackNo--; }
  if (arduboy.justPressed(A_BUTTON)) { playBeep(800, 5); gameState = STATE_MENU_POD; spin = 0; }
  if (arduboy.justPressed(B_BUTTON)) { playBeep(300, 5); statePrepForMainMenu(); }
}

static void stateMenuPod()
{
  menuFrame++;
  spin += 2;
  drawTextC(PSTR("SELECT POD"), 3);
  // a turntable: one white ring made of lines
  for (uint8_t k = 0; k < 12; k++)
  {
    uint8_t a0 = k * 21, a1 = (k + 1) * 21;
    int16_t sx0, sy0, sx1, sy1;
    horizonY = 12;
    proj(((int16_t)cosA(a0) * 62) >> 7, -52, 140 + (((int16_t)sinA(a0) * 62) >> 7), sx0, sy0);
    proj(((int16_t)cosA(a1) * 62) >> 7, -52, 140 + (((int16_t)sinA(a1) * 62) >> 7), sx1, sy1);
    line(sx0, sy0, sx1, sy1, 1);
  }
  drawModel(podNo, -22, -26, 185, (uint8_t)spin, 0, 236, 400);
  // name and stats
  fillRectB(0, 46, 60, 18, 0);
  drawText((const char *)pgm_read_word(&podName[podNo]), 3, 50);
  fillRectB(84, 1, 44, 40, 0);
  const PodStat *ps = &podStat[podNo];
  int16_t spd = ((int16_t)pgm_read_byte(&ps->vmax) - 50) * 20 / 30, hdl = pgm_read_byte(&ps->hdl) * 2, arm = pgm_read_byte(&ps->arm) * 5;
  drawText(PSTR("SPD"), 86, 4);  rectOutline(104, 4, 22, 5, 1);  fillRectB(106, 5, spd, 3, 1);
  drawText(PSTR("HDL"), 86, 13); rectOutline(104, 13, 22, 5, 1); fillRectB(106, 14, hdl, 3, 1);
  drawText(PSTR("ARM"), 86, 22); rectOutline(104, 22, 22, 5, 1); fillRectB(106, 23, arm, 3, 1);
  fillRectB(86, 32, 42, 8, 0);
  drawNum(pgm_read_byte(&mdlNF[podNo]), 88, 33); drawText(PSTR("POLY"), 100, 33);
  drawText(PSTR("<"), 3, 28); drawText(PSTR(">"), 122, 28);
  drawText(PSTR("A: RACE  B: BACK"), 62, 57);
  if (arduboy.justPressed(RIGHT_BUTTON) && podNo < POD_COUNT - 1) { playBeep(500, 3); podNo++; }
  if (arduboy.justPressed(LEFT_BUTTON) && podNo > 0) { playBeep(500, 3); podNo--; }
  if (arduboy.justPressed(A_BUTTON)) { playBeep(800, 5); startRace(); }
  if (arduboy.justPressed(B_BUTTON)) { playBeep(300, 5); gameState = STATE_MENU_TRACK; }
}

#endif
