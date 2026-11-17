#ifndef RACE_H
#define RACE_H

// The race: player physics, 3 rival pods, the cockpit sprite.
// Positions along the track are in 1/256 segments, sideways positions in 1/16 world units.

#include "model.h"

struct PodStat { uint8_t vmax, acc, hdl, arm; };
const PodStat PROGMEM podStat[POD_COUNT] = { {100, 5, 8, 3}, {92, 6, 10, 4}, {108, 4, 6, 2} };

const char sTETRA[]  PROGMEM = "TETRA";
const char sDIAMOND[] PROGMEM = "DIAMOND";
const char sBOX[]    PROGMEM = "BOX";
const char * const PROGMEM podName[POD_COUNT] = { sTETRA, sDIAMOND, sBOX };
const char sMESA[]   PROGMEM = "MESA RUN";
const char sNEON[]   PROGMEM = "NEON CANYON";
const char sICE[]    PROGMEM = "ICE SPINE";
const char * const PROGMEM trackName[TRACK_COUNT] = { sMESA, sNEON, sICE };

struct Rival { int32_t pos; int16_t v; int16_t lat; uint8_t model; uint8_t vbase; };

static Rival rivals[NUM_RIVALS > 0 ? NUM_RIVALS : 1];
static int32_t pPos, raceStart;
static int16_t pV, pLat, pVl, heading;
static uint8_t pShield, pBoost, camView, finishPlace, countFrames;
static uint32_t raceFrames;
static bool wrecked;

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
  countFrames = 0; raceFrames = 0; wrecked = FALSE;
  const int16_t rw = roadWidth();
  const int8_t  lane[3] = { -1, 1, 0 };
  for (uint8_t i = 0; i < NUM_RIVALS; i++)
  {
    rivals[i].pos = pPos + 90 + i * 85;
    rivals[i].v = 0;
    rivals[i].lat = (int16_t)lane[i] * (rw / 2) * 16;
    rivals[i].model = (podNo + 1 + i) % POD_COUNT;
    rivals[i].vbase = 92 + i * 3 + trackNo * 3;        // a bit slower than the pods at full speed
  }
  gameState = STATE_GAME_COUNT;
}

static void hitWall()                                     // the wall only slows the pod down
{
  pV -= pV >> 2;
}

#ifdef AUTODRIVE
#define UPKEY ((raceFrames % 400) > 300)
#else
#define UPKEY arduboy.pressed(UP_BUTTON)
#endif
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
#ifdef AUTODRIVE
    a = TRUE; b = FALSE; dir = (pLat > 160) ? -1 : ((pLat < -160) ? 1 : 0); 
#endif
    if (UPKEY && pBoost > 3)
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
  pVl -= (int16_t)(((int32_t)cv * pV * 3) >> 11);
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
      if (d < -6) vt -= 4;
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
  int16_t f = (opos & 255) >> 1;                       // 7 bit fraction: the sums stay in 16 bits
  int16_t cx = nCX[n] + (((nCX[n + 1] - nCX[n]) * f) >> 7);
  int16_t cy = nCY[n] + (((nCY[n + 1] - nCY[n]) * f) >> 7);
  int16_t cz = nCZ[n] + (((nCZ[n + 1] - nCZ[n]) * f) >> 7);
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
    drawModel(rivals[i].model, X, Y, Z, yaw, 0, 0);
    planeInv = 0;
  }
}

// the world: road, scenery, rivals ///////////////////////////////////////////

NOINLINE static void drawWorld(int32_t cpos, int16_t camLat, int16_t camH, int16_t horizon)
{
  horizonY = horizon;
  PH(2); buildRoad(cpos, camLat, camH);
#ifndef NOSUN
  PH(3); drawSky(heading); drawHorizon();
#endif
  PH(4); drawRoad(GATES_ON);                                          // the cones, then the road and the rings on top
  if (NUM_RIVALS) for (int8_t n = NN - 2; n >= 0; n--) { PH(6); drawRivalAt(n); }
}

// the cockpit is a sprite too: the frame (two pillars and the dash) packed as the bytes it covers, drawn over the world.
// cockpit_pack.h: runs of {start lo, start hi, length, 1 = copy the image bytes / 2 = blend mask + image pairs}
#include "cockpit_pack.h"
NOINLINE static void drawCockpit()
{
  const uint8_t *pd = cockpitData;
  for (uint8_t k = 0; k < COCKPIT_RUNS; k++)
  {
    const uint8_t *r = &cockpitRuns[k * 4];
    uint16_t st = pgm_read_byte(r) | ((uint16_t)pgm_read_byte(r + 1) << 8);
    uint8_t len = pgm_read_byte(r + 2);
    if (pgm_read_byte(r + 3) == 1) { memcpy_P(gb + st, pd, len); pd += len; }
    else
    {
      uint8_t *d = gb + st;
      while (len--) { *d = (*d & ~pgm_read_byte(pd)) | pgm_read_byte(pd + 1); pd += 2; d++; }
    }
  }
}

// the HUD: lap, time, speed, shield and boost, all sprite text. Off for now (clear view): set HUD_ON to 1 to see the placeholder.
#ifndef HUD_ON
#define HUD_ON 0
#endif
static void drawTime(int16_t x, int16_t y)                       // minutes : seconds (the font has no colon: two dots)
{
  uint32_t s = raceFrames / FRAME_RATE;
  drawText(num(s / 60), x, y, true);
  fillRectB(x + 7, y + 2, 1, 1, 1); fillRectB(x + 7, y + 4, 1, 1, 1);
  drawText(num(s % 60, 2), x + 10, y, true);
}
#if HUD_ON
static void drawHud()
{
  drawText(PSTR("LAP"), 2, 2); drawText(num(lapOf(pPos) > LAPS ? LAPS : lapOf(pPos)), 22, 2, true);
  drawTime(100, 2);
  drawText(num(pV), 2, 56, true);
}
#endif

static void renderRace()
{
  PH(1);
  drawWorld(pPos - 60, pLat >> 4, 12, 27);
  PH(8); drawCockpit();
#if HUD_ON
  drawHud();
#endif
  PH(9);
}

#endif
