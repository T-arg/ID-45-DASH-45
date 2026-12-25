#ifndef FIX_H
#define FIX_H

// fixed point helpers. Angles are 16 bit (65536 = one turn). sin / cos are Q14 (16384 = 1.0).

static const int16_t PROGMEM qsin[65] = {
  0,402,804,1205,1606,2006,2404,2801,3196,3590,3981,4370,4756,5139,5520,5897,6270,6639,7005,7366,7723,8076,8423,8765,
  9102,9434,9760,10080,10394,10702,11003,11297,11585,11866,12140,12406,12665,12916,13160,13395,13623,13842,14053,14256,
  14449,14635,14811,14978,15137,15286,15426,15557,15679,15791,15893,15986,16069,16143,16207,16261,16305,16340,16364,16379,16384 };

NOINLINE static int16_t isin(uint16_t a)
{
  uint8_t q = a >> 14;
  uint16_t x = a & 0x3FFF;
  if (q & 1) x = 0x4000 - x;                                   // the second and fourth quarter run backwards
  uint8_t i = x >> 8, f = x & 255;
  int16_t v;
  if (i >= 64) v = 16384;
  else
  {
    int16_t a0 = pgm_read_word(&qsin[i]), a1 = pgm_read_word(&qsin[i + 1]);
    v = a0 + (int16_t)(((uint16_t)(uint8_t)((uint16_t)(a1 - a0) >> 1) * f) >> 7);   // (the step is at most 402: half of it is a byte, one 8 x 8 multiply)   // fits 16 bits (the AVR int is 16 bits)
  }
  return (q & 2) ? -v : v;
}
static inline int16_t icos(uint16_t a) { return isin(a + 0x4000); }

// a * b, 16 x 16 -> 32 bits signed. On the AVR this is 4 hardware multiplies inline (about 18 cycles)
// instead of a call to the compiler's routine (about 40).
NOINLINE static int32_t m16(int16_t a, int16_t b)   // (DASH41: one shared copy: -142 B)
{
#ifdef __AVR__
  int32_t r;
  asm volatile(
    "clr r26        \n\t"
    "mul %A1, %A2   \n\t"
    "movw %A0, r0   \n\t"
    "muls %B1, %B2  \n\t"
    "movw %C0, r0   \n\t"
    "mulsu %B2, %A1 \n\t"
    "sbc %D0, r26   \n\t"
    "add %B0, r0    \n\t"
    "adc %C0, r1    \n\t"
    "adc %D0, r26   \n\t"
    "mulsu %B1, %A2 \n\t"
    "sbc %D0, r26   \n\t"
    "add %B0, r0    \n\t"
    "adc %C0, r1    \n\t"
    "adc %D0, r26   \n\t"
    "clr r1         \n\t"
    : "=&r" (r) : "a" (a), "a" (b) : "r26");
  return r;
#else
  return (int32_t)a * b;
#endif
}

// a * b with a signed and b unsigned, 16 x 16 -> 32 bits (ATmega32u4: MUL and MULSU, inline)
static inline __attribute__((always_inline)) int32_t m16su(int16_t a, uint16_t b)
{
#ifdef __AVR__
  int32_t r;
  asm volatile(
    "clr r26        \n\t"
    "mul %A1, %A2   \n\t"   // low x low
    "movw %A0, r0   \n\t"
    "mulsu %B1, %B2 \n\t"   // high (signed) x high
    "movw %C0, r0   \n\t"
    "mul %A1, %B2   \n\t"   // low x high: unsigned
    "add %B0, r0    \n\t"
    "adc %C0, r1    \n\t"
    "adc %D0, r26   \n\t"
    "mulsu %B1, %A2 \n\t"   // high (signed) x low
    "sbc %D0, r26   \n\t"
    "add %B0, r0    \n\t"
    "adc %C0, r1    \n\t"
    "adc %D0, r26   \n\t"
    "clr r1         \n\t"
    : "=&r" (r) : "a" (a), "a" (b) : "r26");
  return r;
#else
  return (int32_t)a * b;
#endif
}

// v >> 14 as a 16 bit result, without the AVR's bit by bit 32 bit shift: the high word * 4 plus the top 2 bits of the low word
NOINLINE static int16_t sh14(int32_t v) { return (int16_t)(((uint16_t)(v >> 16) << 2) | ((uint16_t)v >> 14)); }
NOINLINE static int32_t m16f(int16_t a, int16_t b) { return m16(a, b); }   // the same as a call: for code that runs a few times per frame

// (a * b) >> 8 and >> 14: one shared copy each instead of an inline multiply and shift at every use
// mul8 and mul14 run about 1,000 times a frame: in assembly with the call-clobbered registers only (no pushes)
#ifdef __AVR__
#define MULP(sh)                                                                                          \
  register int16_t x asm("r20") = a; register int16_t y asm("r18") = b; register int32_t p asm("r22");     \
  asm("clr r26 \n\t mul %A1, %A2 \n\t movw %A0, r0 \n\t muls %B1, %B2 \n\t movw %C0, r0 \n\t"          \
      "mulsu %B2, %A1 \n\t sbc %D0, r26 \n\t add %B0, r0 \n\t adc %C0, r1 \n\t adc %D0, r26 \n\t"       \
      "mulsu %B1, %A2 \n\t sbc %D0, r26 \n\t add %B0, r0 \n\t adc %C0, r1 \n\t adc %D0, r26 \n\t"       \
      "clr r1 \n\t" sh : "=&r" (p) : "r" (x), "r" (y) : "r26");
NOINLINE static int16_t mul14(int16_t a, int16_t b)
{
  MULP("lsl %B0 \n\t rol %C0 \n\t rol %D0 \n\t lsl %B0 \n\t rol %C0 \n\t rol %D0 \n\t")   // p << 2: bits 14..29 in the top half
  return (int16_t)((uint32_t)p >> 16);
}
NOINLINE static int16_t mul8(int16_t a, int16_t b)
{
  MULP("")
  return (int16_t)((uint32_t)p >> 8);
}
#else
NOINLINE static int16_t mul8(int16_t a, int16_t b) { return (int16_t)(m16(a, b) >> 8); }
NOINLINE static int16_t mul14(int16_t a, int16_t b) { return sh14(m16(a, b)); }
#endif
#define mulq mul14                          // Q14 product: one shared copy (it was the same multiply with the shift inline)

static uint16_t isqrt32(uint32_t v)
{
  uint32_t r = 0, b = 1UL << 30;
  while (b > v) b >>= 2;
  while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
  return (uint16_t)r;
}

// 1/d without a division: d = dn * 2^e with dn in [128, 256), rcpTab(dn) = 2^23 / dn, so 1/d = r / 2^(23 + e)
static const uint16_t PROGMEM rcpTab[65] = {65535,64528,63550,62602,61681,60787,59919,59075,58254,57456,56680,55924,55188,54471,53773,53092,52429,51782,51150,50534,49932,49345,48771,48210,47663,47127,46603,46091,45590,45100,44620,44151,43691,43240,42799,42367,41943,41528,41121,40721,40330,39946,39569,39199,38836,38480,38130,37787,37449,37118,36792,36472,36158,35849,35545,35246,34953,34664,34380,34100,33825,33554,33288,33026,32768};   // every second entry of the 129 point table; the rest is interpolated
static int8_t rcpE;
NOINLINE static uint16_t rcp(uint16_t d)                       // returns r, sets rcpE = e
{
  uint16_t x = d;
  int8_t e = 0;
  if (x >= 256) { do { x >>= 1; e++; } while (x >= 256); x = (uint16_t)(((uint32_t)d << 8) >> e); }   // keep 8 bits of fraction
  else { x <<= 8; while (x < 32768) { x <<= 1; e--; } }
  rcpE = e;
  uint8_t m = (x >> 9) - 64, f = (x >> 1) & 255;
  uint16_t a = pgm_read_word(&rcpTab[m]), b = pgm_read_word(&rcpTab[m + 1]);
  return a - (uint16_t)(((uint16_t)(uint8_t)((uint16_t)(a - b) >> 2) * f) >> 6);   // (a byte step: 8 x 8)
}
// the projection scale k(z) = (FOC * 4 << 12) / z, z >= 32: z = zn * 2^e (zn in [128, 256)); 1245184 / zn = rcpTab(zn) * 19 / 128, so no table of its own
NOINLINE static uint16_t kOf(uint8_t m) { return (uint16_t)(((uint32_t)pgm_read_word(&rcpTab[m]) * 19) >> 7); }
NOINLINE static uint16_t kz(uint16_t z)
{
  uint16_t x = z;
  int8_t e = 8;                                                 // z = (x >> 8) * 2^(e - 8) after x is shifted up to 32768..65535
  if (x < 256) { x <<= 8; e = 0; }                              // a byte move instead of 8 shifts
  while (x < 32768) { x <<= 1; e--; }
  uint8_t m = (x >> 9) - 64, f = (x >> 1) & 255;
  uint16_t a = kOf(m), b = kOf(m + 1);
  uint16_t k = a - (uint16_t)(((uint16_t)(uint8_t)((uint16_t)(a - b) >> 1) * f) >> 7);   // (a byte step: 8 x 8)
  return e >= 0 ? k >> e : k << -e;
}
// v >> n for n that can also be negative
static inline int32_t shr(int32_t v, int8_t n) { return n >= 0 ? v >> n : v << -n; }

struct V3 { int16_t x, y, z; };            // a view space point (Q7) or a direction (Q14)

#endif
