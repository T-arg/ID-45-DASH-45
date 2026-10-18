#ifndef ROAD_H
#define ROAD_H

// The road. A track is only a table of curve and slope per segment. Every frame the road is walked forward
// from the camera: no matrices, the camera is always at the origin looking along +z (x right, y up, z forward).
// The road cross section is part of a circle: 4 points across (raised edges), so 3 white planes per segment.

#include "gfx.h"

#define SEG_LEN       40            // length of a segment in world units
#define NN            15            // nodes drawn ahead
#define FOC           110            // focal length in pixels
#define ZNEAR         20
#define CURVE_K       10            // curve value * CURVE_K = heading change per segment (1/65536 turn)

// road half width and scenery style per track
const uint8_t PROGMEM trkWidth[TRACK_COUNT] = { 58, 52, 48 };
const uint8_t PROGMEM trkStyle[TRACK_COUNT] = { 0, 1, 2 };      // 0 pylons, 1 arches, 2 crosses

// the 4 points across the road: -edge, -inner, +inner, +edge  (127 = full width) and how far each is lifted
const int8_t PROGMEM xFrac[4] = { -127, -100, 100, 127 };
const int8_t PROGMEM xLift[4] = { 22, 3, 3, 22 };

static int16_t horizonY = 26;
static uint16_t roadSeg0;           // segment (with an offset to keep it positive) of node 0
static int16_t  nCX[NN], nCY[NN], nCZ[NN];
static int8_t   nSn[NN], nCs[NN];
static uint8_t  nTh[NN];            // heading of the node as an 8 bit angle
static int16_t  nSX[NN][4], nSY[NN][4];

static inline int8_t curvAt(uint16_t seg)
{
  return (int8_t)pgm_read_byte(((const int8_t *)pgm_read_word(&trkCurve[trackNo])) + (seg % TRACK_LEN));
}
static inline int8_t slopeAt(uint16_t seg)
{
  return (int8_t)pgm_read_byte(((const int8_t *)pgm_read_word(&trkSlope[trackNo])) + (seg % TRACK_LEN));
}
static inline int16_t roadWidth() { return pgm_read_byte(&trkWidth[trackNo]); }

static inline void proj(int16_t X, int16_t Y, int16_t Z, int16_t &sx, int16_t &sy)
{
  if (Z < ZNEAR) Z = ZNEAR;
  uint16_t inv = (uint16_t)(FOC * 256) / (uint16_t)Z;
  sx = 64 + (int16_t)(((int32_t)X * inv) >> 8);
  sy = horizonY - (int16_t)(((int32_t)Y * inv) >> 8);
}

// cpos: camera position along the track in 1/256 segments. camLat: sideways offset of the camera, camH: eye height
static void buildRoad(int32_t cpos, int16_t camLat, int16_t camH)
{
  uint16_t seg = (uint16_t)((int16_t)(cpos >> 8) + TRACK_LEN * 4);
  uint8_t fr = cpos & 255;
  roadSeg0 = seg;
  int16_t rw = roadWidth();
  int16_t th = -(int16_t)(((int32_t)curvAt(seg) * CURVE_K * fr) >> 8);   // the camera follows the tangent
  int16_t cx = -camLat;
  int16_t cz = -(int16_t)(((int16_t)fr * SEG_LEN) >> 8);
  int16_t cy = -camH - (int16_t)(((int16_t)slopeAt(seg) * fr) >> 8);
  for (uint8_t i = 0; i < NN; i++)
  {
    int8_t cv = curvAt(seg + i), sl = slopeAt(seg + i);
    uint8_t a = (uint8_t)((uint16_t)th >> 8);
    int8_t s = sinA(a), c = cosA(a);
    nCX[i] = cx; nCY[i] = cy; nCZ[i] = cz; nSn[i] = s; nCs[i] = c; nTh[i] = a;
    int16_t tilt = cv >> 3;
    for (uint8_t j = 0; j < 4; j++)
    {
      int16_t fj = (int16_t)((int8_t)pgm_read_byte(&xFrac[j])) * rw >> 7;
      int16_t X = cx + ((c * fj) >> 7);
      int16_t Z = cz - ((s * fj) >> 7);
      int16_t Y = cy + (((int16_t)((int8_t)pgm_read_byte(&xLift[j])) * rw) >> 6)
                     - ((tilt * (int16_t)((int8_t)pgm_read_byte(&xFrac[j]))) >> 7);
      proj(X, Y, Z, nSX[i][j], nSY[i][j]);
    }
    cx += (s * SEG_LEN) >> 7;
    cz += (c * SEG_LEN) >> 7;
    cy += sl;
    th += (int16_t)cv * CURVE_K;
  }
}

// the road between node n and n+1.
// The two curved sides of the road are white planes, the middle of the road is black with a dashed white line.
// (CENTER_WHITE 1 makes the whole road white.)
#define CENTER_WHITE  0

static void drawStrip(uint8_t n)
{
  if (nCZ[n + 1] < 40) return;
  int16_t xs[4], ys[4];
  for (uint8_t j = 0; j < 3; j++)
  {
    xs[0] = nSX[n][j];     ys[0] = nSY[n][j];
    xs[1] = nSX[n][j + 1]; ys[1] = nSY[n][j + 1];
    xs[2] = nSX[n + 1][j + 1]; ys[2] = nSY[n + 1][j + 1];
    xs[3] = nSX[n + 1][j];     ys[3] = nSY[n + 1][j];
    polyFill(xs, ys, 4, (j == 1) ? CENTER_WHITE : 1);
  }
  uint16_t seg = roadSeg0 + n;
  int16_t mx0 = (nSX[n][1] + nSX[n][2]) / 2, my0 = (nSY[n][1] + nSY[n][2]) / 2;
  int16_t mx1 = (nSX[n + 1][1] + nSX[n + 1][2]) / 2, my1 = (nSY[n + 1][1] + nSY[n + 1][2]) / 2;
  if (!CENTER_WHITE && !(seg & 1)) line(mx0, my0, mx1, my1, 1);                  // dashed center line
  if ((seg & 3) == 0)                                                            // only every 4th segment gets a line across
  {
    for (uint8_t j = 0; j < 3; j += 2) line(nSX[n][j], nSY[n][j], nSX[n][j + 1], nSY[n][j + 1], 0);
    if ((seg % TRACK_LEN) == 0)                                                  // the start / finish line: double and white
      for (uint8_t k = 0; k < 2; k++) line(nSX[n][1], nSY[n][1] - k, nSX[n][2], nSY[n][2] - k, 1);
  }
}

// a point beside the road at node n: lateral offset lat, height h above the road
static void sidePoint(uint8_t n, int16_t lat, int16_t h, int16_t &sx, int16_t &sy, int16_t &z)
{
  int16_t X = nCX[n] + ((nCs[n] * lat) >> 7);
  int16_t Z = nCZ[n] - ((nSn[n] * lat) >> 7);
  proj(X, nCY[n] + h, Z, sx, sy);
  z = Z;
}

// scenery for node n: pylons, arches or crosses beside the road, and the start / finish arch
static void drawPosts(uint8_t n)
{
  uint16_t seg = roadSeg0 + n;
  if (nCZ[n] < 40) return;
  bool start = (seg % TRACK_LEN) == 0;
  if (!start && (seg & 3)) return;
  uint8_t style = pgm_read_byte(&trkStyle[trackNo]);
  int16_t rw = roadWidth();
  int16_t off = rw + (start ? 8 : 18);
  int16_t h = start ? 56 : (style == 0 ? 36 : 30);
  int16_t x0, y0, x1, y1, z, xl, yl, xr, yr, tlx, tly, trx, _try;
  sidePoint(n, -off, 0, x0, y0, z);   sidePoint(n, -off, h, tlx, tly, z);
  sidePoint(n,  off, 0, x1, y1, z);   sidePoint(n,  off, h, trx, _try, z);
  bool thick = z < 220;
  line(x0, y0, tlx, tly, 1);  line(x1, y1, trx, _try, 1);
  if (thick) { line(x0 + 1, y0, tlx + 1, tly, 1); line(x1 + 1, y1, trx + 1, _try, 1); }
  if (start)
  {
    int16_t bx[4], by[4], bz;                     // the banner: a white plane with a black frame
    sidePoint(n, -off, h, bx[0], by[0], bz);  sidePoint(n, off, h, bx[1], by[1], bz);
    sidePoint(n, off, h - 14, bx[2], by[2], bz); sidePoint(n, -off, h - 14, bx[3], by[3], bz);
    planeFill(bx, by, 4);
  }
  else if (style == 1) line(tlx, tly, trx, _try, 1);              // arch
  else if (style == 2)                                             // cross
  {
    sidePoint(n, -off + 8, h - 8, xl, yl, z); sidePoint(n, -off - 8, h - 8, x0, y0, z); line(xl, yl, x0, y0, 1);
    sidePoint(n, off + 8, h - 8, xr, yr, z);  sidePoint(n, off - 8, h - 8, x1, y1, z);  line(xr, yr, x1, y1, 1);
  }
  (void)xl; (void)yl; (void)xr; (void)yr;
}

// the sun: a white disc with black stripes, it turns with the heading
#define SUN_ANGLE 5000
static void drawSun(int16_t heading)
{
  int16_t rel = (int16_t)(SUN_ANGLE - heading);
  if (rel > 14000 || rel < -14000) return;
  int16_t sx = 64 + (int16_t)(((int32_t)rel * 43) >> 12);
  int16_t sy = horizonY - 5;
  for (int8_t dx = -9; dx <= 9; dx++)
  {
    int16_t h2 = 81 - dx * dx, h = 0;
    while ((h + 1) * (h + 1) <= h2) h++;
    int16_t x = sx + dx;
    if (x < 0 || x > 127) continue;
    int16_t y0 = sy - h, y1 = sy + h;
    if (y1 > horizonY + 1) y1 = horizonY + 1;
    if (y0 < 0) y0 = 0;
    if (y1 > 63) y1 = 63;
    if (y0 <= y1) colFill(x, y0, y1, 1);
  }
  for (int8_t k = 2; k <= 8; k += 3) line(sx - 10, sy + k, sx + 10, sy + k, 0);
}

#endif
