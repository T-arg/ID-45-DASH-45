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
static inline void colFill(uint8_t x, uint8_t y0, uint8_t y1, uint8_t c)
{
  uint8_t p0 = y0 >> 3, p1 = y1 >> 3;
  uint8_t *p = gb + (uint16_t)p0 * SCR_W + x;
  uint8_t m0 = (uint8_t)(0xFF << (y0 & 7));
  uint8_t m1 = (uint8_t)(0xFF >> (7 - (y1 & 7)));
  if (p0 == p1)
  {
    uint8_t m = m0 & m1;
    if (c) *p |= m; else *p &= ~m;
    return;
  }
  if (c) *p |= m0; else *p &= ~m0;
  for (uint8_t i = p0 + 1; i < p1; i++)
  {
    p += SCR_W;
    *p = c ? 0xFF : 0x00;
  }
  p += SCR_W;
  if (c) *p |= m1; else *p &= ~m1;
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

static inline void upd(int16_t x, int16_t y)
{
  if (y < -1) y = -1;
  if (y > 64) y = 64;
  if (y < cTop[x]) cTop[x] = y;
  if (y > cBot[x]) cBot[x] = y;
}

// fill a convex polygon (up to 8 corners)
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
  for (int16_t x = xmin; x <= xmax; x++) { cTop[x] = 64; cBot[x] = -1; }

  for (uint8_t i = 0; i < n; i++)
  {
    uint8_t j = (i + 1 == n) ? 0 : i + 1;
    int16_t x0 = xs[i], y0 = ys[i], x1 = xs[j], y1 = ys[j];
    if (x0 > x1) { int16_t t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    if (x1 < 0 || x0 > 127) continue;
    if (x0 == x1) { upd(x0, y0); upd(x0, y1); continue; }
    int32_t dy = (((int32_t)(y1 - y0)) << 8) / (x1 - x0);
    int32_t yy = ((int32_t)y0) << 8;
    int16_t xa = x0;
    if (xa < 0) { yy += dy * (int32_t)(-xa); xa = 0; }
    int16_t xb = x1 > 127 ? 127 : x1;
    for (int16_t x = xa; x <= xb; x++)
    {
      upd(x, (int16_t)(yy >> 8));
      yy += dy;
    }
  }
  for (int16_t x = xmin; x <= xmax; x++)
  {
    int8_t t = cTop[x], b = cBot[x];
    if (b < 0 || t > 63) continue;
    if (t < 0) t = 0;
    if (b > 63) b = 63;
    colFill(x, t, b, c);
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
  int16_t dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int16_t dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int16_t err = dx + dy;
  for (;;)
  {
    uint8_t *p = gb + (uint16_t)(y0 >> 3) * SCR_W + x0;
    uint8_t m = 1 << (y0 & 7);
    if (c) *p |= m; else *p &= ~m;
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
static void planeFill(const int16_t *xs, const int16_t *ys, uint8_t n)
{
  polyFill(xs, ys, n, 1);
  for (uint8_t i = 0; i < n; i++)
  {
    uint8_t j = (i + 1 == n) ? 0 : i + 1;
    line(xs[i], ys[i], xs[j], ys[j], 0);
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
  do { t[n++] = '0' + (v % 10); v /= 10; } while (v || n < minDigits);
  int16_t w = n * 4 * sc - sc;
  while (n) { drawChar(t[--n], x, y, sc, col, bold); x += 4 * sc; }
  return w;
}

#endif
