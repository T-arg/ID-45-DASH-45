#ifndef WORLD_H
#define WORLD_H

#include "pseudo.h"


// ---- the sky: a ringed planet and crystals on the horizon (DASH34: no stars), all fixed in the world: they roll in a
// corkscrew and turn over in a loop. Drawn in 8 bits: directions and the camera turn are Q7 (127 = 1.0) with the
// hardware's 8 x 8 multiply; about 1/2 degree off at worst. A building's top is an offset on the screen from its foot.
// The sun is gone (the planet is the sky's big thing); so are the spires (for flash and time). The horizon is the
// city's ground line, from block to block.
static uint16_t skyRnd;
static uint8_t rnd8() { skyRnd = skyRnd * 75 + 74; return skyRnd >> 8; }   // the same sequence every frame
NOINLINE static int8_t q7(int16_t v) { v = (v + 64) >> 7; return v > 127 ? 127 : v; }   // Q14 to Q7
NOINLINE static int8_t s7(uint16_t a)                          // sine, Q7, in steps of 1.4 degrees (the sky's points are fixed: no jitter)
{
  uint8_t i = (a >> 8) & 63;
  if (a & 0x4000) i = 64 - i;
  int8_t v = q7(pgm_read_word(&qsin[i]));
  return a & 0x8000 ? -v : v;
}
static inline int8_t c7(uint16_t a) { return s7(a + 0x4000); }
NOINLINE static int8_t m7(int8_t a, int8_t b) { return (int16_t)a * b >> 7; }
static int8_t skyM[9];                                          // the camera turn: rows screen x, screen y (down), depth
static int16_t skyX, skyY, skyK;                                // the last point: on the screen (Q2) and its scale
// turn the pair (a, b) by the angle with cosine c and sine s (Q14): a = a c - b s, b = a s + b c
NOINLINE static void rot2(int16_t &a, int16_t &b, int16_t c, int16_t s)
{
  int16_t t = mulq(a, c) - mulq(b, s);
  b = mulq(a, s) + mulq(b, c); a = t;
}
NOINLINE static void skyFrame()                                 // the world's axes turned like the camera: heading, pitch, roll
{
  int16_t m[9], *p = m;
  for (uint8_t i = 0; i < 9; i++) m[i] = i & 3 ? 0 : 16384;     // (0, 4 and 8: the diagonal)
  for (uint8_t i = 0; i < 3; i++, p++)
  {
    rot2(p[0], p[6], icos(camYaw), isin(camYaw));
    rot2(p[6], p[3], skyC, skyS); p[3] = -p[3];
    rot2(p[0], p[3], crolC, crolS);
  }
  for (uint8_t i = 0; i < 9; i++) skyM[i] = q7(m[i]);
}
// the projection scale k(z) = FOC * 4 * 16384 / z (as kz()), for z from 3072 to 16384: k / 2 in steps of 256, in between a straight line
static const uint8_t PROGMEM skyRcp[53] = { 203, 187, 174, 162, 152, 143, 135, 128, 122, 116, 111, 106, 101, 97, 94, 90, 87, 84, 81, 78, 76, 74, 72, 69, 68, 66, 64, 62, 61, 59, 58, 57, 55, 54, 53, 52, 51, 50, 49, 48, 47, 46, 45, 44, 43, 43, 42, 41, 41, 40, 39, 39, 38 };
static int16_t skyKz(uint16_t z)
{
  const uint8_t *p = skyRcp + (z >> 8) - 12;
  uint8_t a = pgm_read_byte(p), b = z < 16384 ? pgm_read_byte(p + 1) : a;
  return (a - (((a - b) * (uint8_t)z) >> 8)) * 2;
}
// project a direction (yaw, elevation; 65536 = a full turn) when it is more than zmin deep (Q14) along the view axis
NOINLINE static bool skyPt(uint16_t yaw, int16_t el, int16_t zmin)
{
  int8_t d[3];
  d[0] = s7(yaw); d[1] = 0; d[2] = c7(yaw);
  if (el) { int8_t ce = c7(el); d[0] = m7(ce, d[0]); d[1] = s7(el); d[2] = m7(ce, d[2]); }
  int16_t n[3];
  const int8_t *m = skyM + 9;
  for (int8_t r = 2; r >= 0; r--)                               // the depth first: most points are out of view
  {
    int16_t v = 0;
    for (int8_t j = 2; j >= 0; j--) v += (int16_t)*--m * d[j];
    n[r] = v;
    if (v <= zmin) return false;
    zmin = -32768;
  }
  skyK = skyKz(n[2]);
  skyX = 256 + mul8(n[0] >> 4, skyK); skyY = 128 + mul8(n[1] >> 4, skyK);
  return true;
}
static void skyLine(int16_t x, int16_t y, bool pen);
NOINLINE static void skyPen(bool pen) { skyLine(skyX, skyY, pen); }       // to the last projected point
static Pt2 skyQ;                                                // the last point of a line being drawn
static uint8_t skyCol;                                          // 1: inverting (the warp)
NOINLINE static void skyLine(int16_t x, int16_t y, bool pen)
{
  if (pen) lineQ(skyQ.x, skyQ.y, x, y, 1 + skyCol);
  skyQ.x = x; skyQ.y = y;
}
// a crystal at a (1/1024 turn), w wide (1/1024 turn), h high (65536 = a full turn), its top l (1/1024 turn) aside
static Pt2 skyTri[3];
static bool skyCorner(uint8_t i, uint16_t yaw, int16_t el)
{
  if (!skyPt(yaw, el, 2000)) return false;
  skyTri[i].x = skyX; skyTri[i].y = skyY; return true;
}
NOINLINE static void skyCrystal(uint16_t a, uint8_t w, int16_t h, int16_t l)
{
  uint16_t y = a << 6;
  if ((uint16_t)(y - camYaw - (skyC < 0 ? 0x8000 : 0) + 0x271C) >= 0x4E38) return;   // (more than 55 degrees aside)
  if (!skyCorner(0, y - (w << 5), 0)) return;                   // its feet on the horizon
  int16_t k = skyK;
  if (!skyCorner(1, y + (w << 5), 0)) return;
  k = (k + skyK) >> 1;
  int8_t h7 = (int8_t)((int32_t)h * 201 >> 14);                // its height in Q7 (radians)
  int16_t dx = skyTri[1].x - skyTri[0].x, dy = skyTri[1].y - skyTri[0].y;
  int16_t f = 128 + (int16_t)(l * 128) / w;                     // where its top is, between the feet (Q8)
  skyTri[2].x = skyTri[0].x + mul8(dx, f) + mul8(((int16_t)skyM[1] * h7) >> 4, k);   // up: as the camera turns it
  skyTri[2].y = skyTri[0].y + mul8(dy, f) + mul8(((int16_t)skyM[4] * h7) >> 4, k);
  polyFill(skyTri, 3);
  lineQ(skyTri[0].x + mul8(dx, 160), skyTri[0].y + mul8(dy, 160), skyTri[2].x, skyTri[2].y, 0);   // the ridge
}
static void drawSky()
{
  skyFrame();
  // (DASH39) where the planet was: two huge crystals leaning apart, about 55 and 37 degrees high, leaning about 60
  // degrees (the planet and its ring cost more than these)
  skyCrystal(961, 44, 10000, 250);
  skyCrystal(995, 30, 6800, -187);
  // the horizon (a line through two points of it, 60 degrees left and right), then crystals standing on it: leaning
  // white triangles with a black ridge, in groups of 1-3 (a big one, smaller ones leaning the other way); one group in
  // six is huge (24-46 degrees high). From a small random sequence: no tables.
  uint16_t ahead = camYaw + (skyC < 0 ? 0x8000 : 0);           // where the horizon is in view (past the top of a loop: behind)
  if (skyPt(ahead - 0x2AAA, 0, 3300)) { skyPen(0); if (skyPt(ahead + 0x2AAA, 0, 3300)) skyPen(1); }
  skyRnd = 3;
  for (uint16_t a = 0; a < 1024; )                              // (a: 1024 = a full turn)
  {
    uint8_t g = rnd8();
    bool huge = g < 40;
    uint8_t w = (rnd8() & 15) + (huge ? 28 : 8);                // its width (3-8 degrees, huge 10-15)
    int16_t h = huge ? 4400 + (rnd8() << 4) : 730 + (rnd8() << 3);   // its height (4-15 degrees, huge 24-46)
    int8_t l = huge ? (int8_t)(h > 7680 ? 120 : h >> 6) : (w >> 1) + (g & 7);   // its lean; a huge one about 45 degrees (its top as far aside as high)
    if (g & 8) l = -l;
    uint8_t n = 1 + (g >> 6 > 0) + (g >> 6 == 3);               // 1-3 in the group
    uint8_t w0 = w;
    for (uint8_t k = 0; k < n; k++)
    {
      skyCrystal(a + ((k * w0 * 11) >> 4), w, h, l);
      if (!k) { w = (w * 5) >> 3; h = (h * 9) >> 4; l = -l + (l >> 2); }   // the others: smaller, leaning the other way
    }
    a += w + (w >> 1) + 40 + (rnd8() & 63);
  }
}
#endif
