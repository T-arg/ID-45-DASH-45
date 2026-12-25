#ifndef GFX_H
#define GFX_H

// The 2D part: one convex polygon filler, one line, rectangles and the stroke font. Screen points are Q2 (4 = one pixel).
// Pixel rule as in the mockup: a pixel is set when its centre is inside the polygon.

#include "globals.h"
#include "fix.h"
#include "font.h"

struct Pt2 { int16_t x, y; };
#ifdef HOSTCOUNT
long cntClip, cntCols, cntPolys, cntLines, cntPix, cntBytes, cntSpires, cntGates, cntText3;
#define CNT(x) (x)
#else
#define CNT(x)
#endif               // a screen point, Q2


static const uint8_t PROGMEM mTop[8] = { 0xFF, 0xFE, 0xFC, 0xF8, 0xF0, 0xE0, 0xC0, 0x80 };   // rows n..7 of a byte
static const uint8_t PROGMEM bitTab[8] = { 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80 };
static const uint8_t PROGMEM mBot[8] = { 0x01, 0x03, 0x07, 0x0F, 0x1F, 0x3F, 0x7F, 0xFF };   // rows 0..n

// a vertical run of pixels in one column, rows y0 .. y1-1
static inline int8_t rowOf(int16_t yq)     // the first row whose centre is at or below yq (Q2), kept in -1 .. 64
{
  int16_t r = (yq + 1) >> 2;                // ceil((yq - 2) / 4)
  if (r < -1) r = -1;
  if (r > SCR_H) r = SCR_H;
  return (int8_t)r;
}

// a convex polygon, n points (Q2), filled white. Two walkers go from the leftmost to the rightmost point,
// one along each side. Between two corners both edges stay the same, so that stretch of columns is a tight loop.
// A walker's y is kept in pixel rows * 256 (offset so that y >> 8 is the first row whose centre is inside).
static const Pt2 *fp;
static int32_t edgeAt(uint8_t i, uint8_t j, int16_t cx, int32_t &st)   // edge i-j: y at column centre cx, and the step per column
{
  const Pt2 &a = fp[i], &b = fp[j];
  int16_t dx = b.x - a.x, dy = b.y - a.y, t = cx - a.x;
  if (dx == 0) st = ((int32_t)dy * 65535) >> 8;                         // a vertical edge: never used for more than one column
  else                                                                    // rows * 256 per column: (dy << 8) / dx
  {
    uint16_t rr = rcp(dx);
    uint8_t n = 14 + rcpE;                                                // (always 6 .. 21: right shifts only)
    st = (int32_t)dy * (rr >> 1);
    if (n >= 8) { st >>= 8; n -= 8; }                                     // (DASH38: a byte at once first)
    st >>= n;
  }
  int32_t y0 = m16(a.y + 1, 64);                                         // (a.y + 1) << 6 (DASH38: the multiply, not a 6 step shift)
  if (st >= -32768 && st <= 32767) return y0 + (m16(t, (int16_t)st) >> 2);   // 16 x 16 multiply
  return y0 + (((int32_t)t * st) >> 2);
}
static int32_t spanA, spanB;
static uint8_t fillInk;                    // polyFill's colour: 0 white, 0xFF black (DASH37: the pods' shadows)
NOINLINE static void fillSpan16(uint8_t *col, uint8_t cnt, int16_t ay, int16_t as, int16_t by, int16_t bs);
static inline int16_t rowClamp(int32_t v) { v >>= 8; return v < -1 ? -1 : (v > 65 ? 65 : (int16_t)v); }
// the rare wide case (walkers beyond 16 bits): clamp both rows per column and let the 16 bit filler draw the one column
NOINLINE static void fillSpan(uint8_t *col, uint8_t cnt, int32_t as, int32_t bs)   // cnt columns from col
{
  int32_t ay = spanA, by = spanB;
  do
  {
    CNT(cntCols++);
    fillSpan16(col++, 1, rowClamp(ay) << 8, 0, rowClamp(by) << 8, 0);
    ay += as; by += bs;
  }
  while (--cnt);
}
// the same with 16 bit walkers (rows * 256 within +-127 rows): the common case, everything stays in registers
NOINLINE static void fillSpan16(uint8_t *col, uint8_t cnt, int16_t ay, int16_t as, int16_t by, int16_t bs)
{
#ifdef __AVR__
  // ATmega32u4 assembly (AVR enhanced core: MUL, LPM Z, signed branches). Per column: rows = high bytes of the walkers,
  // sort and clamp them to 0..64, then OR the column bytes: a top mask, full 0xFF bytes, a bottom mask.
  // X (r26:r27) walks down the column, Z (r30:r31) reads the masks from flash.
  uint8_t y0, y1, t, m, mb;
  asm volatile(
    "1:                     \n\t"
    "mov  %[y0], %B[ay]     \n\t"   // y0, y1 = the rows of both walkers in this column
    "mov  %[y1], %B[by]     \n\t"
    "add  %A[ay], %A[as]    \n\t"   // step both walkers to the next column
    "adc  %B[ay], %B[as]    \n\t"
    "add  %A[by], %A[bs]    \n\t"
    "adc  %B[by], %B[bs]    \n\t"
    "cp   %[y0], %[y1]      \n\t"   // y0 must be the upper one (signed compare)
    "brlt 2f                \n\t"
    "mov  %[t], %[y0]       \n\t"
    "mov  %[y0], %[y1]      \n\t"
    "mov  %[y1], %[t]       \n\t"
    "2:                     \n\t"
    "sbrc %[y0], 7          \n\t"   // above the screen: start at row 0
    "clr  %[y0]             \n\t"
    "cpi  %[y1], 65         \n\t"   // below the screen: stop at row 64
    "brlt 3f                \n\t"
    "ldi  %[y1], 64         \n\t"
    "3:                     \n\t"
    "cp   %[y0], %[y1]      \n\t"   // nothing to fill in this column
    "brlt 4f                \n\t"
    "rjmp 9f                \n\t"
    "4:                     \n\t"
    "dec  %[y1]             \n\t"   // y1 = the last row
    "mov  %[t], %[y0]       \n\t"   // X = col + (y0 / 8) * 128
    "andi %[t], 0x38        \n\t"
    "ldi  %[m], 16          \n\t"
    "mul  %[t], %[m]        \n\t"
    "movw r26, r0           \n\t"
    "clr  __zero_reg__      \n\t"
    "add  r26, %A[col]      \n\t"
    "adc  r27, %B[col]      \n\t"
    "mov  %[t], %[y0]       \n\t"   // m = mTop[y0 & 7]
    "andi %[t], 7           \n\t"
    "ldi  r30, lo8(%[mtop]) \n\t"
    "ldi  r31, hi8(%[mtop]) \n\t"
    "add  r30, %[t]         \n\t"
    "adc  r31, __zero_reg__ \n\t"
    "lpm  %[m], Z           \n\t"
    "mov  %[t], %[y1]       \n\t"   // mb = mBot[y1 & 7]
    "andi %[t], 7           \n\t"
    "ldi  r30, lo8(%[mbot]) \n\t"
    "ldi  r31, hi8(%[mbot]) \n\t"
    "add  r30, %[t]         \n\t"
    "adc  r31, __zero_reg__ \n\t"
    "lpm  %[mb], Z          \n\t"
    "lsr  %[y1]             \n\t"   // y1 = pages between: (y1 >> 3) - (y0 >> 3)
    "lsr  %[y1]             \n\t"
    "lsr  %[y1]             \n\t"
    "lsr  %[y0]             \n\t"
    "lsr  %[y0]             \n\t"
    "lsr  %[y0]             \n\t"
    "sub  %[y1], %[y0]      \n\t"
    "brne 5f                \n\t"
    "and  %[m], %[mb]       \n\t"   // one byte: both masks
    "ld   %[t], X           \n\t"
    "or   %[t], %[m]        \n\t"
    "and  %[m], %[ink]      \n\t"   // (black: (t | m) ^ m = t & ~m)
    "eor  %[t], %[m]        \n\t"
    "st   X, %[t]           \n\t"
    "rjmp 9f                \n\t"
    "5:                     \n\t"
    "ld   %[t], X           \n\t"   // first byte: the top mask
    "or   %[t], %[m]        \n\t"
    "and  %[m], %[ink]      \n\t"
    "eor  %[t], %[m]        \n\t"
    "st   X, %[t]           \n\t"
    "mov  %[m], %[ink]      \n\t"   // full bytes: 0xFF white, 0 black
    "com  %[m]              \n\t"
    "6:                     \n\t"
    "subi r26, 0x80         \n\t"   // X += 128: the next page
    "sbci r27, 0xFF         \n\t"
    "dec  %[y1]             \n\t"
    "breq 7f                \n\t"
    "st   X, %[m]           \n\t"   // full bytes
    "rjmp 6b                \n\t"
    "7:                     \n\t"
    "ld   %[t], X           \n\t"   // last byte: the bottom mask
    "or   %[t], %[mb]       \n\t"
    "and  %[mb], %[ink]     \n\t"
    "eor  %[t], %[mb]       \n\t"
    "st   X, %[t]           \n\t"
    "9:                     \n\t"
    "ldi  %[t], 1           \n\t"   // the next column
    "add  %A[col], %[t]     \n\t"
    "adc  %B[col], __zero_reg__ \n\t"
    "dec  %[cnt]            \n\t"
    "breq 8f                \n\t"
    "rjmp 1b                \n\t"
    "8:                     \n\t"
    : [ay] "+r" (ay), [by] "+r" (by), [col] "+r" (col), [cnt] "+r" (cnt),
      [y0] "=&d" (y0), [y1] "=&d" (y1), [t] "=&d" (t), [m] "=&d" (m), [mb] "=&r" (mb)
    : [as] "r" (as), [bs] "r" (bs), [ink] "r" (fillInk), [mtop] "i" (mTop), [mbot] "i" (mBot)
    : "r0", "r26", "r27", "r30", "r31", "memory");
#else
  do
  {
    CNT(cntCols++);
    int8_t y0 = (int8_t)((uint16_t)ay >> 8), y1 = (int8_t)((uint16_t)by >> 8);
    ay += as; by += bs;
    if (y0 > y1) { int8_t t = y0; y0 = y1; y1 = t; }
    if (y0 < 0) y0 = 0;
    if (y1 > SCR_H) y1 = SCR_H;
    if (y0 < y1)
    {
      uint8_t a = (uint8_t)y0, b = (uint8_t)(y1 - 1);
      uint8_t *q = col + ((uint16_t)(a & 0x38) << 4);
      uint8_t m = pgm_read_byte(&mTop[a & 7]), mb = pgm_read_byte(&mBot[b & 7]);
      uint8_t k = (b >> 3) - (a >> 3);
      uint8_t f = fillInk;                                      // (black: (b | m) ^ m)
      if (!k) { m &= mb; *q = (*q | m) ^ (m & f); }
      else
      {
        *q = (*q | m) ^ (m & f);
        while (--k) { q += SCR_W; *q = ~f; }
        q[SCR_W] = (q[SCR_W] | mb) ^ (mb & f);
      }
    }
    col++;
  }
  while (--cnt);
#endif
}
static inline bool fits16(int32_t v) { return v >= -32000 && v <= 32000; }

NOINLINE static void polyFill(const Pt2 *p, uint8_t n)
{
  uint8_t lo = 0, hi = 0;
  for (uint8_t i = 1; i < n; i++) { if (p[i].x < p[lo].x) lo = i; if (p[i].x > p[hi].x) hi = i; }
  int16_t c0 = (p[lo].x + 1) >> 2, c1 = ((p[hi].x + 1) >> 2) - 1;    // columns whose centre is inside the polygon's x range
  if (c0 < 0) c0 = 0;
  if (c1 > SCR_W - 1) c1 = SCR_W - 1;
  if (c0 > c1) return;
  fp = p;
  CNT(cntPolys++);
  int16_t cx = c0 * 4 + 2;
  uint8_t ai = lo, aj = lo + 1 == n ? 0 : lo + 1, bi = lo, bj = lo ? lo - 1 : n - 1;
  uint8_t *col = gb + c0;
  int16_t x = c0;
  for (;;)
  {
    while (p[aj].x <= cx) { ai = aj; aj = aj + 1 == n ? 0 : aj + 1; }
    while (p[bj].x <= cx) { bi = bj; bj = bj ? bj - 1 : n - 1; }
    int32_t as, bs;
    spanA = edgeAt(ai, aj, cx, as); spanB = edgeAt(bi, bj, cx, bs);
    int16_t end = p[aj].x < p[bj].x ? p[aj].x : p[bj].x;      // the next corner
    int16_t last = ((end + 1) >> 2) - 1;                        // the last column before it
    if (last > c1) last = c1;
    uint8_t cnt = (uint8_t)(last - x + 1);
    int32_t ae = spanA + as * (cnt - 1), be = spanB + bs * (cnt - 1);    // where the walkers end
    if (fits16(spanA) && fits16(spanB) && fits16(ae) && fits16(be) && fits16(as) && fits16(bs))
      fillSpan16(col, cnt, (int16_t)spanA, (int16_t)as, (int16_t)spanB, (int16_t)bs);
    else fillSpan(col, cnt, as, bs);
    x += cnt; col += cnt;
    if (x > c1) break;
    cx = x * 4 + 2;
  }
}

// ---- the road: an even-odd edge fill ----
// Every edge of the road outline flips the rest of each column it crosses (from its row down to the bottom of the
// screen), so the pixels inside the outline end up set. The outline is a few long edges instead of many road pieces:
// each screen column is touched a few times instead of once per piece. It needs a clean frame buffer: draw it first.
static Pt2 ep[2];
NOINLINE static void xorEdge(Pt2 a, Pt2 b)
{
  if (a.x == b.x) return;
  if (a.y >= SCR_H * 4 && b.y >= SCR_H * 4) return;              // all below the screen: nothing to flip
  if (a.x > b.x) { Pt2 t = a; a = b; b = t; }
  int16_t c0 = (a.x + 1) >> 2, c1 = ((b.x + 1) >> 2) - 1;
  if (c0 < 0) c0 = 0;
  if (c1 > SCR_W - 1) c1 = SCR_W - 1;
  if (c0 > c1) return;
  ep[0] = a; ep[1] = b; fp = ep;
  int32_t st;
  int32_t y = edgeAt(0, 1, c0 * 4 + 2, st);
  uint8_t *col = gb + c0;
#ifdef __AVR__
  // ATmega32u4 assembly (DASH37: the road fill was the biggest single cost of a frame). Per column: the row v of the
  // edge (0 above the screen, none below it), then the byte there from row v down and every byte under it flipped.
  uint8_t n = c1 - c0 + 1, v, t, m;
  asm volatile(
    "1:                     \n\t"
    "clr  %[v]              \n\t"   // above the screen: row 0
    "sbrc %D[y], 7          \n\t"
    "rjmp 3f                \n\t"
    "mov  %[t], %C[y]       \n\t"   // 256 rows down or more: below the screen
    "or   %[t], %D[y]       \n\t"
    "brne 9f                \n\t"
    "mov  %[v], %B[y]       \n\t"
    "cpi  %[v], 64          \n\t"
    "brsh 9f                \n\t"
    "3:                     \n\t"
    "mov  %[t], %[v]        \n\t"   // X = col + (v / 8) * 128
    "andi %[t], 0x38        \n\t"
    "ldi  %[m], 16          \n\t"
    "mul  %[t], %[m]        \n\t"
    "movw r26, r0           \n\t"
    "clr  __zero_reg__      \n\t"
    "add  r26, %A[col]      \n\t"
    "adc  r27, %B[col]      \n\t"
    "mov  %[t], %[v]        \n\t"   // the first byte: rows v & 7 .. 7 flipped (mTop)
    "andi %[t], 7           \n\t"
    "ldi  r30, lo8(%[mtop]) \n\t"
    "ldi  r31, hi8(%[mtop]) \n\t"
    "add  r30, %[t]         \n\t"
    "adc  r31, __zero_reg__ \n\t"
    "lpm  %[m], Z           \n\t"
    "ld   %[t], X           \n\t"
    "eor  %[t], %[m]        \n\t"
    "st   X, %[t]           \n\t"
    "lsr  %[v]              \n\t"   // then 7 - v / 8 whole bytes
    "lsr  %[v]              \n\t"
    "lsr  %[v]              \n\t"
    "ldi  %[m], 7           \n\t"
    "sub  %[m], %[v]        \n\t"
    "breq 9f                \n\t"
    "4:                     \n\t"
    "subi r26, 0x80         \n\t"   // X += 128
    "sbci r27, 0xFF         \n\t"
    "ld   %[t], X           \n\t"
    "com  %[t]              \n\t"
    "st   X, %[t]           \n\t"
    "dec  %[m]              \n\t"
    "brne 4b                \n\t"
    "9:                     \n\t"
    "add  %A[y], %A[st]     \n\t"   // the next column
    "adc  %B[y], %B[st]     \n\t"
    "adc  %C[y], %C[st]     \n\t"
    "adc  %D[y], %D[st]     \n\t"
    "subi %A[col], 0xFF     \n\t"
    "sbci %B[col], 0xFF     \n\t"
    "dec  %[n]              \n\t"
    "brne 1b                \n\t"
    : [y] "+r" (y), [col] "+d" (col), [n] "+r" (n), [v] "=&d" (v), [t] "=&d" (t), [m] "=&d" (m)
    : [st] "r" (st), [mtop] "i" (mTop)
    : "r26", "r27", "r30", "r31", "memory");
#else
  for (int16_t c = c0; c <= c1; c++, y += st, col++)
  {
    int16_t v = (int16_t)(y >> 8);
    if (y < 0) v = 0;
    if (v >= SCR_H) continue;
    uint8_t *q = col + ((uint16_t)(v & 0x38) << 4);
    *q ^= pgm_read_byte(&mTop[v & 7]);
    for (uint8_t k = 7 - (v >> 3); k; k--) { q += SCR_W; *q ^= 0xFF; }
  }
#endif
}

// a black shape on white (or white on black): xorEdge over every edge flips the inside
NOINLINE static void xorPoly(const Pt2 *q, uint8_t n) { for (uint8_t k = 0; k < n; k++) xorEdge(q[k], q[k + 1 == n ? 0 : k + 1]); }

// ---- a pre-rendered sprite: per column a mask and a picture (white inside, black lines), 1 to 3 bytes each ----
// the anchor lands on pixel (ax, ay); shear (rows per column, Q8) tilts the sprite about its anchor column


static inline void pset(int16_t x, int16_t y, uint8_t c)
{
  if ((uint16_t)x >= SCR_W || (uint16_t)y >= SCR_H) return;
  uint8_t *p = gb + (uint16_t)(y >> 3) * SCR_W + x, m = 1 << (y & 7);
  if (c) *p |= m; else *p &= ~m;
}

// the pixels of a line: p / m = the first pixel's byte and bit, dx / dy = its size (dx: always to the right),
// down = y grows, c = colour. Bresenham with an 8 bit error term.
static inline __attribute__((always_inline)) void linePix(uint8_t *p, uint8_t m, uint8_t dx, uint8_t dy, bool down, uint8_t c)
{
  // one loop for both kinds of line: every pixel takes a step along the long side (the major step) and, when the
  // error runs out, one along the short side. Bit 0 of fl: the long side is across (x), bit 1: y grows.
  uint8_t fl = (dx >= dy) | (down << 1), dmaj = dx, dmin = dy;
  if (!(fl & 1)) { dmaj = dy; dmin = dx; }
#ifdef __AVR__
  // ATmega32u4 assembly. X (r26:r27) is the byte pointer, m the bit in it. Colour 1 = OR, 0 = AND NOT, 2 = XOR, done
  // as ops: bit 0 OR, bit 1 XOR (AND NOT = OR then XOR), so no jumps per pixel. DASH38: one loop per long side.
  uint8_t t, err = dmaj >> 1, n = dmaj + 1, ops = c == 1 ? 1 : c == 2 ? 2 : 3;
  asm volatile(
    "sbrs %[fl], 0      \n\t"
    "rjmp 2f            \n\t"
    "1:                 \n\t"   // long side across: every pixel one column to the right, now and then a row
    "ld   %[t], X       \n\t"
    "sbrc %[o], 0       \n\t"
    "or   %[t], %[m]    \n\t"
    "sbrc %[o], 1       \n\t"
    "eor  %[t], %[m]    \n\t"
    "st   X, %[t]       \n\t"
    "adiw r26, 1        \n\t"
    "sub  %[e], %[dn]   \n\t"
    "brpl 6f            \n\t"
    "add  %[e], %[dj]   \n\t"
    "sbrs %[fl], 1      \n\t"
    "rjmp 4f            \n\t"
    "lsl  %[m]          \n\t"   // one row down
    "brne 6f            \n\t"
    "ldi  %[m], 1       \n\t"
    "subi r26, 0x80     \n\t"   // X += 128
    "sbci r27, 0xFF     \n\t"
    "rjmp 6f            \n\t"
    "4:                 \n\t"   // one row up
    "lsr  %[m]          \n\t"
    "brne 6f            \n\t"
    "ldi  %[m], 0x80    \n\t"
    "subi r26, 0x80     \n\t"   // X -= 128
    "sbci r27, 0x00     \n\t"
    "6:                 \n\t"
    "dec  %[n]          \n\t"
    "brne 1b            \n\t"
    "rjmp 9f            \n\t"
    "2:                 \n\t"   // long side up / down: every pixel one row, now and then a column to the right
    "ld   %[t], X       \n\t"
    "sbrc %[o], 0       \n\t"
    "or   %[t], %[m]    \n\t"
    "sbrc %[o], 1       \n\t"
    "eor  %[t], %[m]    \n\t"
    "st   X, %[t]       \n\t"
    "sbrs %[fl], 1      \n\t"
    "rjmp 3f            \n\t"
    "lsl  %[m]          \n\t"
    "brne 5f            \n\t"
    "ldi  %[m], 1       \n\t"
    "subi r26, 0x80     \n\t"
    "sbci r27, 0xFF     \n\t"
    "rjmp 5f            \n\t"
    "3:                 \n\t"
    "lsr  %[m]          \n\t"
    "brne 5f            \n\t"
    "ldi  %[m], 0x80    \n\t"
    "subi r26, 0x80     \n\t"
    "sbci r27, 0x00     \n\t"
    "5:                 \n\t"
    "sub  %[e], %[dn]   \n\t"
    "brpl 7f            \n\t"
    "add  %[e], %[dj]   \n\t"
    "adiw r26, 1        \n\t"
    "7:                 \n\t"
    "dec  %[n]          \n\t"
    "brne 2b            \n\t"
    "9:                 \n\t"
    : [m] "+d" (m), [e] "+r" (err), [n] "+r" (n), [t] "=&r" (t), "+x" (p)
    : [dj] "r" (dmaj), [dn] "r" (dmin), [fl] "r" (fl), [o] "r" (ops)
    : "memory");
#else
  int8_t err = dmaj >> 1;
  for (uint8_t n = dmaj + 1; n; n--)
  {
    if (c & 2) *p ^= m; else if (c) *p |= m; else *p &= ~m;
    bool minor = false;
    if (fl & 1) { p++; err -= dmin; if (err < 0) { err += dmaj; minor = true; } }
    if (!(fl & 1) || minor)
    { if (fl & 2) { m <<= 1; if (!m) { m = 1; p += SCR_W; } } else { m >>= 1; if (!m) { m = 0x80; p -= SCR_W; } } }
    if (!(fl & 1)) { err -= dmin; if (err < 0) { err += dmaj; p++; } }
  }
#endif
}

// a line between two pixels that are both on the screen
NOINLINE static void linePx(uint8_t ax, uint8_t ay, uint8_t bx, uint8_t by, uint8_t c)
{
  if (ax > bx) { uint8_t t = ax; ax = bx; bx = t; t = ay; ay = by; by = t; }   // always left to right
  uint8_t dx = bx - ax, dy;
  bool down = by >= ay;
  dy = down ? by - ay : ay - by;
  uint8_t *p = gb + ((uint16_t)(ay & 0x38) << 4) + ax, m = pgm_read_byte(&bitTab[ay & 7]);
  CNT(cntLines++);
  linePix(p, m, dx, dy, down, c);
}
#define QL (-2)                            // the screen edges in Q2: every rounded pixel lands inside
#define QR (SCR_W * 4 - 3)
#define QT (-2)
#define QB (SCR_H * 4 - 3)
// a + d * n / m (32 bit in between): where a line crosses a screen edge
// (DASH38: the crossing lies between the ends, so |n| <= |m| and the quotient fits 16 bits: a 16 step division
// instead of the library's 32 step one; truncated towards 0 like the C division)
NOINLINE static int16_t clipAt(int16_t a, int16_t d, int16_t n, int16_t m)
{
  int32_t v = (int32_t)d * n;
  bool neg = (v < 0) != (m < 0);
  uint32_t u = v < 0 ? -v : v;
  uint16_t dv = m < 0 ? -m : m, hi = u >> 16, lo = (uint16_t)u, q;
#ifdef __AVR__
  uint8_t i = 16;
  asm(
    "1:                \n\t"
    "lsl  %A[lo]       \n\t"   // remainder:dividend one bit up
    "rol  %B[lo]       \n\t"
    "rol  %A[hi]       \n\t"
    "rol  %B[hi]       \n\t"
    "brcs 2f           \n\t"   // (a 17th bit: it is more than the divisor)
    "cp   %A[hi], %A[dv] \n\t"
    "cpc  %B[hi], %B[dv] \n\t"
    "brcs 3f           \n\t"   // (carry set: smaller, the quotient bit is 0 after the com below)
    "2:                \n\t"
    "sub  %A[hi], %A[dv] \n\t"
    "sbc  %B[hi], %B[dv] \n\t"
    "clc               \n\t"
    "3:                \n\t"
    "rol  %A[q]        \n\t"   // the inverted quotient bit in
    "rol  %B[q]        \n\t"
    "dec  %[i]         \n\t"
    "brne 1b           \n\t"
    "com  %A[q]        \n\t"
    "com  %B[q]        \n\t"
    : [hi] "+r" (hi), [lo] "+r" (lo), [q] "=&r" (q), [i] "+r" (i) : [dv] "r" (dv));
#else
  q = 0;
  for (uint8_t i = 16; i; i--)
  {
    bool c = hi & 0x8000;
    hi = (hi << 1) | (lo >> 15); lo <<= 1; q <<= 1;
    if (c || hi >= dv) { hi -= dv; q |= 1; }
  }
#endif
  return a + (int16_t)(neg ? -q : q);
}
// a line that (partly) leaves the screen: Cohen-Sutherland clipping first
static void lineClip(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t c)
{
  const int16_t L = QL, R = QR, T = QT, B = QB;
  for (uint8_t k = 0; ; k++)                                    // Cohen-Sutherland
  {
    uint8_t o0 = (x0 < L) | ((x0 > R) << 1) | ((y0 < T) << 2) | ((y0 > B) << 3);
    uint8_t o1 = (x1 < L) | ((x1 > R) << 1) | ((y1 < T) << 2) | ((y1 > B) << 3);
    if (!(o0 | o1)) break;
    if ((o0 & o1) || k == 4) return;
    uint8_t o = o0 ? o0 : o1;
    CNT(cntClip++);
    int16_t nx, ny;
    if (o & 3) { nx = o & 1 ? L : R; ny = clipAt(y0, y1 - y0, nx - x0, x1 - x0); }
    else       { ny = o & 4 ? T : B; nx = clipAt(x0, x1 - x0, ny - y0, y1 - y0); }
    if (o == o0) { x0 = nx; y0 = ny; } else { x1 = nx; y1 = ny; }
  }
  linePx((uint16_t)(x0 + 2) >> 2, (uint16_t)(y0 + 2) >> 2, (uint16_t)(x1 + 2) >> 2, (uint16_t)(y1 + 2) >> 2, c);
}
// a line between two screen points (Q2), clipped to the screen, rounded to pixels
NOINLINE static void lineQ(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t c)
{
  if ((uint16_t)(x0 - QL) <= (uint16_t)(QR - QL) && (uint16_t)(x1 - QL) <= (uint16_t)(QR - QL) &&
      (uint16_t)(y0 - QT) <= (uint16_t)(QB - QT) && (uint16_t)(y1 - QT) <= (uint16_t)(QB - QT))   // all on the screen
    linePx((uint16_t)(x0 + 2) >> 2, (uint16_t)(y0 + 2) >> 2, (uint16_t)(x1 + 2) >> 2, (uint16_t)(y1 + 2) >> 2, c);
  else lineClip(x0, y0, x1, y1, c);
}
static inline void line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t c) { lineQ(x0 * 4, y0 * 4, x1 * 4, y1 * 4, c); }

// a box of pixels set (c 1) or cleared (c 0), on the screen (DASH40: rect, colFill and the HUD's dot in one): per byte
// row at once, with the masks of its first and last row
NOINLINE static void rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t c)
{
  for (uint8_t y1 = y + h - 1; h && y <= y1; )
  {
    uint8_t last = (y | 7) < y1 ? (y | 7) : y1;
    uint8_t *p = gb + ((uint16_t)(y >> 3) << 7) + x, m = pgm_read_byte(&mTop[y & 7]) & pgm_read_byte(&mBot[last & 7]);
    for (uint8_t i = w; i; i--, p++) *p = c ? *p | m : *p & ~m;
    y = last + 1;
  }
}
#define dot(x, y, w, h) rect(x, y, w, h, 1)
// a white frame with a black inside (all the HUD's frames sit on black boxes)
static void rectO(int16_t x, int16_t y, int16_t w, int16_t h) { rect(x, y, w, h, 1); rect(x + 1, y + 1, w - 2, h - 2, 0); }

// 2D text, 4 pixels per character, s in flash (or RAM when ram is true). The glyphs are the stroke font drawn once (fontBits).
NOINLINE static void text(const char *s, int16_t x, int16_t y, uint8_t c, bool ram = false)
{
  for (;;)
  {
    char ch = ram ? *s : (char)pgm_read_byte(s);
    s++;
    if (!ch) break;
    uint8_t gi = 0;
    for (uint8_t i = 0; ; i++) { char g = pgm_read_byte(&fontChars[i]); if (!g) break; if (g == ch) { gi = i; break; } }
    for (uint8_t k = 0; k < 3; k++)
    {
      int16_t cx = x + k;
      if ((uint16_t)cx >= SCR_W) continue;
      uint16_t bits = (uint16_t)pgm_read_byte(&fontBits[gi * 3 + k]) << (y & 7);
      uint8_t *p = gb + (uint16_t)(y >> 3) * SCR_W + cx;
      for (uint8_t q = 0; q < 2; q++, p += SCR_W, bits >>= 8)
        if ((uint8_t)((y >> 3) + q) < 8) { if (c) *p |= (uint8_t)bits; else *p &= ~(uint8_t)bits; }
    }
    x += 4;
  }
}

static char numBuf[6];
NOINLINE static char *numStr(uint16_t v)                                  // a number as text, in numBuf
{
  char *p = numBuf + 5;
  *p = 0;
  do { *--p = '0' + v % 10; v /= 10; } while (v);
  return p;
}

#endif
