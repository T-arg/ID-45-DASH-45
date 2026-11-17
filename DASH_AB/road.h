#ifndef ROAD_H
#define ROAD_H

// The road. A track is only a table of curve and slope per segment. Every frame the road is walked forward
// from the camera: no matrices, the camera is always at the origin looking along +z (x right, y up, z forward).
// The road cross section is part of a circle: 4 points across (raised edges), so 3 white planes per segment.

#include "gfx.h"

#define SEG_LEN       80            // length of a segment in world units
#define NN            14            // nodes drawn ahead
#define FOC           110            // focal length in pixels
#define ZNEAR         20
#define CURVE_K       36            // curve value * CURVE_K = heading change per segment (1/65536 turn)

// road half width and scenery style per track
const uint8_t PROGMEM trkWidth[TRACK_COUNT] = { 66, 62, 58 };
const uint8_t PROGMEM trkStyle[TRACK_COUNT] = { 0, 1, 2 };      // 0 pylons, 1 arches, 2 crosses

// the 4 points across the road: -edge, -inner, +inner, +edge  (127 = full width) and how far each is lifted
const int8_t PROGMEM xFrac[4] = { -127, -103, 103, 127 };
const int8_t PROGMEM xLift[4] = { 8, 1, 1, 8 };

static int16_t horizonY = 26;
static uint8_t trkInv = 0;          // (unused: the road is black on a black void, drawn with white lines)
static uint8_t bankOn = 1;          // 0 in the menu: a flat road, no roll
static int8_t  rollS = 0;
static int16_t rotC = 128;          // corkscrew: cosine / sine (1/128) of the camera roll, the world is turned about the road's axis. 128 = no corkscrew
static int8_t  rotS = 0;
static int16_t rotLat = 0, rotH = 0;  // sideways offset and eye height of the camera, they are added after the turn
#define ROLL_CY 28
#define LOOK    6             // how far the view turns into a bend (of 8: the road stays on screen in a sharp bend)
// three zones by distance (segments ahead): close = everything, middle = the road's borders and the rings, far = only the rings
#define CLOSE_N 7
#define OBJ_N NF
#define LEANMAX 20            // the lean stops here: a sharper bend leans no further (a camera rolled 30 degrees or more makes a mess of lines)
#define LEAN    10            // how far the camera leans into a curve (eighths of the curve value; was 7)
static uint16_t roadSeg0;           // segment (with an offset to keep it positive) of node 0
#define NF (NN + 18)                // the rings (gates) are placed along 8 more nodes beyond the end of the drawn road: only a centre point each
static int16_t  nCX[NF], nCY[NF], nCZ[NF];
static int8_t   nSn[NF], nCs[NF];
static uint8_t  nRo[NF];            // corkscrew roll of the node (256 = a full turn)
static int8_t   nTl[NF];            // bank of the node
static uint8_t  nTh[NN];            // heading of the node as an 8 bit angle (only the drawn nodes: rival pods stand on them)
// screen points across the road: 4 per node up to CLOSE_N, only the two borders (0 and 3) beyond it: packed in one array each
#define NSN (4 * (CLOSE_N + 1) + 2 * (NN - CLOSE_N - 1))
static int16_t  nSXa[NSN], nSYa[NSN];
static inline uint8_t sIdx(uint8_t n, uint8_t j) { return n <= CLOSE_N ? n * 4 + j : 4 * (CLOSE_N + 1) + (n - CLOSE_N - 1) * 2 + (j >> 1); }
#define SX(n, j) nSXa[sIdx(n, j)]
#define SY(n, j) nSYa[sIdx(n, j)]
static int8_t   nMinY[NF];                    // the highest screen row the road nearer than node n covers: what lies lower is behind a crest

// the track is a few keypoints {length, curve, slope}; curve and slope are interpolated linearly between them (cached per segment)
// seg % TRACK_LEN without a division when the segment is near the one asked for last (the road is walked one segment at a time)
static uint16_t modRaw = 0xFFFF, modVal;
static uint16_t segMod(uint16_t seg)
{
  int16_t d = (int16_t)(seg - modRaw);
  if (modRaw != 0xFFFF && d > -40 && d < 40)
  {
    int16_t v = (int16_t)modVal + d;
    if (v < 0) v += TRACK_LEN; else if (v >= TRACK_LEN) v -= TRACK_LEN;
    return v;
  }
  modRaw = seg; modVal = seg % TRACK_LEN; return modVal;
}
static int8_t tkC, tkS; static uint16_t tkSeg = 0xFFFF; static uint8_t tkTrk = 255;
static void evalTrack(uint16_t seg)
{
  if (seg == tkSeg && tkTrk == trackNo) return;
  tkSeg = seg; tkTrk = trackNo;
  uint16_t s = segMod(seg);
  const uint8_t *first = (const uint8_t *)pgm_read_word(&trkKp[trackNo]), *p = first;
  uint8_t n = pgm_read_byte(&trkKpN[trackNo]), l;
  while (s >= (l = pgm_read_byte(p))) { s -= l; p += 3; n--; }
  const uint8_t *q = (n == 1) ? first : p + 3;
  int8_t c0 = pgm_read_byte(p + 1), h0 = pgm_read_byte(p + 2);
  uint16_t rc = pgm_read_word(&recipTab[l]);                         // 65536 / l: a multiply instead of a division
  tkC = c0 + (int8_t)(((int32_t)(((int16_t)((int8_t)pgm_read_byte(q + 1) - c0)) * (int16_t)s) * rc + 32768) >> 16);
  tkS = h0 + (int8_t)(((int32_t)(((int16_t)((int8_t)pgm_read_byte(q + 2) - h0)) * (int16_t)s) * rc + 32768) >> 16);
}
static inline int8_t curvAt(uint16_t seg) { evalTrack(seg); return tkC; }
static inline int8_t slopeAt(uint16_t seg) { evalTrack(seg); return tkS; }
// the corkscrew: the road rolls once around its own axis over len segments, starting at seg start (3 bytes per track: start / 2, length, swing radius)
static const uint8_t *objBase; static uint8_t objCnt;
static uint16_t ckSt, ckEn; static uint8_t ckL; static int16_t ckR;   // ckR: the corkscrew turns about an axis this far above the road (set per track, the road swings round it like a helix)
static uint8_t rollAt(uint16_t seg)
{
  uint16_t s = seg;                                                  // seg is already reduced a little below 2 * TRACK_LEN by the caller
  if (s >= TRACK_LEN) s -= TRACK_LEN;
  if (s < ckSt || s >= ckEn) return 0;                               // (cheap: most of the road is not a corkscrew)
  uint16_t u = ((s - ckSt) << 8) / ckL;                              // 0..255 along the corkscrew, eased in and out
  return (uint8_t)(((uint32_t)u * u * (768 - 2 * u)) >> 16);
}
static inline int16_t roadWidth() { return pgm_read_byte(&trkWidth[trackNo]); }

static inline uint16_t invZ(int16_t Z)                              // FOC * 256 / Z from the 65536 / d table (recipTab): no division
{
  if (Z < ZNEAR) Z = ZNEAR;
  uint16_t a, b; uint8_t f, sh;
  if (Z < 128) return (uint16_t)(((uint32_t)FOC * pgm_read_word(&recipTab[Z])) >> 8);     // exact for every Z up to 127
  if (Z > 2032) Z = 2032;
  uint8_t d = Z >> 4; f = Z & 15;                                    // beyond: every 16th, interpolated
  a = pgm_read_word(&recipTab[d]); b = pgm_read_word(&recipTab[d + 1]);
  a -= (uint16_t)(((uint32_t)(a - b) * f) >> 7);
  return (uint16_t)(((uint32_t)FOC * a) >> 12);
}
static inline void projI(int16_t X, int16_t Y, uint16_t inv, int16_t &sx, int16_t &sy)
{
  sx = 64 + (int16_t)(((int32_t)X * inv) >> 8);
  sy = horizonY - (int16_t)(((int32_t)Y * inv) >> 8);
  if (rollS)
  {
    int16_t dx = sx - 64, dy = sy - ROLL_CY;
    sx += (int16_t)(((int32_t)dy * rollS) >> 7);                         // the horizon rises on the side of the curve (32 bit: a point near the
    sy -= (int16_t)(((int32_t)dx * rollS) >> 7);                         // camera is far off screen and 16 bit would overflow and wrap)
  }
}
static inline void proj(int16_t X, int16_t Y, int16_t Z, int16_t &sx, int16_t &sy) { projI(X, Y, invZ(Z), sx, sy); }

static inline int8_t leanOf(int8_t cv) { int16_t l = ((int16_t)cv * LEAN) >> 3; return l > LEANMAX ? LEANMAX : (l < -LEANMAX ? -LEANMAX : (int8_t)l); }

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

// the corkscrew turns the world about the road's axis (the camera rolls with the road, so the road under it stays level)
static inline void rotW(int16_t &X, int16_t &Y)
{
  int32_t xa = X + rotLat, ya = Y + rotH;
  X = (int16_t)((xa * rotC - ya * rotS) >> 7) - rotLat;
  Y = (int16_t)((ya * rotC + xa * rotS) >> 7) - rotH;
}

// cpos: camera position along the track in 1/256 segments. camLat: sideways offset of the camera, camH: eye height
static int16_t lookYaw;
static void buildRoad(int32_t cpos, int16_t camLat, int16_t camH)
{
  uint16_t seg = (uint16_t)((int16_t)(cpos >> 8) + TRACK_LEN * 4);
  uint8_t fr = cpos & 255;
  int16_t rw = roadWidth();
  ckSt = (uint16_t)pgm_read_byte(&trkCork[trackNo * 3]) * 2; ckL = pgm_read_byte(&trkCork[trackNo * 3 + 1]); ckR = pgm_read_byte(&trkCork[trackNo * 3 + 2]); ckEn = ckL ? ckSt + ckL : 0;
  { objBase = trkObj; for (uint8_t t = 0; t < trackNo; t++) objBase += 7 * (uint16_t)pgm_read_byte(&trkObjN[t]); objCnt = pgm_read_byte(&trkObjN[trackNo]); }
  int8_t cvA = curvAt(seg), slA = slopeAt(seg), cvB = curvAt(seg + 1), slB = slopeAt(seg + 1);
  int16_t pitch16 = (int16_t)slA * 16 + (((int16_t)(slB - slA) * fr) >> 4);                         // slope under the camera, 1/16 units per segment
  int8_t cvC = curvAt(seg + 2);
  lookYaw = (int16_t)((((int32_t)(cvA + cvB) * (256 - fr) + (int32_t)(cvB + cvC) * fr) * (CURVE_K * LOOK)) >> 12);   // the view turns into the bend ahead
  int16_t th = -(int16_t)(((int32_t)cvA * CURVE_K * fr) >> 8) - lookYaw;          // the camera follows the tangent, turned a little into the bend
  int16_t cx = -camLat;
  uint8_t cro = 0;
  if (bankOn)
  {
    uint16_t sm = segMod(seg);
    uint8_t rA = rollAt(sm), rB = rollAt(sm + 1);
    cro = rA + (uint8_t)(((int16_t)(int8_t)(rB - rA) * fr) >> 8);
  }
  rotC = 128;
  rollS = bankOn ? (int8_t)(leanOf(cvA) + (int16_t)(((int16_t)(leanOf(cvB) - leanOf(cvA)) * fr) >> 8)) : 0;          // bank under the camera
  int16_t ckDX = 0, ckDY = 0;
  if (cro) { rotS = sinI((uint16_t)cro << 8); rotC = sinI(((uint16_t)cro << 8) + 16384); rotLat = camLat; rotH = camH; ckDX = -(((int16_t)ckR * rotS) >> 7); ckDY = ((int16_t)ckR * (127 - rotC)) >> 7; }
  int16_t cz = -(int16_t)(((int16_t)fr * SEG_LEN) >> 8);
  // the camera sits camH above the banked road surface at its own sideways position
  int16_t cy16 = -(camH << 4) - (int16_t)(((int16_t)slA * fr) >> 4) + (int16_t)((((int16_t)rollS * camLat) >> 7) << 4);
  {                                                                      // step to the first node ahead of the camera
    cx += (sinI((uint16_t)th) * SEG_LEN) >> 7;
    cz += (sinI((uint16_t)th + 16384) * SEG_LEN) >> 7;
    cy16 += (int16_t)slA * 16;
    th += (int16_t)cvA * CURVE_K;
    seg++;
  }
  roadSeg0 = seg;
  uint16_t sm0 = segMod(seg);
  for (uint8_t i = 0; i < NF; i++)
  {
    int8_t cv = curvAt(seg + i), sl = slopeAt(seg + i);
    uint8_t a = (uint8_t)((uint16_t)th >> 8);
    int8_t s = sinI((uint16_t)th), c = sinI((uint16_t)th + 16384);
    int8_t tilt = bankOn ? leanOf(cv) : 0;                     // bank of this node
    uint8_t ro = bankOn ? rollAt(sm0 + i) : 0;
    int8_t sr = 0, cr = 127;
    if (ro) { sr = sinI((uint16_t)ro << 8); cr = sinI(((uint16_t)ro << 8) + 16384); int16_t t2 = (int16_t)tilt + sr; tilt = t2 > 127 ? 127 : (t2 < -127 ? -127 : t2); }
    nRo[i] = ro;
    int16_t bank = (int16_t)(((int16_t)tilt * rw) >> 7);                // height difference between the centre and an edge
    int16_t cy = (cy16 >> 4) - (int16_t)(((int32_t)pitch16 * cz * 26) >> 15);   // the view is pitched along the road under the camera
    int16_t ncx = cx, ncz = cz;
    if (ro | cro)                                                       // corkscrew: the road centre swings round the axis above the road (relative to the camera's own place on it)
    {
      int16_t dxo = -(((int16_t)ckR * sr) >> 7);
      cy += (((int16_t)ckR * (127 - cr)) >> 7) - ckDY;
      ncx += ((c * dxo) >> 7) - ckDX; ncz -= (s * dxo) >> 7;
    }
    nCX[i] = ncx; nCY[i] = cy; nCZ[i] = ncz; nSn[i] = s; nCs[i] = c; nTl[i] = tilt;
    if (i < NN)
    {
    nTh[i] = a;
    uint16_t inv0 = invZ(ncz);                                          // one perspective factor per node: the points across the road share its depth
    for (uint8_t j = 0; j < 4; j += (i <= CLOSE_N ? 1 : 3))              // the far road is only drawn with its two borders
    {
      uint8_t jj = j;
      int16_t xf = (int16_t)((int8_t)pgm_read_byte(&xFrac[jj]));
      int16_t fj = xf * rw >> 7;
      if (ro) fj = (fj * cr) >> 7;
      int16_t X = ncx + ((c * fj) >> 7);
      int16_t Y = cy + (((int16_t)((int8_t)pgm_read_byte(&xLift[jj])) * 56) >> 6) - ((bank * xf) >> 7);
      if (rotC != 128) rotW(X, Y);
      projI(X, Y, inv0, SX(i,j), SY(i,j));
    }
    }
    cx += (s * SEG_LEN) >> 7;
    cz += (c * SEG_LEN) >> 7;
    cy16 += (int16_t)sl * 16;
    th += (int16_t)cv * CURVE_K;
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

#ifndef PLANE_CH
#define PLANE_CH 3
#endif

// white lines on the black road for the segment between node n and n+1: the 4 lines along it and the lines across
static void drawStrip(uint8_t n)
{
  if (nCZ[n + 1] < 40) return;
  if (SY(n + 1,0) >= nMinY[n + 1] + 2 && SY(n + 1,3) >= nMinY[n + 1] + 2) return;   // behind a crest (a little slack: a gap in the road is worse than a line too many)
  if (n >= CLOSE_N)                                                   // middle zone: just the two borders
  {
    line(SX(n,0), SY(n,0), SX(n + 1,0), SY(n + 1,0), 1);
    line(SX(n,3), SY(n,3), SX(n + 1,3), SY(n + 1,3), 1);
    return;
  }
  uint16_t seg = roadSeg0 + n;
  for (uint8_t j = 0; j < 4; j++)
    line(SX(n,j), SY(n,j), SX(n + 1,j), SY(n + 1,j), 1);
  uint8_t f = n + 1;                                                  // the lines across sit on the far end of the strip, so the piece of road
  uint16_t sf = seg + 1;                                              // drawn after this one cannot paint over them
  if (nCZ[f] < 420 || (sf & 1) == 0)                                  // every segment when near, every 2nd further out
    for (uint8_t j = 0; j < 3; j++) line(SX(f,j), SY(f,j), SX(f,j + 1), SY(f,j + 1), 1);
  if (!(sf & 3) && segMod(sf) == 0)                                          // the start / finish line: double
    for (uint8_t j = 0; j < 3; j++)
    {
      line(SX(f,j), SY(f,j), SX(f,j + 1), SY(f,j + 1), 1);
      line(SX(f,j), SY(f,j) - 1, SX(f,j + 1), SY(f,j + 1) - 1, 1);
    }
}

// a point beside / above / ahead of a base point (the road's centre at node n, or the plain below it), in the node's frame, projected;
// false when it is nearer than minZ
static bool scPoint(uint8_t n, int16_t bx, int16_t by, int16_t bz, int16_t lat, int16_t fwd, int16_t h, int16_t minZ, int16_t &sx, int16_t &sy)
{
  int16_t X = bx + (int16_t)(((int32_t)nCs[n] * lat) >> 7) + ((nSn[n] * fwd) >> 7);
  int16_t Z = bz - (int16_t)(((int32_t)nSn[n] * lat) >> 7) + ((nCs[n] * fwd) >> 7);
  int16_t Y = by + h;
  if (Z < minZ) return false;
  if (rotC != 128) rotW(X, Y);
  proj(X, Y, Z, sx, sy);
  return true;
}

// gates over the road, every 4th segment: a ring around the track (a circle in the plane across the road).
// The start / finish gate has two rings.
NOINLINE static void drawPosts(uint8_t n)
{
  uint16_t seg = roadSeg0 + n;
  if (nCZ[n] < 40) return;
  bool start = false;
  if (!(seg & 3)) start = segMod(seg) == 0;
  if (!start && (seg & 3)) return;
  if (rotC == 128)                                                    // the top of the ring behind a crest: not drawn at all
  {
    int16_t ax, ay;
    if (scPoint(n, nCX[n], nCY[n], nCZ[n], 0, 0, roadWidth() + 4, 70, ax, ay) && ay >= nMinY[n]) return;
  }
  const bool flat = (rotC == 128) && !nRo[n];                         // normal road: a ring is just a scaled circle on the screen (no 3D per point)
  uint16_t inv = 0; int16_t csx = 0, csy = 0, h3 = 0;
  if (flat)
  {
    if (nCZ[n] < 70) return;
    inv = invZ(nCZ[n]); projI(nCX[n], nCY[n], inv, csx, csy); h3 = (3 * inv) >> 8;
  }
  for (uint8_t r = 0; r < (start ? 2 : 1); r++)
  {
    int16_t rad = roadWidth() + 1 - r * 7;
    int16_t px = 0, py = 0, sx, sy;
    bool have = false;
    int16_t step = nCZ[n] > 500 ? 32 : (nCZ[n] > 250 ? 16 : 12);      // fewer points for a far (small) ring
    for (int16_t a = 0;; a += step)                                  // the upper half of a circle: it ends where it meets the road border
    {
      if (a > 128) a = 128;
      bool ok;
      if (flat)
      {
        int16_t rpx = (int16_t)(((int32_t)rad * inv) >> 8);              // the radius in pixels
        int16_t latp = (int16_t)(((int32_t)cosA((uint8_t)a) * rpx) >> 7);
        int16_t ox = (int16_t)(((int32_t)latp * nCs[n]) >> 7);                               // the ring is squashed when the road turns away
        int16_t oy = (int16_t)(((int32_t)nTl[n] * latp) >> 7) - (int16_t)(((int32_t)sinA((uint8_t)a) * rpx) >> 7) - h3;
        if (rollS) { int16_t t = ox + (int16_t)(((int32_t)oy * rollS) >> 7); oy -= (int16_t)(((int32_t)ox * rollS) >> 7); ox = t; }
        sx = csx + ox; sy = csy + oy; ok = true;
      }
      else
      {
        int16_t lat = (int16_t)(((int16_t)cosA((uint8_t)(a - nRo[n])) * rad) >> 7);
        int16_t h   = (int16_t)(((int16_t)sinA((uint8_t)(a - nRo[n])) * rad) >> 7) + 3;
        ok = scPoint(n, nCX[n], nCY[n], nCZ[n], lat, 0, h - (nRo[n] ? 0 : (int16_t)(((int16_t)nTl[n] * lat) >> 7)), 70, sx, sy);   // a ring that close is around the camera: skip it
      }
      if (have && ok)
      {
        line(px, py, sx, sy, 1);
        if (nCZ[n] < 440) line(px + 1, py, sx + 1, sy, 1);         // thicker when near
      }
      px = sx; py = sy; have = ok;
      if (a == 128) break;
    }
  }
}

// The sky: the sun, two stripes across it and three pyramids on the horizon. No 3D: they only slide with the heading and turn with
// the corkscrew about the sun, in the screen frame of the horizon: right = (rotC, -rotS) / 128, down = (rotS, rotC) / 128.
// The sun is a sprite (a white disc), the stripes are two black lines parallel to the horizon, the pyramids are black triangles with a white outline.
#define SUN_ANGLE 5000
static const int8_t PROGMEM pyr[3][3] = { { -22, 10, 9 }, { -7, 6, 6 }, { 16, 8, 7 } };   // along the horizon from the sun, half base, height (like the Giza pyramids)
#define SKY_D 6                                                       // the horizon lies this far below the middle of the sun (the sun is 2 pixels sunk)
struct Sky { int16_t x, y; int8_t c, s; };                            // where the sun is and how the horizon is turned
static void skyPt(const Sky &k, int8_t a, int8_t b, int16_t &px, int16_t &py)   // a point a along the horizon and b below the sun, on the screen
{
  px = k.x + (((int16_t)k.c * a + (int16_t)k.s * b) >> 7);
  py = k.y + (((int16_t)k.c * b - (int16_t)k.s * a) >> 7);
}
NOINLINE static void drawSky(int16_t heading)
{
  int16_t rel = (int16_t)(SUN_ANGLE - heading - lookYaw);
  if (rel > 18500 || rel < -18500) return;                            // (the pyramids hang on a little further out than the sun)
  Sky k = { (int16_t)(64 + (int16_t)(((int32_t)rel * 43) >> 12)), (int16_t)(horizonY - SKY_D), 127, rotS };
  if (rotC != 128)                                                    // corkscrew: the sun turns with the horizon (a far point, SKY_D pixels above it)
  {
    int16_t X = (k.x - 64) * 18, Y = 110;
    rotW(X, Y);
    proj(X, Y, 2032, k.x, k.y);
    k.c = rotC;
  }
  int16_t xs[4], ys[4];
  if (rel <= 14000 && rel >= -14000)
  {
    blit(k.x - 8, k.y - 8, sprSun, 0, 0);
    for (int8_t b = 3; b <= 5; b += 2)                                // two black lines parallel to the horizon, 3 and 5 below the middle of the sun
    {
      skyPt(k, -10, b, xs[0], ys[0]); skyPt(k, 10, b, xs[1], ys[1]);
      line(xs[0], ys[0], xs[1], ys[1], 0);
    }
    skyPt(k, -70, SKY_D, xs[0], ys[0]); skyPt(k, 70, SKY_D, xs[1], ys[1]); skyPt(k, 70, SKY_D + 14, xs[2], ys[2]); skyPt(k, -70, SKY_D + 14, xs[3], ys[3]);
    polyFill(xs, ys, 4, 0);                                           // the part of the sun below the horizon is cut off
  }
  for (uint8_t i = 0; i < 3; i++)
  {
    int8_t t = pgm_read_byte(&pyr[i][0]), w = pgm_read_byte(&pyr[i][1]), h = pgm_read_byte(&pyr[i][2]);
    skyPt(k, t - w, SKY_D + 2, xs[0], ys[0]); skyPt(k, t + w, SKY_D + 2, xs[1], ys[1]); skyPt(k, t, SKY_D + 2 - h, xs[2], ys[2]);   // the base lies 2 pixels below the horizon
    planeFill(xs, ys, 3, 0);                                          // black inside, white outline
  }
}


// scenery: tetrahedra standing on the plain (the "earth", a huge flat plain below the track). Each one is stored as
// {segment, lat/4, fwd, half size, height/4, yaw, plain level below that segment} (tracks.h, made by the editor).
static uint8_t scN;                                                   // the node the cone stands at
static void scFace(const int16_t *xs, const int16_t *ys)
{
  polyFill(xs, ys, 3, 0);                                             // a black face hides what is behind it; only its two edges to the top are drawn
  if (scN == 0) { line(xs[1], ys[1], xs[2], ys[2], 1); line(xs[2], ys[2], xs[0], ys[0], 1); return; }
  // the road in front of the cone: its two borders from the car out to the cone's node, closed below the screen (the nearest node lies under it)
  uint8_t qn = scN < NN ? scN : NN - 1;                                  // the road is only drawn out to node NN - 1
  int16_t xmin = SX(0,0) < SX(0,3) ? SX(0,0) : SX(0,3), xmax = SX(0,0) < SX(0,3) ? SX(0,3) : SX(0,0);
  for (uint8_t q = 1; q <= qn; q++)
  {
    if (SX(q,0) < xmin) xmin = SX(q,0);
    if (SX(q,3) > xmax) xmax = SX(q,3);
    if (SX(q,3) < xmin) xmin = SX(q,3);
    if (SX(q,0) > xmax) xmax = SX(q,0);
  }
  if (!colsBegin(xmin, xmax)) { line(xs[1], ys[1], xs[2], ys[2], 1); line(xs[2], ys[2], xs[0], ys[0], 1); return; }
  for (uint8_t q = qn; q > 1; q--) { colsEdge(SX(q,0), SY(q,0), SX(q - 1,0), SY(q - 1,0)); colsEdge(SX(q,3), SY(q,3), SX(q - 1,3), SY(q - 1,3)); }
  colsEdge(SX(1,0), SY(1,0), SX(0,0), 70); colsEdge(SX(0,0), 70, SX(0,3), 70); colsEdge(SX(0,3), 70, SX(1,3), SY(1,3));
  lineMasked(xs[1], ys[1], xs[2], ys[2], pcMin, pcMax); lineMasked(xs[2], ys[2], xs[0], ys[0], pcMin, pcMax);
}

NOINLINE static bool drawScenery(uint8_t n)
{
  bool drawn = false;
  scN = n;
  uint16_t m = segMod(roadSeg0 + n);
  if (m & 1) return false;                                             // objects belong to even segments
  uint8_t m2 = m >> 1;
  const uint8_t *p = objBase;
  int16_t bx = 0, by = 0, bz = 0;
  bool have = false;
  for (uint8_t k = 0; k < objCnt; k++, p += 7)
  {
    if (pgm_read_byte(p) != m2) continue;
    if (!have)
    {
      have = true; bx = nCX[n]; by = nCY[n]; bz = nCZ[n];
      uint8_t ro = nRo[n];
      if (ro)                                                          // the node was swung round the corkscrew axis: the scenery stays on the plain
      {
        int8_t sr = sinI((uint16_t)ro << 8), cr = sinI(((uint16_t)ro << 8) + 16384);
        int16_t dxo = -(((int16_t)ckR * sr) >> 7);
        bx -= (nCs[n] * dxo) >> 7; bz += (nSn[n] * dxo) >> 7; by -= ((int16_t)ckR * (127 - cr)) >> 7;
      }
    }
    int16_t lat = (int16_t)((int8_t)pgm_read_byte(p + 1)) * 4, fwd = (int8_t)pgm_read_byte(p + 2);
    int16_t half = pgm_read_byte(p + 3), H = (int16_t)pgm_read_byte(p + 4) * 4;
    uint8_t yaw = pgm_read_byte(p + 5);
    int16_t gy = by + (int16_t)(int8_t)pgm_read_byte(p + 6) * 8;                   // the plain below this part of the track
    int16_t xs[4], ys[4];
    uint8_t i;
    for (i = 0; i < 4; i++)                                            // the 3 base corners on the plain, then the top
    {
      uint8_t ang = yaw + i * 85;
      int16_t r = (i < 3) ? half : 0;
      if (!scPoint(n, bx, gy, bz, lat + ((cosA(ang) * r) >> 7), fwd + ((sinA(ang) * r) >> 7), (i < 3) ? 0 : H, 50, xs[i], ys[i])) break;
    }
    if (i < 4) continue;                                               // too close to the camera
    if (ys[3] >= nMinY[n]) continue;                                    // behind a crest
    for (uint8_t i = 0; i < 3; i++)                                   // the sides that face the camera (the base is under the plain's eye: never seen)
    {
      uint8_t j = (i == 2) ? 0 : i + 1;
      int16_t px[3] = { xs[i], xs[j], xs[3] }, py[3] = { ys[i], ys[j], ys[3] };
      int32_t cr2 = (int32_t)(px[1] - px[0]) * (py[2] - py[1]) - (int32_t)(py[1] - py[0]) * (px[2] - px[1]);
      if (cr2 > 0) { scFace(px, py); drawn = true; }
    }
  }
  return drawn;
}

// the horizon of the plain: the line of the eye level, it tilts with the lean and rolls with the corkscrew
static void drawHorizon()
{
  int16_t X0 = -1400, Y0 = 0, X1 = 1400, Y1 = 0, a, b, c, d;
  if (rotC != 128) { rotW(X0, Y0); rotW(X1, Y1); }
  proj(X0, Y0, 2032, a, b); proj(X1, Y1, 2032, c, d);
  line(a, b, c, d, 1);
}

// The whole road, far to near: only lines. A hill hides what is behind its crest: nMinY[n] is the highest row the road
// nearer than node n reaches, and anything whose top lies lower than that is not drawn.
NOINLINE static void drawRoad(bool gates = TRUE)
{
  uint8_t n0 = firstNode();
  int16_t m = 100;
  for (uint8_t n = 0; n < NF; n++)
  {
    nMinY[n] = (rotC == 128) ? (int8_t)(m < -100 ? -100 : m) : 127;                                // (a rolled camera: nothing is hidden)
    int16_t t, sx;
    if (n < NN) t = (n <= CLOSE_N) ? SY(n,1) : SY(n,0);                                         // the middle of the road: its edges sit higher than that on the screen (the road is a trough), which is not a crest
    else proj(nCX[n], nCY[n], nCZ[n], sx, t);
    if (nCZ[n] >= 40 && t < m) m = t;
  }
  if (gates) for (int8_t n = OBJ_N - 1; n >= (int8_t)n0; n--) { PH(6); drawScenery(n); }       // all the cones first,
  for (int8_t n = NF - 1; n >= (int8_t)n0; n--)                                    // then the road and the rings on top
  {
    PH(7); if (n < NN - 1) drawStrip(n);
    PH(5); if (gates) drawPosts(n);
  }
}

#endif
