#ifndef RACE_H
#define RACE_H

// The race: player physics, 3 rival pods, the two camera views and the HUD.
// Positions along the track are in 1/256 segments, sideways positions in 1/16 world units.

#include "model.h"

struct PodStat { uint8_t vmax, acc, hdl, arm; };
const PodStat PROGMEM podStat[POD_COUNT] = { {70, 3, 8, 3}, {64, 4, 10, 4}, {76, 2, 6, 2} };

const char sVIPER[]  PROGMEM = "VIPER";
const char sMANTA[]  PROGMEM = "MANTA";
const char sHORNET[] PROGMEM = "HORNET";
const char * const PROGMEM podName[POD_COUNT] = { sVIPER, sMANTA, sHORNET };
const char sMESA[]   PROGMEM = "MESA RUN";
const char sNEON[]   PROGMEM = "NEON CANYON";
const char sICE[]    PROGMEM = "ICE SPINE";
const char * const PROGMEM trackName[TRACK_COUNT] = { sMESA, sNEON, sICE };

struct Rival { int32_t pos; int16_t v; int16_t lat; uint8_t model; uint8_t vbase; };

static Rival rivals[NUM_RIVALS + 1];
static int32_t pPos, raceStart;
static int16_t pV, pLat, pVl, heading;
static uint8_t pShield, pBoost, camView, shake, finishPlace, countFrames;
static uint32_t raceFrames;
static bool wrecked;

#define CHASE_BACK     960                    // camera distance behind the pod (1/256 segments)
#define CHASE_H        66                     // camera height
#define CHASE_HOR      8                      // row of the horizon
#define START_BEHIND   4                      // the grid is 4 segments before the start line

static inline uint8_t podVmax() { return pgm_read_byte(&podStat[podNo].vmax); }
static inline uint8_t podAcc()  { return pgm_read_byte(&podStat[podNo].acc); }
static inline uint8_t podHdl()  { return pgm_read_byte(&podStat[podNo].hdl); }
static inline uint8_t podArm()  { return pgm_read_byte(&podStat[podNo].arm); }

static inline int16_t segOf(int32_t pos) { return (int16_t)(pos >> 8) + TRACK_LEN * 4; }

static uint8_t lapOf(int32_t pos)
{
  int32_t d = pos - raceStart - START_BEHIND * 256L;
  if (d < 0) return 1;
  return 1 + (uint8_t)(d / ((int32_t)TRACK_LEN * 256));
}

static uint8_t placeOf()
{
  uint8_t p = 1;
  for (uint8_t i = 0; i < NUM_RIVALS; i++) if (rivals[i].pos > pPos) p++;
  return p;
}

static void startRace()
{
  pPos = (int32_t)(TRACK_LEN - START_BEHIND) * 256;
  raceStart = pPos;
  pV = 0; pLat = 0; pVl = 0; heading = 0;
  pShield = 100; pBoost = 255;
  camView = 1; shake = 0; countFrames = 0; raceFrames = 0; wrecked = FALSE;
  const int16_t rw = roadWidth();
  const int8_t  lane[3] = { -1, 1, 0 };
  for (uint8_t i = 0; i < NUM_RIVALS; i++)
  {
    rivals[i].pos = pPos + 90 + i * 85;
    rivals[i].v = 0;
    rivals[i].lat = (int16_t)lane[i] * (rw / 2) * 16;
    rivals[i].model = (podNo + 1 + i) % POD_COUNT;
    rivals[i].vbase = 58 + i * 3 + trackNo * 2;
  }
  gameState = STATE_GAME_COUNT;
}

static void hitWall()
{
  uint8_t dmg = 1 + (pV >> 4) / podArm();
  pShield = (pShield > dmg) ? pShield - dmg : 0;
  pV -= pV >> 2;
  shake = 5;
  playBeep(120, 4);
}

static void updatePlayer(bool racing)
{
  uint16_t seg = (uint16_t)segOf(pPos);
  int8_t cv = curvAt(seg);
  int16_t vmax = podVmax();
  int8_t dir = (arduboy.pressed(RIGHT_BUTTON) ? 1 : 0) - (arduboy.pressed(LEFT_BUTTON) ? 1 : 0);
  bool boosting = FALSE;
  if (racing)
  {
    bool a = arduboy.pressed(A_BUTTON), b = arduboy.pressed(B_BUTTON);
    if (arduboy.pressed(UP_BUTTON) && pBoost > 3)
    {
      if (pBoost == 255 || (raceFrames & 15) == 0) playBeep(300 + pV * 4, 3);
      boosting = TRUE; vmax += vmax >> 1; pBoost -= 3;
    }
    if (a || boosting) { if (pV < vmax) pV += boosting ? podAcc() * 3 : podAcc(); }   // no more gas above top speed
    else pV -= (pV >> 6) + 1;
    if (b) pV -= 4;
    if (pV > vmax) pV -= 3;                                  // after a boost the speed falls back to the top speed
    if (pV < 0) pV = 0;
    if (!boosting && pBoost < 255 && (raceFrames & 1)) pBoost++;
  }
  // steering: the road pushes the pod to the outside of every curve
  pVl += dir * podHdl();
  pVl -= pVl / 4;
  pVl -= (int16_t)(((int32_t)cv * pV) >> 9);
  pLat += pVl;
  const int16_t limit = (roadWidth() - 12) * 16;
  if (pLat > limit)  { pLat = limit;  if (pVl > 0) { pVl = -(pVl >> 1); hitWall(); } }
  if (pLat < -limit) { pLat = -limit; if (pVl < 0) { pVl = -(pVl >> 1); hitWall(); } }
  pPos += pV;
  heading += (int16_t)(((int32_t)cv * CURVE_K * pV) >> 8);
}

static void updateRivals(bool racing)
{
  const int16_t rw = roadWidth();
  for (uint8_t i = 0; i < NUM_RIVALS; i++)
  {
    Rival &r = rivals[i];
    if (racing)
    {
      uint16_t seg = (uint16_t)segOf(r.pos);
      int16_t cv = curvAt(seg); if (cv < 0) cv = -cv;
      int16_t vt = r.vbase - (cv >> 2);
      int16_t d = (int16_t)((pPos - r.pos) >> 8);
      if (d > 6) vt += 6;
      if (d < -6) vt -= 8;
      r.v += (vt - r.v) / 8;
      r.pos += r.v;
      uint8_t h = (uint8_t)(((seg >> 4) + 1) * 37 + i * 91 + trackNo * 17);
      int16_t target = (int16_t)((h % 3) - 1) * (rw / 2) * 16;
      if (r.lat < target - 8) r.lat += 8; else if (r.lat > target + 8) r.lat -= 8;
    }
    int16_t dp = (int16_t)(r.pos - pPos);
    if (racing && dp > -120 && dp < 120)
    {
      int16_t dl = r.lat - pLat;
      if (dl > -400 && dl < 400)                 // pods touch
      {
        pVl += (dl > 0) ? -36 : 36;
        r.lat += (dl > 0) ? 24 : -24;
        pV -= pV >> 3;
        if (pShield > 0) pShield--;
        playBeep(180, 2);
      }
    }
  }
}

// where does an object at track position opos / sideways lat16 sit in camera space?
static bool objPos(int32_t opos, int16_t lat16, int16_t hover, int16_t &X, int16_t &Y, int16_t &Z, uint8_t &yaw)
{
  int16_t n = segOf(opos) - (int16_t)roadSeg0;
  if (n < 0 || n >= NN - 1) return FALSE;
  uint8_t f = opos & 255;
  int16_t cx = nCX[n] + (int16_t)(((int32_t)(nCX[n + 1] - nCX[n]) * f) >> 8);
  int16_t cy = nCY[n] + (int16_t)(((int32_t)(nCY[n + 1] - nCY[n]) * f) >> 8);
  int16_t cz = nCZ[n] + (int16_t)(((int32_t)(nCZ[n + 1] - nCZ[n]) * f) >> 8);
  int16_t lat = lat16 >> 4;
  X = cx + ((nCs[n] * lat) >> 7);
  Z = cz - ((nSn[n] * lat) >> 7);
  Y = cy + hover + 4;
  yaw = nTh[n];
  return TRUE;
}

NOINLINE static void drawRivalAt(uint8_t n)
{
  for (uint8_t i = 0; i < NUM_RIVALS; i++)
  {
    if (segOf(rivals[i].pos) - (int16_t)roadSeg0 != n) continue;
    int16_t X, Y, Z; uint8_t yaw;
    if (!objPos(rivals[i].pos, rivals[i].lat, 0, X, Y, Z, yaw)) continue;
    planeInv = 1;
    drawModel(rivals[i].model, X, Y, Z, yaw, 0, 0, NEAR_Z, 0);
    planeInv = 0;
  }
}

NOINLINE static void drawPlayer()
{
  int16_t X, Y, Z; uint8_t yaw;
  if (!objPos(pPos, pLat, 12, X, Y, Z, yaw)) return;
  int16_t lean = (pVl >> 3);
  if (lean > 14) lean = 14; if (lean < -14) lean = -14;
  drawModel(podNo, X, Y, Z, yaw + (uint8_t)(lean >> 1), (uint8_t)(-lean), 0, 400, 0);
  if (pV > 8)                                             // exhaust flame: two short white lines behind the pod
  {
    int16_t sx, sy;
    proj(X, Y, Z - 24, sx, sy);
    int16_t len = 2 + (pV >> 5) + (raceFrames & 1);
    line(sx - 1, sy, sx - 1, sy + len, 1); line(sx + 1, sy, sx + 1, sy + len, 1);
  }
}

// the world: road, scenery, rivals ///////////////////////////////////////////

NOINLINE static void drawWorld(int32_t cpos, int16_t camLat, int16_t camH, int16_t horizon, bool chase)
{
  horizonY = horizon + (shake ? ((raceFrames & 1) ? 2 : -2) : 0);
  PH(2); buildRoad(cpos, camLat, camH);
  PH(3); drawSun(heading);
  PH(4); drawRoadPlane();
  for (uint8_t n = 0; n < NN - 1; n++) drawStrip(n);
  for (int8_t n = NN - 2; n >= 0; n--)
  {
    PH(5); drawPosts(n);
    PH(6); drawRivalAt(n);
  }
  PH(7); if (chase) drawPlayer();
}

static void drawBar(int16_t x, int16_t y, int16_t w, uint8_t value, uint8_t maxv)     // outline + fill
{
  rectOutline(x, y, w, 4, 1);
  int16_t f = ((int16_t)value * (w - 2)) / maxv;
  if (f > 0) fillRectB(x + 1, y + 1, f, 2, 1);
}

static void drawTime(int16_t x, int16_t y, uint8_t col)
{
  uint32_t s = raceFrames / FRAME_RATE;
  drawNum(s / 60, x, y, 1, col, 1);
  drawChar(':', x + 4, y, 1, col, FALSE);
  drawNum(s % 60, x + 8, y, 1, col, 2);
}

static void drawPlace(int16_t x, int16_t y, uint8_t col)
{
  drawChar('P', x, y, 1, col, FALSE);
  drawNum(placeOf(), x + 4, y, 1, col);
  drawText(PSTR("/4"), x + 8, y, 1, col);
}

NOINLINE static void drawCockpit()
{
  int16_t xs[8], ys[8];
  const int8_t pil[8] = { 0, 8, 5, 8, 26, 50, 0, 56 };           // the two pillars
  for (uint8_t k = 0; k < 2; k++)
  {
    for (uint8_t i = 0; i < 4; i++)
    {
      xs[i] = k ? 127 - pil[i * 2] : pil[i * 2];
      ys[i] = pil[i * 2 + 1];
    }
    planeFill(xs, ys, 4);
  }
  const int8_t dash[16] = { 0, 64, 0, 56, 14, 53, 40, 51, 88, 51, 114, 53, 127, 56, 127, 64 };
  for (uint8_t i = 0; i < 8; i++) { xs[i] = (uint8_t)dash[i * 2]; ys[i] = dash[i * 2 + 1]; }
  planeFill(xs, ys, 8);
  const int8_t brow[12] = { 0, 0, 127, 0, 127, 5, 116, 8, 12, 8, 0, 5 };
  for (uint8_t i = 0; i < 6; i++) { xs[i] = (uint8_t)brow[i * 2]; ys[i] = brow[i * 2 + 1]; }
  planeFill(xs, ys, 6);
  line(44, 54, 84, 54, 0); line(84, 54, 88, 63, 0); line(40, 63, 44, 54, 0);          // the speed panel
  uint16_t spd = pV * 3;
  drawNum(spd, spd > 99 ? 56 : 60, 57, 1, 0, 1, TRUE);
  drawText(PSTR("LAP"), 8, 2, 1, 0); drawNum(lapOf(pPos), 22, 2, 1, 0); drawText(PSTR("/3"), 26, 2, 1, 0);
  drawTime(52, 2, 0);
  if (NUM_RIVALS) drawPlace(100, 2, 0);
  drawText(PSTR("SH"), 4, 57, 1, 0); rectOutline(14, 57, 20, 5, 0);
  { int16_t f = ((int16_t)pShield * 16) / 100; if (f > 0) fillRectB(16, 58, f, 3, 0); }
  drawText(PSTR("BS"), 92, 57, 1, 0); rectOutline(102, 57, 20, 5, 0);
  { int16_t f = ((int16_t)pBoost * 16) / 255; if (f > 0) fillRectB(104, 58, f, 3, 0); }
}

NOINLINE static void drawChaseHud()
{
  fillRectB(0, 0, 34, 8, 0);
  drawText(PSTR("LAP"), 2, 1, 1, 1); drawNum(lapOf(pPos), 16, 1, 1, 1); drawText(PSTR("/3"), 20, 1, 1, 1);
  if (NUM_RIVALS) { fillRectB(98, 0, 30, 8, 0); drawPlace(100, 1, 1); }
  fillRectB(46, 0, 36, 8, 0); drawTime(52, 1, 1);
  fillRectB(0, 56, 50, 8, 0);
  drawNum(pV * 3, 1, 58, 1, 1, 1, TRUE);
  drawBar(16, 58, 32, pShield, 100);
  fillRectB(94, 56, 34, 8, 0);
  drawBar(96, 58, 30, pBoost, 255);
}

static void renderRace()
{
  PH(1);
  if (camView == 0)
  {
    drawWorld(pPos - CHASE_BACK, (pLat >> 4) * 5 / 8, CHASE_H, CHASE_HOR, TRUE);
    PH(8); drawChaseHud();
  }
  else
  {
    drawWorld(pPos - 60, pLat >> 4, 12, 27, FALSE);
    PH(8); drawCockpit();
  }
}

#endif
