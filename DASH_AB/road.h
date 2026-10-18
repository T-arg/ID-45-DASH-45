#ifndef ROAD_H
#define ROAD_H

// The road. A track is only a table of curve and slope per segment. Every frame the road is walked forward
// from the camera: no matrices, the camera is always at the origin looking along +z (x right, y up, z forward).
// The road cross section is part of a circle: 4 points across (raised edges), so 3 white planes per segment.

#include "gfx.h"

#define SEG_LEN       40            // length of a segment in world units
#define NN            14            // nodes drawn ahead
#define FOC           110            // focal length in pixels
#define ZNEAR         20
#define CURVE_K       18            // curve value * CURVE_K = heading change per segment (1/65536 turn)

// road half width and scenery style per track
const uint8_t PROGMEM trkWidth[TRACK_COUNT] = { 66, 62, 58 };
const uint8_t PROGMEM trkStyle[TRACK_COUNT] = { 0, 1, 2 };      // 0 pylons, 1 arches, 2 crosses

// the 4 points across the road: -edge, -inner, +inner, +edge  (127 = full width) and how far each is lifted
const int8_t PROGMEM xFrac[4] = { -127, -103, 103, 127 };
const int8_t PROGMEM xLift[4] = { 8, 1, 1, 8 };

static int16_t horizonY = 26;
static int8_t  rollS = 0;           // sine of the camera roll (1/128): the whole view is turned about the middle of the window
#define ROLL_CY 28
#define RAIL    9             // height of the border rail above the road edge
static uint16_t roadSeg0;           // segment (with an offset to keep it positive) of node 0
static int16_t  nCX[NN], nCY[NN], nCZ[NN];
static int8_t   nSn[NN], nCs[NN];
static int8_t   nTl[NN];            // bank of the node
static uint8_t  nTh[NN];            // heading of the node as an 8 bit angle
static int16_t  nSX[NN][6], nSY[NN][6];       // 0..3 across the road, 4 and 5 the tops of the two border rails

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
  if (rollS)
  {
    int16_t dx = sx - 64, dy = sy - ROLL_CY;
    sx += (int16_t)((dy * rollS) >> 7);                                  // the horizon rises on the side of the curve
    sy -= (int16_t)((dx * rollS) >> 7);
  }
}

// The camera works like the mockup's: it sits on the road, looks along the road (pitch follows the slope under it,
// the heading follows the curve) and rolls with the bank of the road. The road is banked by the same angle, so the
// road right in front of the camera stays level on the screen and only the horizon and the far road tilt.
// sine of a 16 bit angle, interpolated between the table entries (the far road would jump in steps otherwise)
static int8_t sinI(uint16_t t)
{
  uint8_t a = t >> 8, f = t & 255;
  int8_t s0 = sinA(a), s1 = sinA(a + 1);
  return s0 + (int8_t)(((int16_t)(s1 - s0) * f) >> 8);
}

// cpos: camera position along the track in 1/256 segments. camLat: sideways offset of the camera, camH: eye height
static void buildRoad(int32_t cpos, int16_t camLat, int16_t camH)
{
  uint16_t seg = (uint16_t)((int16_t)(cpos >> 8) + TRACK_LEN * 4);
  uint8_t fr = cpos & 255;
  int16_t rw = roadWidth();
  int8_t cvA = curvAt(seg), cvB = curvAt(seg + 1), slA = slopeAt(seg), slB = slopeAt(seg + 1);
  rollS = (int8_t)((((int16_t)cvA * 7) >> 3) + (((int16_t)(cvB - cvA) * 7 * fr) >> 11));          // bank under the camera
  int16_t pitch16 = (int16_t)slA * 16 + (((int16_t)(slB - slA) * fr) >> 4);                         // slope under the camera, 1/16 units per segment
  int16_t th = -(int16_t)(((int32_t)cvA * CURVE_K * fr) >> 8);          // the camera follows the tangent
  int16_t cx = -camLat;
  int16_t cz = -(int16_t)(((int16_t)fr * SEG_LEN) >> 8);
  int16_t cy16 = -(camH << 4) - (int16_t)(((int16_t)slA * fr) >> 4);
  {                                                                      // step to the first node ahead of the camera
    cx += (sinI((uint16_t)th) * SEG_LEN) >> 7;
    cz += (sinI((uint16_t)th + 16384) * SEG_LEN) >> 7;
    cy16 += (int16_t)slA * 16;
    th += (int16_t)cvA * CURVE_K;
    seg++;
  }
  roadSeg0 = seg;
  int16_t rX[2][6], rY[2][6], rZ[2][6];
  for (uint8_t i = 0; i < NN; i++)
  {
    int8_t cv = curvAt(seg + i), sl = slopeAt(seg + i);
    uint8_t a = (uint8_t)((uint16_t)th >> 8);
    int8_t s = sinI((uint16_t)th), c = sinI((uint16_t)th + 16384);
    int8_t tilt = (int8_t)(((int16_t)cv * 7) >> 3);                     // bank of this node
    int16_t bank = (int16_t)(((int16_t)tilt * rw) >> 7);                // height difference between the centre and an edge
    int16_t cy = (cy16 >> 4) - (int16_t)(((int32_t)pitch16 * cz * 51) >> 15);   // the view is pitched along the road under the camera
    nCX[i] = cx; nCY[i] = cy; nCZ[i] = cz; nSn[i] = s; nCs[i] = c; nTh[i] = a; nTl[i] = tilt;
    for (uint8_t j = 0; j < 6; j++)
    {
      uint8_t jj = (j < 4) ? j : (j == 4 ? 0 : 3);                     // 4 and 5: the rails above the two edges
      int16_t xf = (int16_t)((int8_t)pgm_read_byte(&xFrac[jj]));
      int16_t fj = xf * rw >> 7;
      int16_t X = cx + ((c * fj) >> 7);
      int16_t Z = cz - ((s * fj) >> 7);
      int16_t Y = cy + (((int16_t)((int8_t)pgm_read_byte(&xLift[jj])) * 56) >> 6) + (j >= 4 ? RAIL : 0) - ((bank * xf) >> 7);
      if (i < 2) { rX[i][j] = X; rY[i][j] = Y; rZ[i][j] = Z; }
      proj(X, Y, Z, nSX[i][j], nSY[i][j]);
    }
    cx += (s * SEG_LEN) >> 7;
    cz += (c * SEG_LEN) >> 7;
    cy16 += (int16_t)sl * 16;
    th += (int16_t)cv * CURVE_K;
  }
  for (uint8_t j = 0; j < 6; j++)                                         // cut the first segment at the near plane
    if (rZ[0][j] < ZNEAR && rZ[1][j] > ZNEAR)
    {
      int16_t t = (int16_t)((((int32_t)(ZNEAR - rZ[0][j])) << 8) / (rZ[1][j] - rZ[0][j]));
      int16_t X = rX[0][j] + (int16_t)(((int32_t)(rX[1][j] - rX[0][j]) * t) >> 8);
      int16_t Y = rY[0][j] + (int16_t)(((int32_t)(rY[1][j] - rY[0][j]) * t) >> 8);
      proj(X, Y, ZNEAR, nSX[0][j], nSY[0][j]);
    }
}

// The road is ONE white plane: the outline of the whole ribbon (left edge near to far, right edge far to near).
// Walking a long outline costs about as much as a single wide polygon, instead of one polygon per segment.
static uint8_t firstNode()                                           // first node worth drawing
{
  uint8_t n = 0;
  while (n < NN - 2 && nCZ[n + 1] < 40) n++;
  return n;
}

NOINLINE static void drawRoadPlane()
{
  int16_t xs[2 * NN + 2], ys[2 * NN + 2];
  uint8_t n0 = firstNode(), k = 0;
  for (uint8_t i = n0; i < NN; i++) { xs[k] = nSX[i][0]; ys[k] = nSY[i][0]; k++; }
  for (uint8_t i = NN; i > n0; i--) { xs[k] = nSX[i - 1][3]; ys[k] = nSY[i - 1][3]; k++; }
  xs[k] = nSX[n0][2]; ys[k] = nSY[n0][2]; k++;                       // the near end follows the arc of the road
  xs[k] = nSX[n0][1]; ys[k] = nSY[n0][1]; k++;
  polyFill(xs, ys, k, 1);
}

// black lines on the plane for the segment between node n and n+1: the two rails, the two lane lines where the
// curve starts, a dashed center line and a rare line across
static void drawStrip(uint8_t n)
{
  if (nCZ[n + 1] < 40) return;
  uint16_t seg = roadSeg0 + n;
  for (uint8_t j = 0; j < 4; j++)
    line(nSX[n][j], nSY[n][j], nSX[n + 1][j], nSY[n + 1][j], 0);
  for (uint8_t j = 4; j < 6; j++)                                     // the border rails: white lines above the edges
    line(nSX[n][j], nSY[n][j], nSX[n + 1][j], nSY[n + 1][j], 1);
  if (!(seg & 3))                                                     // and a post every 4th segment
  {
    line(nSX[n][0], nSY[n][0], nSX[n][4], nSY[n][4], 1);
    line(nSX[n][3], nSY[n][3], nSX[n][5], nSY[n][5], 1);
  }
  if (!(seg & 1))                                                     // dashed center line
    line((nSX[n][1] + nSX[n][2]) >> 1, (nSY[n][1] + nSY[n][2]) >> 1,
         (nSX[n + 1][1] + nSX[n + 1][2]) >> 1, (nSY[n + 1][1] + nSY[n + 1][2]) >> 1, 0);
  if (nCZ[n] < 210 || ((seg & 1) == 0 && nCZ[n] < 330))             // lines across: every segment when near, every 2nd further out
    for (uint8_t j = 0; j < 3; j++) line(nSX[n][j], nSY[n][j], nSX[n][j + 1], nSY[n][j + 1], 0);
  if ((seg % TRACK_LEN) == 0)                                         // the start / finish line: double
  {
    for (uint8_t j = 0; j < 3; j++)
    {
      line(nSX[n][j], nSY[n][j], nSX[n][j + 1], nSY[n][j + 1], 0);
      line(nSX[n][j], nSY[n][j] - 1, nSX[n][j + 1], nSY[n][j + 1] - 1, 0);
    }
  }
}

// a point beside the road at node n: lateral offset lat, height h above the road
static void sidePoint(uint8_t n, int16_t lat, int16_t h, int16_t &sx, int16_t &sy, int16_t &z)
{
  int16_t X = nCX[n] + ((nCs[n] * lat) >> 7);
  int16_t Z = nCZ[n] - ((nSn[n] * lat) >> 7);
  proj(X, nCY[n] + h - (int16_t)(((int16_t)nTl[n] * lat) >> 7), Z, sx, sy);
  z = Z;
}

// gates over the road, every 8th segment: two posts at the road edge and a banner across, with lettering on it
NOINLINE static void drawPosts(uint8_t n)
{
  uint16_t seg = roadSeg0 + n;
  if (nCZ[n] < 40) return;
  bool start = (seg % TRACK_LEN) == 0;
  if (!start && (seg & 7)) return;
  int16_t off = roadWidth() + 4;
  int16_t h = 44, hb = start ? 62 : 58;                         // banner bottom and top
  int16_t x0, y0, x1, y1, z, tlx, tly, trx, _try;
  sidePoint(n, -off, 0, x0, y0, z);   sidePoint(n, -off, hb, tlx, tly, z);
  sidePoint(n,  off, 0, x1, y1, z);   sidePoint(n,  off, hb, trx, _try, z);
  bool thick = z < 220;
  line(x0, y0, tlx, tly, 1);  line(x1, y1, trx, _try, 1);
  if (thick) { line(x0 + 1, y0, tlx + 1, tly, 1); line(x1 + 1, y1, trx + 1, _try, 1); }
  int16_t bx[4], by[4], bz;                                       // the banner: a white plane with a black frame
  sidePoint(n, -off, hb, bx[0], by[0], bz);  sidePoint(n, off, hb, bx[1], by[1], bz);
  sidePoint(n, off, h, bx[2], by[2], bz);    sidePoint(n, -off, h, bx[3], by[3], bz);
  planeFill(bx, by, 4);
  int16_t w = bx[1] - bx[0], hp = by[3] - by[0];
  if (w >= 44 && hp >= 9)                                         // lettering when the banner is big enough
  {
    int16_t cx = (bx[0] + bx[1]) >> 1, ty = by[0] + ((hp - 5) >> 1);
    if (start) drawText(PSTR("DASH 45"), cx - 14, ty, 1, 0);
    else { drawText(PSTR("SECTOR"), cx - 14, ty, 1, 0); drawNum(((seg >> 3) % 3) + 1, cx + 12, ty, 1, 0); }
  }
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
