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

static uint16_t menuFrame = 0;
static int16_t spin = 0;

static void statePrepForMainMenu()
{
  menuSelection = MENU_PLAY;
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
    if (menuSelection == MENU_PLAY) { gameState = STATE_MENU_TRACK; }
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

// The track select shows the whole track in an isometric view. The track is walked in steps of 4 segments (the curve gives the heading,
// the slope the height), every point is turned to the isometric view. The first walk measures the track, the second one draws it:
// two white borders with a rung every 4 steps, posts down to the ground where the road is high, and a dot that drives round the track.
#define ISO_N (TRACK_LEN / 4)
#define ISO_W 56                                                      // half width of the drawn road (a bit wide, so it shows)
#ifndef ISO_CALC
#define ISO_CALC 0                                                    // 1: measure the tracks and print the table below (host build only, it needs printf)
#endif
// per track: left, top, scale (1/65536), x and y offset of the picture. Made by the measuring walk: after a track changes build once with ISO_CALC 1 and ISODBG.
static const int16_t PROGMEM isoCfg[TRACK_COUNT][5] = { {-1675,-1188,730,45,20}, {-813,-877,1058,34,20}, {-1475,-591,1161,21,20} };
static void isoTrack()
{
  int16_t u0 = pgm_read_word(&isoCfg[trackNo][0]), v0 = pgm_read_word(&isoCfg[trackNo][1]), ox = pgm_read_word(&isoCfg[trackNo][3]), oy = pgm_read_word(&isoCfg[trackNo][4]);
  uint16_t sc = pgm_read_word(&isoCfg[trackNo][2]);
  int16_t X = 0, Z = 0, E = 0, px[2] = { 0, 0 }, py[2] = { 0, 0 }, dotX = 0, dotY = 0;
  uint16_t th = 0;
  uint8_t dot = (uint8_t)((menuFrame >> 1) % ISO_N);
#if ISO_CALC
  int16_t u1 = 0, v1 = 0;
  for (uint8_t i = 0; i <= ISO_N; i++)                                 // measuring walk: the size of the picture
  {
    int8_t s = sinA((uint8_t)(th >> 8)), c = cosA((uint8_t)(th >> 8));
    for (int8_t k = -1; k <= 1; k++)
    {
      int16_t w = k * ISO_W, qx = X + ((c * w) >> 7), qz = Z - ((s * w) >> 7);
      int16_t u = (qx - qz) - ((qx - qz) >> 3), v = ((qx + qz) >> 1) - E;
      if (i == 0 && k == -1) { u0 = u1 = u; v0 = v1 = v; }
      if (u < u0) u0 = u; if (u > u1) u1 = u; if (v < v0) v0 = v; if (v + E > v1) v1 = v + E; if (v > v1) v1 = v;
    }
    uint16_t seg = i * 4 + 2;
    E += ((int16_t)slopeAt(seg) * 13) >> 4;
    th += (int16_t)curvAt(seg) * (CURVE_K * 4);
    X += s; Z += c;
  }
  int32_t du = (int32_t)u1 - u0 + 1, dv = (int32_t)v1 - v0 + 1;
  uint32_t a = 7602176UL / du, b = 2097152UL / dv;                     // 116 and 32 pixels, in 1/65536
  sc = a < b ? a : b;
  ox = 6 + (116 - (int16_t)(((int32_t)du * sc) >> 16)) / 2;
  oy = 20 + (32 - (int16_t)(((int32_t)dv * sc) >> 16)) / 2;
  printf("ISO {%d,%d,%u,%d,%d},\n", u0, v0, sc, ox, oy);
  X = Z = E = 0; th = 0;
#endif
  for (uint8_t i = 0; i <= ISO_N; i++)                                 // drawing walk
  {
    int8_t s = sinA((uint8_t)(th >> 8)), c = cosA((uint8_t)(th >> 8));
    int16_t sx[3], sy[3];
    for (uint8_t k = 0; k < 3; k++)                                    // left border, right border, centre
    {
      int16_t w = k == 0 ? -ISO_W : (k == 1 ? ISO_W : 0);
      int16_t qx = X + ((c * w) >> 7), qz = Z - ((s * w) >> 7);
      int16_t u = (qx - qz) - ((qx - qz) >> 3), v = ((qx + qz) >> 1) - E;           // isometric: x 0.875, y 0.5, height up
      sx[k] = ox + (int16_t)(((int32_t)(u - u0) * sc) >> 16); sy[k] = oy + (int16_t)(((int32_t)(v - v0) * sc) >> 16);
    }
    if (i) for (uint8_t k = 0; k < 2; k++) line(px[k], py[k], sx[k], sy[k], 1);
    if (!(i & 3)) { line(sx[0], sy[0], sx[1], sy[1], 1); if (!i) line(sx[0], sy[0] + 1, sx[1], sy[1] + 1, 1); }
    int16_t drop = (int16_t)(((int32_t)E * sc) >> 16);
    if (!(i & 7) && drop > 2) line(sx[2], sy[2], sx[2], sy[2] + drop, 1);
    px[0] = sx[0]; py[0] = sy[0]; px[1] = sx[1]; py[1] = sy[1];
    if (i == dot) { dotX = sx[2]; dotY = sy[2]; }
    uint16_t seg = i * 4 + 2;
    E += ((int16_t)slopeAt(seg) * 13) >> 4;
    th += (int16_t)curvAt(seg) * (CURVE_K * 4);
    X += s; Z += c;
  }
  fillRectB(dotX - 2, dotY - 2, 5, 5, 0); fillRectB(dotX - 1, dotY - 1, 3, 3, 1);
}

static void stateMenuTrack()
{
  menuFrame++;
  isoTrack();
  drawTextC((const char *)pgm_read_word(&trackName[trackNo]), 2);
  drawText(PSTR("TRACK"), 31, 11); drawNum(trackNo + 1, 55, 11); drawText(PSTR("/3"), 59, 11); drawText(PSTR("LAPS 3"), 75, 11);
  drawText(PSTR("<"), 3, 58); drawText(PSTR(">"), 122, 58);
  drawTextC(PSTR("A: SELECT  B: BACK"), 58);
  if (arduboy.justPressed(RIGHT_BUTTON) && trackNo < TRACK_COUNT - 1) { playBeep(500, 3); trackNo++; }
  if (arduboy.justPressed(LEFT_BUTTON) && trackNo > 0) { playBeep(500, 3); trackNo--; }
  if (arduboy.justPressed(A_BUTTON)) { playBeep(800, 5); gameState = STATE_MENU_POD; spin = 0; }
  if (arduboy.justPressed(B_BUTTON)) { playBeep(300, 5); statePrepForMainMenu(); }
}

static const char sSPD[] PROGMEM = "SPD", sHDL[] PROGMEM = "HDL", sARM[] PROGMEM = "ARM";
static void stateMenuPod()
{
  menuFrame++;
  spin += 2;
  drawTextC(PSTR("SELECT POD"), 3);
  horizonY = 12;
  drawModel(podNo, -22, -26, 185, (uint8_t)spin, 0, 236, 400);
  // name and stats: three bars (speed, handling, armour)
  drawText((const char *)pgm_read_word(&podName[podNo]), 3, 50);
  const PodStat *ps = &podStat[podNo];
  const uint8_t bar[3] = { (uint8_t)((pgm_read_byte(&ps->vmax) - 50) * 2 / 3), (uint8_t)(pgm_read_byte(&ps->hdl) * 2), (uint8_t)(pgm_read_byte(&ps->arm) * 5) };
  static const char * const bn[3] PROGMEM = { sSPD, sHDL, sARM };
  for (uint8_t i = 0; i < 3; i++)
  {
    uint8_t y = 4 + i * 9;
    drawText((const char *)pgm_read_word(&bn[i]), 86, y); rectOutline(104, y, 22, 5, 1); fillRectB(106, y + 1, bar[i], 3, 1);
  }
  drawText(PSTR("<"), 3, 28); drawText(PSTR(">"), 122, 28);
  drawText(PSTR("A: RACE  B: BACK"), 62, 57);
  if (arduboy.justPressed(RIGHT_BUTTON) && podNo < POD_COUNT - 1) { playBeep(500, 3); podNo++; }
  if (arduboy.justPressed(LEFT_BUTTON) && podNo > 0) { playBeep(500, 3); podNo--; }
  if (arduboy.justPressed(A_BUTTON)) { playBeep(800, 5); startRace(); }
  if (arduboy.justPressed(B_BUTTON)) { playBeep(300, 5); gameState = STATE_MENU_TRACK; }
}

#endif
