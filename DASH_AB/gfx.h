#ifndef GFX_H
#define GFX_H

// The whole game is drawn by this file and road.h / model.h: white filled planes, black lines, nothing else.
// Everything writes straight into the Arduboy frame buffer (8 vertical pixels per byte), so planes are filled
// column by column with whole bytes.

#include "globals.h"

#define SCR_W 128
#define SCR_H 64

static uint8_t *gb;                 // the frame buffer, set once in setup()
static int8_t cTop[SCR_W];          // polygon fill: first and last row of every column
static int8_t cBot[SCR_W];

static inline uint8_t sin8(uint8_t a) { return (uint8_t)pgm_read_byte(&sinTab[a]); }
static inline int8_t  sinA(uint8_t a) { return (int8_t)pgm_read_byte(&sinTab[a]); }
static inline int8_t  cosA(uint8_t a) { return (int8_t)pgm_read_byte(&sinTab[(uint8_t)(a + 64)]); }

// fill the column x from row y0 to row y1 (0 <= y0 <= y1 <= 63)
// Masks come from a table (the AVR has no barrel shifter) and the page offset is built from bytes.
static const uint8_t PROGMEM maskLo[8] = { 0xFF, 0xFE, 0xFC, 0xF8, 0xF0, 0xE0, 0xC0, 0x80 };
static const uint8_t PROGMEM maskHi[8] = { 0x01, 0x03, 0x07, 0x0F, 0x1F, 0x3F, 0x7F, 0xFF };

static inline void colFill(uint8_t x, uint8_t y0, uint8_t y1, uint8_t c)
{
  uint8_t p0 = y0 >> 3, p1 = y1 >> 3;
  uint8_t *p = gb + x + ((uint16_t)(p0 >> 1) << 8) + ((p0 & 1) ? 128 : 0);
  uint8_t m0 = pgm_read_byte(&maskLo[y0 & 7]);
  uint8_t m1 = pgm_read_byte(&maskHi[y1 & 7]);
  if (p0 == p1)
  {
    uint8_t m = m0 & m1;
    if (c) *p |= m; else *p &= ~m;
    return;
  }
  uint8_t mid = p1 - p0 - 1;
  if (c)
  {
    *p |= m0;
    while (mid--) { p += SCR_W; *p = 0xFF; }
    p += SCR_W; *p |= m1;
  }
  else
  {
    *p &= ~m0;
    while (mid--) { p += SCR_W; *p = 0x00; }
    p += SCR_W; *p &= ~m1;
  }
}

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
static void polyFill(const int16_t *xs, const int16_t *ys, uint8_t n, uint8_t c)
{
  int16_t xmin = 32767, xmax = -32768;
  for (uint8_t i = 0; i < n; i++)
  {
    if (xs[i] < xmin) xmin = xs[i];
    if (xs[i] > xmax) xmax = xs[i];
  }
  if (xmax < 0 || xmin > 127) return;
  if (xmin < 0) xmin = 0;
  if (xmax > 127) xmax = 127;
  {
    int8_t *pt = cTop + xmin, *pb = cBot + xmin;
    for (uint8_t k = xmax - xmin + 1; k; k--) { *pt++ = 64; *pb++ = -1; }
  }

  for (uint8_t i = 0; i < n; i++)
  {
    uint8_t j = (i + 1 == n) ? 0 : i + 1;
    int16_t x0 = xs[i], y0 = ys[i], x1 = xs[j], y1 = ys[j];
    if (x0 > x1) { int16_t t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    if (x1 < 0 || x0 > 127) continue;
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
      continue;
    }
    int16_t dyy = y1 - y0;
    int16_t xa = x0, xb = x1 > 127 ? 127 : x1;
    int8_t *pt, *pb;
    if (y0 >= -127 && y0 <= 127 && y1 >= -127 && y1 <= 127 && dyy >= -127 && dyy <= 127)   // fast: 16 bit
    {
      int16_t dy = (dx <= 128) ? (int16_t)(((int32_t)(int8_t)dyy * (uint16_t)pgm_read_word(&recipTab[dx])) >> 8)   // 8 x 16 bit multiply
                               : (int16_t)((((int32_t)dyy) << 8) / dx);
      int16_t yy = (y0 << 8) + 128;
      if (xa < 0) { yy += dy * -xa; xa = 0; }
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
  {
    int8_t *pt = cTop + xmin, *pb = cBot + xmin;
    for (int16_t x = xmin; x <= xmax; x++)
    {
      int8_t t = *pt++, b = *pb++;
      if (b < 0 || t > 63) continue;
      if (t < 0) t = 0;
      if (b > 63) b = 63;
      colFill(x, t, b, c);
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

static void rectOutline(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c)
{
  line(x, y, x + w - 1, y, c);
  line(x, y + h - 1, x + w - 1, y + h - 1, c);
  line(x, y, x, y + h - 1, c);
  line(x + w - 1, y, x + w - 1, y + h - 1, c);
}

// a polygon with a black outline on white planes
static uint8_t planeInv = 0;     // 1 = black planes with white edges (the rival pods)
static void planeFill(const int16_t *xs, const int16_t *ys, uint8_t n)
{
  polyFill(xs, ys, n, planeInv ? 0 : 1);
  for (uint8_t i = 0; i < n; i++)
  {
    uint8_t j = (i + 1 == n) ? 0 : i + 1;
    line(xs[i], ys[i], xs[j], ys[j], planeInv);
  }
}

// text: 3x5 stroke font, drawn with lines ///////////////////////////////////

static uint8_t glyphIndex(char c)
{
  if (c >= '0' && c <= '9') return c - '0' + 1;
  if (c >= 'A' && c <= 'Z') return c - 'A' + 11;
  for (uint8_t i = 0; i < 7; i++) if (pgm_read_byte(&fontSpecial[i]) == c) return 37 + i;
  return 0;
}

static void drawChar(char c, int16_t x, int16_t y, uint8_t sc, uint8_t col, bool bold)
{
  const uint8_t *p = fontData + pgm_read_word(&fontOffs[glyphIndex(c)]);
  int16_t lx = 0, ly = 0;
  for (;;)
  {
    uint8_t b = pgm_read_byte(p++);
    if (b == 0xFF) break;
    int16_t gx = x + ((b >> 3) & 3) * sc, gy = y + (b & 7) * sc;
    if (!(b & 0x80))
    {
      line(lx, ly, gx, gy, col);
      if (bold) line(lx + 1, ly, gx + 1, gy, col);
    }
    else if (bold) line(gx + 1, gy, gx + 1, gy, col);
    lx = gx; ly = gy;
  }
}

static int16_t textW(const char *s, uint8_t sc)         // s in flash
{
  int16_t n = 0;
  while (pgm_read_byte(s++)) n++;
  return n * 4 * sc - sc;
}

static void drawText(const char *s, int16_t x, int16_t y, uint8_t sc, uint8_t col, bool bold = false)   // s in flash: PSTR("...")
{
  char c;
  while ((c = pgm_read_byte(s++)))
  {
    drawChar(c, x, y, sc, col, bold);
    x += 4 * sc;
  }
}

static void drawTextC(const char *s, int16_t y, uint8_t sc, uint8_t col, bool bold = false)           // centred
{
  drawText(s, (SCR_W - textW(s, sc)) / 2, y, sc, col, bold);
}

static int16_t drawNum(int32_t v, int16_t x, int16_t y, uint8_t sc, uint8_t col, uint8_t minDigits = 1, bool bold = false)
{
  char t[11];
  uint8_t n = 0;
  if (v < 0) v = 0;
  if (v > 65535) v = 65535;
  uint16_t u = (uint16_t)v;
  do { t[n++] = '0' + (u % 10); u /= 10; } while (u || n < minDigits);
  int16_t w = n * 4 * sc - sc;
  while (n) { drawChar(t[--n], x, y, sc, col, bold); x += 4 * sc; }
  return w;
}

#endif
