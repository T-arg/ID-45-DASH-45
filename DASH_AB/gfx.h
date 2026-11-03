#ifndef GFX_H
#define GFX_H

// The whole game is drawn by this file and road.h / model.h: white filled planes, black lines, nothing else.
// Everything writes straight into the Arduboy frame buffer (8 vertical pixels per byte), so planes are filled
// column by column with whole bytes.

#include "globals.h"
#include "sprites.h"

#define SCR_W 128
#define SCR_H 64

static uint8_t *gb;                 // the frame buffer, set once in setup()
static int8_t cTop[SCR_W];          // polygon fill: first and last row of every column
static int8_t cBot[SCR_W];

static inline int8_t  sinA(uint8_t a) { uint8_t i = a & 127; if (i > 64) i = 128 - i; int8_t v = (int8_t)pgm_read_byte(&sinTab[i]); return (a & 128) ? -v : v; }   // quarter wave table
static inline int8_t  cosA(uint8_t a) { return sinA((uint8_t)(a + 64)); }

// fill the column x from row y0 to row y1 (0 <= y0 <= y1 <= 63)
// Masks come from a table (the AVR has no barrel shifter) and the page offset is built from bytes.
static const uint8_t PROGMEM maskLo[8] = { 0xFF, 0xFE, 0xFC, 0xF8, 0xF0, 0xE0, 0xC0, 0x80 };
static const uint8_t PROGMEM maskHi[8] = { 0x01, 0x03, 0x07, 0x0F, 0x1F, 0x3F, 0x7F, 0xFF };

// a column span of pixels set from a pattern byte (bit = y & 7): 0xFF white, 0x00 black, anything else a dither
NOINLINE static void colFillP(uint8_t x, uint8_t y0, uint8_t y1, uint8_t pat)
{
  uint8_t p0 = y0 >> 3, p1 = y1 >> 3;
  uint8_t *p = gb + x + ((uint16_t)(p0 >> 1) << 8) + ((p0 & 1) ? 128 : 0);
  uint8_t m = pgm_read_byte(&maskLo[y0 & 7]), me = pgm_read_byte(&maskHi[y1 & 7]);
  if (p0 == p1) me &= m;
  else
  {
    *p = (*p & ~m) | (pat & m);
    uint8_t mid = p1 - p0 - 1;
    while (mid--) { p += SCR_W; *p = pat; }
    p += SCR_W; m = 0xFF;
  }
  *p = (*p & ~me) | (pat & me);
}
static inline void colFill(uint8_t x, uint8_t y0, uint8_t y1, uint8_t c) { colFillP(x, y0, y1, c ? 0xFF : 0x00); }
static void fillRectB(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c)
{
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > SCR_W) w = SCR_W - x;
  if (y + h > SCR_H) h = SCR_H - y;
  if (w <= 0 || h <= 0) return;
  for (int16_t i = x; i < x + w; i++) colFill(i, y, y + h - 1, c);
}

// fill a polygon whose columns are single spans (convex, or a ribbon), column by column.
// Every edge is walked once, remembering the top and bottom row of each column; then the columns are filled.
// The walk is the hot spot of the whole game, so it works on pointers and 8.8 fixed point in 16 bits.
static int16_t pcMin, pcMax;                                              // the columns the walk below filled in
static bool colsBegin(int16_t xmin, int16_t xmax)                          // start a walk over columns xmin .. xmax (false: all off screen)
{
  if (xmax < 0 || xmin > 127) return false;
  if (xmin < 0) xmin = 0;
  if (xmax > 127) xmax = 127;
  int8_t *pt = cTop + xmin, *pb = cBot + xmin;
  for (uint8_t k = xmax - xmin + 1; k; k--) { *pt++ = 64; *pb++ = -1; }
  pcMin = xmin; pcMax = xmax;
  return true;
}

static void colsEdge(int16_t x0, int16_t y0, int16_t x1, int16_t y1)       // one edge: its top and bottom row in every column it crosses
{
  if (x0 > x1) { int16_t t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
  if (x1 < 0 || x0 > 127) return;
  int16_t dx = x1 - x0;
  if (dx == 0)
  {
    for (uint8_t k = 0; k < 2; k++)
    {
      int16_t y = k ? y1 : y0;
      if (y < -1) y = -1; if (y > 64) y = 64;
      if (y < cTop[x0]) cTop[x0] = y;
      if (y > cBot[x0]) cBot[x0] = y;
    }
    return;
  }
  int16_t dyy = y1 - y0;
  int16_t xa = x0, xb = x1 > 127 ? 127 : x1;
  int8_t *pt, *pb;
  if (y0 >= -127 && y0 <= 127 && y1 >= -127 && y1 <= 127 && dyy >= -127 && dyy <= 127)   // fast: 16 bit
  {
    int16_t dy = (dx <= 128) ? (int16_t)(((int32_t)(int8_t)dyy * (uint16_t)pgm_read_word(&recipTab[dx])) >> 8)   // 8 x 16 bit multiply
                             : (int16_t)((((int32_t)dyy) << 8) / dx);
    int16_t yy = (y0 << 8) + 128;
    if (xa < 0) { yy += (int16_t)((int32_t)dy * -xa); xa = 0; }
    pt = cTop + xa; pb = cBot + xa;
    uint8_t cnt = xb - xa + 1;
    if (y0 >= 0 && y1 <= 63 && y0 <= 63 && y1 >= 0)                    // no clamping needed
      do
      {
        int8_t y = (int8_t)(yy >> 8);
        if (y < *pt) *pt = y;
        if (y > *pb) *pb = y;
        pt++; pb++; yy += dy;
      } while (--cnt);
    else
      do
      {
        int8_t y = (int8_t)(yy >> 8);
        if (y < -1) y = -1; else if (y > 64) y = 64;
        if (y < *pt) *pt = y;
        if (y > *pb) *pb = y;
        pt++; pb++; yy += dy;
      } while (--cnt);
  }
  else                                                                  // steep or far off screen: 32 bit
  {
    int32_t dy = (((int32_t)dyy) << 8) / dx;
    int32_t yy = ((int32_t)y0 << 8) + 128;
    if (xa < 0) { yy += dy * (int32_t)(-xa); xa = 0; }
    pt = cTop + xa; pb = cBot + xa;
    uint8_t cnt = xb - xa + 1;
    do
    {
      int16_t y = (int16_t)(yy >> 8);
      if (y < -1) y = -1; else if (y > 64) y = 64;
      if (y < *pt) *pt = y;
      if (y > *pb) *pb = y;
      pt++; pb++; yy += dy;
    } while (--cnt);
  }
}

static bool polyCols(const int16_t *xs, const int16_t *ys, uint8_t n)
{
  int16_t xmin = 32767, xmax = -32768;
  for (uint8_t i = 0; i < n; i++)
  {
    if (xs[i] < xmin) xmin = xs[i];
    if (xs[i] > xmax) xmax = xs[i];
  }
  if (!colsBegin(xmin, xmax)) return false;
  for (uint8_t i = 0; i < n; i++) { uint8_t j = (i + 1 == n) ? 0 : i + 1; colsEdge(xs[i], ys[i], xs[j], ys[j]); }
  return true;
}

// sh: 0 black .. 4 white, in between dithers (25 / 50 / 75 percent)
static const uint8_t PROGMEM shPat[10] = { 0x00, 0x00, 0x44, 0x11, 0x55, 0xAA, 0xEE, 0xBB, 0xFF, 0xFF };
static void polyFill(const int16_t *xs, const int16_t *ys, uint8_t n, uint8_t sh)
{
  if (!polyCols(xs, ys, n)) return;
  int16_t xmin = pcMin, xmax = pcMax;
  {
    int8_t *pt = cTop + xmin, *pb = cBot + xmin;
    for (int16_t x = xmin; x <= xmax; x++)
    {
      int8_t t = *pt++, b = *pb++;
      if (b < 0 || t > 63) continue;
      if (t < 0) t = 0;
      if (b > 63) b = 63;
      colFillP(x, t, b, pgm_read_byte(&shPat[sh * 2 + (x & 1)]));
    }
  }
}

// Cohen-Sutherland clip against the screen
static inline uint8_t outcode(int16_t x, int16_t y)
{
  uint8_t c = 0;
  if (x < 0) c |= 1; else if (x > 127) c |= 2;
  if (y < 0) c |= 4; else if (y > 63) c |= 8;
  return c;
}

static void line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t c)
{
  if ((uint16_t)(x0 | x1) > 127 || (uint16_t)(y0 | y1) > 63)        // not entirely on screen: clip first
  {
    uint8_t o0 = outcode(x0, y0), o1 = outcode(x1, y1);
    for (uint8_t it = 0; ; it++)
    {
      if (!(o0 | o1)) break;
      if ((o0 & o1) || it > 6) return;
      uint8_t o = o0 ? o0 : o1;
      int32_t dx = x1 - x0, dy = y1 - y0;
      int16_t x, y;
      if      (o & 8) { x = x0 + dx * (63 - y0) / dy; y = 63; }
      else if (o & 4) { x = x0 + dx * (0 - y0) / dy;  y = 0;  }
      else if (o & 2) { y = y0 + dy * (127 - x0) / dx; x = 127; }
      else            { y = y0 + dy * (0 - x0) / dx;   x = 0;   }
      if (o == o0) { x0 = x; y0 = y; o0 = outcode(x, y); }
      else         { x1 = x; y1 = y; o1 = outcode(x, y); }
    }
  }
  if (y0 == y1)                                           // horizontal: the most common stroke
  {
    if (x0 > x1) { int16_t t = x0; x0 = x1; x1 = t; }
    uint8_t *p = gb + (uint16_t)(y0 >> 3) * SCR_W + x0;
    uint8_t m = 1 << (y0 & 7);
    if (c) for (int16_t x = x0; x <= x1; x++) *p++ |= m;
    else   for (int16_t x = x0; x <= x1; x++) *p++ &= ~m;
    return;
  }
  if (x0 == x1) { if (y0 > y1) { int16_t t = y0; y0 = y1; y1 = t; } colFill(x0, y0, y1, c); return; }
  int16_t dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int16_t dy = -abs(y1 - y0);
  bool down = y0 < y1;
  int16_t err = dx + dy;
  uint8_t *p = gb + (uint16_t)(y0 >> 3) * SCR_W + x0;       // p and the bit mask m follow the pixel
  uint8_t m = 1 << (y0 & 7);
  for (;;)
  {
    if (c) *p |= m; else *p &= ~m;
    if (x0 == x1 && y0 == y1) break;
    int16_t e2 = err << 1;
    if (e2 >= dy) { err += dy; x0 += sx; p += sx; }
    if (e2 <= dx)
    {
      err += dx; y0 += down ? 1 : -1;
      if (down) { m <<= 1; if (!m) { m = 1; p += SCR_W; } }
      else      { m >>= 1; if (!m) { m = 0x80; p -= SCR_W; } }
    }
  }
}

// a white line that skips the pixels inside the columns polyCols left in cTop / cBot (what is hidden behind the road)
static void lineMasked(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t xa, int16_t xb)
{
  uint8_t o0 = outcode(x0, y0), o1 = outcode(x1, y1);
  for (uint8_t it = 0; (o0 | o1); it++)
  {
    if ((o0 & o1) || it > 6) return;
    uint8_t o = o0 ? o0 : o1;
    int32_t dx = x1 - x0, dy = y1 - y0;
    int16_t x, y;
    if      (o & 8) { x = x0 + dx * (63 - y0) / dy; y = 63; }
    else if (o & 4) { x = x0 + dx * (0 - y0) / dy;  y = 0;  }
    else if (o & 2) { y = y0 + dy * (127 - x0) / dx; x = 127; }
    else            { y = y0 + dy * (0 - x0) / dx;   x = 0;   }
    if (o == o0) { x0 = x; y0 = y; o0 = outcode(x, y); }
    else         { x1 = x; y1 = y; o1 = outcode(x, y); }
  }
  int16_t dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
  for (;;)
  {
    if (x0 < xa || x0 > xb || y0 < cTop[x0] || y0 > cBot[x0]) gb[(uint16_t)(y0 >> 3) * SCR_W + x0] |= 1 << (y0 & 7);
    if (x0 == x1 && y0 == y1) break;
    int16_t e2 = err << 1;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

static void rectOutline(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c)
{
  line(x, y, x + w - 1, y, c);
  line(x, y + h - 1, x + w - 1, y + h - 1, c);
  line(x, y, x, y + h - 1, c);
  line(x + w - 1, y, x + w - 1, y + h - 1, c);
}

// a polygon with a black outline on white planes
static uint8_t planeInv = 0;     // 1 = black planes with white edges (the rival pods)
static void planeFill(const int16_t *xs, const int16_t *ys, uint8_t n, uint8_t sh = 4)
{
  if (planeInv) sh >>= 1;                                   // the rivals are darker
  polyFill(xs, ys, n, sh);
  for (uint8_t i = 0; i < n; i++)
  {
    uint8_t j = (i + 1 == n) ? 0 : i + 1;
    line(xs[i], ys[i], xs[j], ys[j], sh < 3);               // light faces get a black edge, dark faces a white one
  }
}


// text and numbers are sprites (sprites.h): small 3x5 letters and digits, big 12x20 digits, the menu words ///////////
// col 1 = white letters, col 0 = black letters (on a white plane)
static uint8_t glyphIndex(char c)
{
  if (c >= '0' && c <= '9') return c - '0' + 1;
  if (c >= 'A' && c <= 'Z') return c - 'A' + 11;
  for (uint8_t i = 0; i < 7; i++) if (pgm_read_byte(&SPR_SPECIAL[i]) == c) return 37 + i;
  return 0;
}

// A sprite is: width, height, then the frames; every frame is width columns of 8 pixel pages (Arduboy format).
// mode 0 = overwrite (white and black), 1 = white where the sprite is set, 2 = black where it is set.
NOINLINE static void blit(int16_t x, int16_t y, const uint8_t *bm, uint8_t frame, uint8_t mode)
{
  uint8_t w = pgm_read_byte(bm), h = pgm_read_byte(bm + 1), pages = (h + 7) >> 3;
  const uint8_t *d = bm + 2 + (uint16_t)frame * w * pages;
  for (uint8_t i = 0; i < w; i++)
  {
    int16_t sx = x + i;
    if (sx < 0 || sx > 127) continue;
    for (uint8_t p = 0; p < pages; p++)
    {
      uint8_t img = pgm_read_byte(d + p * w + i), msk = 0xFF;
      if (h - p * 8 < 8) msk = (1 << (h - p * 8)) - 1;                  // the last page of a sprite that is not a multiple of 8 high
      int16_t yy = y + p * 8, pg = yy >> 3;                             // (arithmetic shift: also right for rows above the screen)
      uint8_t sh = yy & 7;
      uint16_t im = (uint16_t)img << sh, mm = (uint16_t)msk << sh;
      for (uint8_t k = 0; k < 2; k++, pg++, im >>= 8, mm >>= 8)
      {
        if (pg < 0 || pg > 7) continue;
        uint8_t *q = gb + pg * SCR_W + sx;
        if (mode == 0) *q = (*q & ~(uint8_t)mm) | (uint8_t)im;
        else if (mode == 1) *q |= (uint8_t)im;
        else *q &= ~(uint8_t)im;
      }
    }
  }
}

static void drawChar(char c, int16_t x, int16_t y, uint8_t col = 1)
{
  blit(x, y, sprFont, glyphIndex(c), col ? 1 : 2);
}

static int16_t textW(const char *s)                      // s in flash
{
  int16_t n = 0;
  while (pgm_read_byte(s++)) n++;
  return n * 4 - 1;
}

static void drawText(const char *s, int16_t x, int16_t y, uint8_t col = 1)   // s in flash: PSTR("...")
{
  for (;;)
  {
    char c = pgm_read_byte(s++);
    if (!c) break;
    drawChar(c, x, y, col);
    x += 4;
  }
}

static void drawTextC(const char *s, int16_t y, uint8_t col = 1)           // centred
{
  drawText(s, (SCR_W - textW(s)) / 2, y, col);
}

static int16_t drawNum(int32_t v, int16_t x, int16_t y, uint8_t col = 1, uint8_t minDigits = 1)
{
  char t[11];
  uint8_t n = 0;
  if (v < 0) v = 0;
  if (v > 65535) v = 65535;
  uint16_t u = (uint16_t)v;
  do { t[n++] = '0' + (u % 10); u /= 10; } while (u || n < minDigits);
  int16_t w = n * 4 - 1;
  while (n) { drawChar(t[--n], x, y, col); x += 4; }
  return w;
}

// big digits (frames 0-9, 10 = G, 11 = O)
static void drawBig(uint8_t frame, int16_t x, int16_t y, uint8_t col = 1)   // frame 0-9 = digits, 10 = G, 11 = O: the small font drawn 4 times as big
{
  uint8_t gi = frame < 10 ? frame + 1 : (frame == 10 ? 17 : 25);
  const uint8_t *d = sprFont + 2 + gi * 3;
  for (uint8_t i = 0; i < 3; i++)
  {
    uint8_t bits = pgm_read_byte(d + i);
    for (uint8_t j = 0; j < 5; j++) if (bits & (1 << j)) fillRectB(x + i * 4, y + j * 4, 4, 4, col);
  }
}

#endif
