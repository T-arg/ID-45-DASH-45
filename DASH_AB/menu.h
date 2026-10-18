#ifndef MENU_H
#define MENU_H

// The menus, built like the other Team a.r.g. games: a row of words, left / right to select, A or B to confirm.
// The background is always the real road, driven by an auto pilot. No sprites: all words come from the stroke font.

#include "race.h"

static int32_t demoPos = 0;
static uint16_t menuFrame = 0;
static int16_t spin = 0;

static void demoRoad(int16_t horizon, int16_t camH, bool sun = FALSE)
{
  uint16_t seg = (uint16_t)segOf(demoPos);
  int8_t cv = curvAt(seg);
  demoPos += 40;
  heading += (int16_t)(((int32_t)cv * CURVE_K * 40) >> 8);
  horizonY = horizon;
  int16_t weave = (int16_t)sinA((uint8_t)(menuFrame * 2)) >> 2;
  buildRoad(demoPos - 800, weave, camH);
  if (sun) drawSun(heading);
  for (int8_t n = NN - 2; n >= 0; n--) { drawStrip(n); drawPosts(n); }
}

static void statePrepForMainMenu()
{
  menuSelection = MENU_PLAY;
  demoPos = (int32_t)TRACK_LEN * 256 * 2 + 30 * 256;
  gameState = STATE_MENU_MAIN;
}

// one word of the title menu: centred on cx, inverted when selected
static void menuWord(const char *s, int16_t cx, bool selected)
{
  int16_t w = textW(s, 1), x = cx - w / 2;
  if (selected) { fillRectB(x - 3, 54, w + 6, 9, 1); drawText(s, x, 56, 1, 0); }
  else drawText(s, x, 56, 1, 1);
}

static void stateMenuMain()
{
  menuFrame++;
  demoRoad(26, 50);
  drawTextC(PSTR("DASH 45"), 5, 3, 1, TRUE);
  drawText(PSTR("TEAM A.R.G."), 3, 25, 1, 1);
  fillRectB(0, 52, 128, 12, 0);
  menuWord(PSTR("PLAY"), 21, menuSelection == MENU_PLAY);
  menuWord(arduboy.audio.enabled() ? PSTR("SND ON") : PSTR("SND OFF"), 64, menuSelection == MENU_SDFX);
  menuWord(PSTR("INFO"), 107, menuSelection == MENU_INFO);

  if (arduboy.justPressed(RIGHT_BUTTON) && menuSelection < MENU_INFO) { playBeep(500, 3); menuSelection++; }
  if (arduboy.justPressed(LEFT_BUTTON) && menuSelection > MENU_PLAY)  { playBeep(500, 3); menuSelection--; }
  if (arduboy.justPressed(A_BUTTON | B_BUTTON))
  {
    if (menuSelection == MENU_PLAY) { playBeep(800, 5); gameState = STATE_MENU_TRACK; demoPos = (int32_t)TRACK_LEN * 256 * 2 + 30 * 256; }
    else if (menuSelection == MENU_SDFX)
    {
      if (arduboy.audio.enabled()) arduboy.audio.off(); else arduboy.audio.on();
      arduboy.audio.saveOnOff();
      playBeep(800, 5);
    }
    else { playBeep(800, 5); gameState = STATE_MENU_INFO; }
  }
}

static void stateMenuInfo()
{
  drawTextC(PSTR("DASH 45"), 3, 2, 1, TRUE);
  drawText(PSTR("A: GAS     B: BRAKE"), 8, 18, 1, 1);
  drawText(PSTR("UP: BOOST  DOWN: VIEW"), 8, 26, 1, 1);
  drawText(PSTR("LEFT RIGHT: STEER"), 8, 34, 1, 1);
  drawText(PSTR("A AND B TOGETHER: PAUSE"), 8, 42, 1, 1);
  drawTextC(PSTR("TEAM A.R.G. 2026 JO3RI"), 56, 1, 1);
  if (arduboy.justPressed(A_BUTTON | B_BUTTON)) { playBeep(800, 5); statePrepForMainMenu(); }
}

static void stateMenuTrack()
{
  menuFrame++;
  demoRoad(30, 54);
  fillRectB(0, 0, 128, 21, 0);
  drawTextC((const char *)pgm_read_word(&trackName[trackNo]), 3, 2, 1, TRUE);
  drawText(PSTR("TRACK"), 31, 15, 1, 1); drawNum(trackNo + 1, 55, 15, 1, 1); drawText(PSTR("/3"), 59, 15, 1, 1); drawText(PSTR("LAPS 3"), 75, 15, 1, 1);
  fillRectB(0, 56, 128, 8, 0);
  drawText(PSTR("<"), 3, 58, 1, 1); drawText(PSTR(">"), 122, 58, 1, 1);
  drawTextC(PSTR("A: SELECT  B: BACK"), 58, 1, 1);
  if (arduboy.justPressed(RIGHT_BUTTON) && trackNo < TRACK_COUNT - 1) { playBeep(500, 3); trackNo++; }
  if (arduboy.justPressed(LEFT_BUTTON) && trackNo > 0) { playBeep(500, 3); trackNo--; }
  if (arduboy.justPressed(A_BUTTON)) { playBeep(800, 5); gameState = STATE_MENU_POD; spin = 0; }
  if (arduboy.justPressed(B_BUTTON)) { playBeep(300, 5); statePrepForMainMenu(); }
}

static void stateMenuPod()
{
  menuFrame++;
  spin += 2;
  drawTextC(PSTR("SELECT POD"), 3, 1, 1);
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
  drawModel(podNo, 0, -22, 140, (uint8_t)spin, 0, 228, FALSE);
  // name and stats
  fillRectB(0, 46, 60, 18, 0);
  drawText((const char *)pgm_read_word(&podName[podNo]), 3, 50, 2, 1, TRUE);
  fillRectB(84, 1, 44, 40, 0);
  const PodStat *ps = &podStat[podNo];
  int16_t spd = ((int16_t)pgm_read_byte(&ps->vmax) - 50) * 20 / 30, hdl = pgm_read_byte(&ps->hdl) * 2, arm = pgm_read_byte(&ps->arm) * 5;
  drawText(PSTR("SPD"), 86, 4, 1, 1);  rectOutline(104, 4, 22, 5, 1);  fillRectB(106, 5, spd, 3, 1);
  drawText(PSTR("HDL"), 86, 13, 1, 1); rectOutline(104, 13, 22, 5, 1); fillRectB(106, 14, hdl, 3, 1);
  drawText(PSTR("ARM"), 86, 22, 1, 1); rectOutline(104, 22, 22, 5, 1); fillRectB(106, 23, arm, 3, 1);
  fillRectB(86, 32, 42, 8, 0);
  drawNum(pgm_read_byte(&mdlNF[podNo]), 88, 33, 1, 1); drawText(PSTR("POLY"), 100, 33, 1, 1);
  drawText(PSTR("<"), 3, 28, 2, 1, TRUE); drawText(PSTR(">"), 118, 28, 2, 1, TRUE);
  drawText(PSTR("A: RACE  B: BACK"), 62, 57, 1, 1);
  if (arduboy.justPressed(RIGHT_BUTTON) && podNo < POD_COUNT - 1) { playBeep(500, 3); podNo++; }
  if (arduboy.justPressed(LEFT_BUTTON) && podNo > 0) { playBeep(500, 3); podNo--; }
  if (arduboy.justPressed(A_BUTTON)) { playBeep(800, 5); startRace(); }
  if (arduboy.justPressed(B_BUTTON)) { playBeep(300, 5); gameState = STATE_MENU_TRACK; }
}

#endif
