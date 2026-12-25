#ifndef RACE_H
#define RACE_H

// The race: the player pod seen from behind (the chase camera of the mockup), rivals, the HUD.
// Controls: A gas, B brake, LEFT / RIGHT steer. Speed boosts only come from turbo pads.
// Fuel runs down with distance and speed and refills on a fuel zebra (which slows the pod down); a turbo pad gives a
// free boost; hitting a rival or the rail costs shield, and an empty shield ends the race.

#include "world.h"

#define POD_HALF 171                       // how close the middle of a pod gets to the rail (1.3 units): on a normal road
                                           // the pod gets 290 from the middle (2.3 units); on a narrow one less
// how far a pod gets from the middle at node i, in lat units (a share of the road there): a fixed distance from the rail
static int16_t latMax(uint16_t i) { int16_t w = roadHalf(i); return unWidth(w - POD_HALF, w); }
NOINLINE static int16_t clampLat(int16_t v, uint16_t i) { int16_t m = latMax(i); return v > m ? m : (v < -m ? -m : v); }
struct PodStat { uint8_t vmax, acc, hdl; };
// top speed, acceleration, handling per pod: TETRA the all-rounder, DIAMOND the grippy one, TWIN steady and quick off
// the line, FORK a fast all-rounder (DASH30: FIN is gone), NOVA the super pod (DASH40: won in the campaign)
static const PodStat PROGMEM podStat[POD_COUNT] = { { 182, 6, 11 }, { 168, 7, 13 }, { 176, 8, 12 }, { 190, 6, 10 }, { 200, 9, 14 } };
static uint8_t podNo = 0;

#ifndef NUM_RIVALS
#define NUM_RIVALS 3
#endif
struct Rival { int32_t s; int16_t lat, base; int16_t v; uint8_t pod, vbase; uint16_t ph; };
static Rival rivals[NUM_RIVALS];

static int32_t sPos;                       // the player: node index * 256
static int16_t pLat, pV;                   // across the road (Q7), speed (1/256 node per frame)
static uint16_t pFuel;                     // FUEL_MAX = a full tank, about 1.5 laps at top speed
static uint8_t pShield, pTurbo;            // shield (255 = full); frames of turbo left
static uint8_t finPlace;                   // the place at the finish line (0: still racing); it stays after the finish
static bool wrecked;                       // the shield ran out: the race is over
#define CD_GO 80                           // the countdown: 4 beats of 20 frames (waiting, O, OO, OOO), then GO
#define FUEL_MAX 55296                     // 27 << 11: the fuel bar is pFuel >> 11 pixels
static uint16_t raceT;                     // frames since the start
static int32_t startPos;
static bool finished;
#if defined(AUTODRIVE) || defined(STARTAT)
static bool demo = false;                  // test builds go straight into the race
#else
static bool demo = true;                   // the title screen: the autopilot drives and the HUD is off
#endif
static uint8_t tFrame;                     // frames on the title screen; 0 = start a new demo run
#include "sound.h"

#ifdef STARTAT
#define START_S ((int32_t)STARTAT * 256)
#else
#define START_S ((int32_t)START_NODE * 256)
#endif
static void startRace()
{
  trackReset();
  sPos = START_S; startPos = START_S; pLat = 0; pV = 0; raceT = 0; finished = false;
  pFuel = FUEL_MAX; pShield = 255; pTurbo = 0; wrecked = false; finPlace = 0;
  for (uint8_t i = 0; i < NUM_RIVALS; i++)
  {
    Rival &r = rivals[i];
    r.s = START_S + (uint16_t)(1024 + i * 1024);
    r.base = (i & 1) ? 230 : -230;
    r.lat = r.base; r.v = 0; r.pod = (podNo + 1 + i) & 3;     // the rivals fly the next pods (never NOVA)
    r.vbase = 157 + i * 8 + trackNo * 4;
    r.ph = i * 10430;
  }
}

static uint8_t blocksOf(uint8_t s) { return ((uint16_t)s * 12 + 254) >> 8; }   // the shield blocks on the HUD
static void damage(uint8_t d)              // the title demo is never damaged
{
  if (demo || finished) return;
  uint8_t b = blocksOf(pShield);
  pShield = pShield > d ? pShield - d : 0;
  if (blocksOf(pShield) < b) sfx(4, 12); else sfx(1, 3);
  if (!pShield) { finished = true; wrecked = true; }
}
static uint8_t placeOf()
{
  if (finPlace) return finPlace;
  uint8_t p = 1;
  for (uint8_t i = 0; i < NUM_RIVALS; i++) if (rivals[i].s > sPos) p++;
  return p;
}
// ---- FREE and CAMPAIGN (DASH40). Kept in EEPROM after the sound byte: the champion level (1: the 8 tracks won,
// 2: all 16, mirrored too), the furthest race won in campaign 1 (FREE opens 4 tracks + one per 2 of those), and the
// campaign under way: its race (0 .. 7, or 0 .. 15 with the mirrored ones), flags and pod.
struct Save { uint8_t champ, best, stage, flags, pod, magic; };
#define SV_ON 1                                    // flags: a campaign under way
#define SV_TWO 2                                   //        campaign 2 (16 races)
#define SV_JOKER 4                                 //        (2 x this) the 2nd places used (one allowed per 8 races)
#define SV_MAGIC 0xD5
#define SV_EE ((uint8_t *)451)
static Save sv;
static bool camp;                                  // racing in the campaign
NOINLINE static void saveGame() {
#ifdef __AVR__
  eeprom_update_block(&sv, SV_EE, sizeof sv);
#endif
}
static uint8_t campRaces() { return sv.flags & SV_TWO ? 16 : 8; }
NOINLINE static void setTrack(uint8_t i) { trackNo = i & 7; mirror = i >= 8; }   // tracks 8 .. 15: the mirrored ones
#define campTrack() setTrack(sv.stage)
// what this finish means in the campaign: 0 next race, 1 2nd place (allowed), 2 campaign over, 3 champion, 4 2x champion
NOINLINE static uint8_t campOutcome()
{
  uint8_t p = wrecked ? 9 : placeOf();
  if (p > 2 || (p == 2 && (sv.flags >> 2) > (sv.flags & SV_TWO) >> 1)) return 2;   // (2nd places used > allowed - 1)
  return sv.stage + 1 == campRaces() ? 3 + ((sv.flags & SV_TWO) >> 1) : p - 1;
}
static uint8_t lapOf() { int32_t d = sPos - startPos; uint8_t l = (uint8_t)(d / (LAP_NODES * 256L)) + 1; return l > LAPS ? LAPS : l; }

NOINLINE static bool pastLine() { return sPos - startPos >= LAPS * LAP_NODES * 256L; }   // the third lap is done
NOINLINE static void updateRace()
{
  if (wrecked)
  {
    pV -= 2; if (pV < 0) pV = 0;                                  // (never below 0: the speed on the HUD)
    sPos += pV > 0 ? STEP(pV) : 0;
    if (pastLine()) { wrecked = false; finPlace = placeOf(); }   // a wreck that still rolls over the line: a finish
  }
  if (finished)
  {
    if (arduboy.justPressed(B_BUTTON))
    {
      if (camp)                                                  // the campaign goes on, or ends
      {
        uint8_t o = campOutcome();
        if (o < 2) { sv.flags += o << 2; if (++sv.stage > sv.best && sv.stage < 9) sv.best = sv.stage; }   // (a 2nd place: one more used)
        else { if (o > 2 && sv.champ < o - 2) sv.champ = o - 2; sv.flags = 0; sv.stage = 0; }
        saveGame(); campTrack();
      }
      demo = true; tFrame = 0; music();                          // back to the title (a new demo run: the PLAY or CAMPAIGN screen)
    }   // back to the title (a new demo run, the PLAY screen: the track's song)
  }
  if (!wrecked)                                                 // (finished: the autopilot drives on)
  {
    bool ap = demo || finished;                                  // the autopilot: the title demo, and after the finish
    const PodStat *ps = &podStat[podNo];
    int16_t vmax = pgm_read_byte(&ps->vmax);
    uint16_t i = (uint16_t)(sPos >> 8);
    uint8_t m = pieceMark(i);                                    // on a fuel zebra or a turbo pad?
    if (m)
    {
      int16_t f = pLat * 35;                                     // across, Q14 of the half width (pLat * 16384 / RW)
      if (f >= (int16_t)pgm_read_word(&markSide[m >> 6][0]) && f <= (int16_t)pgm_read_word(&markSide[m >> 6][1]))
      {
        if ((m & 0x30) == MARK_FUEL) { vmax = (vmax * 5) >> 3; pFuel = pFuel < FUEL_MAX - 1800 ? pFuel + 1800 : FUEL_MAX; sfx(2, 2); }
        else { if (!pTurbo) sfx(3, 14); pTurbo = 40; }
      }
    }
    bool boosting = pTurbo;                                      // a turbo pad: 40 frames of boost
    if (pTurbo) pTurbo--;
    int16_t bv = pV < vmax ? pV : vmax;                          // fuel: more per frame the faster you go, but
    if (boosting) vmax += vmax >> 1;                             // a boost burns no more than the pod's own top speed
    if (!ap)
    {
      uint16_t q = (uint16_t)bv >> 4, burn = (bv + q * q) >> 2;   // bv + bv * bv / 256, all 16 bit
      pFuel = pFuel > burn ? pFuel - burn : 0;
    }
    if (!pFuel) vmax = 40;                                       // an empty tank: a crawl
#ifdef AUTODRIVE
    bool gas = true;                                             // the simulator's test driver
#else
    bool gas = ap || arduboy.pressed(A_BUTTON);
#endif
    if (raceT < CD_GO) gas = false;                              // the countdown: everyone waits for GO
    if (gas || boosting) { if (pV < vmax) pV += STEP(pgm_read_byte(&ps->acc) * (boosting ? 2 : 1)); }
    else if (pV > 0) pV--;
    if (arduboy.pressed(B_BUTTON)) pV -= 6;
    if (pV > vmax) pV -= 3;
    if (pV < 0) pV = 0;
    int16_t dh = (int16_t)(node(i + 1).h - node(i).h);           // how much the road turns here
    int8_t dir = (arduboy.pressed(RIGHT_BUTTON) ? 1 : 0) - (arduboy.pressed(LEFT_BUTTON) ? 1 : 0);
    int16_t st = STEP(pgm_read_byte(&ps->hdl) * 2), mv = dir * st;
#ifndef AUTODRIVE
    if (ap)
#endif
    { int16_t t = ((dh >> 3) - pLat) >> 1; mv = t > st ? st : (t < -st ? -st : t); }   // the autopilot: half the way to its
    pLat += mv;                                                  // line each frame, no faster than steering (DASH46: it
                                                                 // was full left / right / nothing: the camera shook)
#ifndef PUSH
#define PUSH(dh, v) (mul14(dh, v) << 1)                        // (DASH18: >> 1; tools: human.cpp tries others)
#endif
    pLat -= STEP(PUSH(dh, pV));     // the curve pushes outward: steer into every bend, lift in the tight ones
    int16_t cl = clampLat(pLat, i);
    if (cl != pLat) { pLat = cl; pV -= pV >> 5; damage((pV >> 6) + 1); }   // the rail slows you down and costs shield
    sPos += STEP(pV);
    if (!finished && pastLine()) { finished = true; finPlace = placeOf(); }
  }
  if (!finished && raceT <= CD_GO && raceT && !(raceT % 20)) sfx(3, raceT == CD_GO ? 8 : 3);   // a beep a beat, a long one on GO
  raceT++;
  int16_t wq = mul8(roadHalf((uint16_t)(sPos >> 8)), 142);     // the road's width here, 256 = normal
  for (uint8_t k = 0; k < NUM_RIVALS; k++)
  {
    Rival &r = rivals[k];
    int16_t d = (int16_t)((r.s - sPos) >> 8);
    int16_t vt = r.vbase;
    if (d > 24) vt -= 17;
    if (d < -12) vt += 14;
    if (raceT < CD_GO) vt = 0;
    if (r.v < vt) r.v += 4; else if (r.v > vt) r.v -= 3;
    r.ph += 204;
    r.lat = r.base + (isin(r.ph) >> 7);
    r.lat = clampLat(r.lat, (uint16_t)(r.s >> 8));               // rivals keep off the rail on a narrow road too
    // bump: pods are long, so the test is generous
    int32_t ds = r.s - sPos;
    int16_t dl = r.lat - pLat;
    int16_t g = mul8(dl, wq);                                    // the gap across in real distance: pods bump when
    if (ds > -480 && ds < 480 && g > -200 && g < 200)             // they touch, whatever the road's width
    {
      if (ds > 0) { pV -= pV >> 3; r.v += 4; } else { r.v -= r.v >> 3; }
      damage(2);
      r.base += dl > 0 ? 6 : -6;
      if (r.base > 230) r.base = 230;
      if (r.base < -230) r.base = -230;
    }
    r.s += STEP(r.v);
  }
}

#ifdef MOCKTEST
// the mockup's scene: speed 15 nodes / s, the player swaying, four rivals at fixed distances

static const int8_t PROGMEM mockDs[4] = { 5, 9, 16, 24 };
static const int16_t PROGMEM mockLat[4] = { -256, 243, -115, 282 };
static const uint8_t PROGMEM mockPod[4] = { 1, 2, 0, 1 };
static void mockUpdate()
{
  sPos = 768 + (int32_t)raceT * 128;
  pLat = sh14((int32_t)205 * isin((uint16_t)(raceT * 209UL)));
  raceT++;
}
static void mockRival(uint8_t k, int32_t &s, int16_t &lat)
{
  uint16_t t = raceT - 1;
  s = sPos + (int32_t)(int8_t)pgm_read_byte(&mockDs[k]) * 256 + ((205L * isin((uint16_t)(t * 104UL + k * 10430U))) >> 14);
  lat = (int16_t)pgm_read_word(&mockLat[k]) + sh14(128L * isin((uint16_t)(t * 174UL + k * 10430U)));
}
#define RIVAL_COUNT 4
#else
#define RIVAL_COUNT NUM_RIVALS
#endif

static void rivalAt(uint8_t k, int32_t &s, int16_t &lat, uint8_t &pod)
{
#ifdef MOCKTEST
  mockRival(k, s, lat); pod = pgm_read_byte(&mockPod[k]);
#else
  s = rivals[k].s; lat = rivals[k].lat; pod = rivals[k].pod;
#endif
}

NOINLINE static void drawRivalsAt(int16_t i)
{
  if (!objVis(i)) return;
  for (uint8_t k = 0; k < RIVAL_COUNT; k++)
  {
    int32_t s; int16_t lat; uint8_t pod;
    rivalAt(k, s, lat, pod);
    if ((int16_t)(s >> 8) != i) continue;
    drawPodAt(pod, s, lat);
  }
}
// far to near. Beyond MERGE_N nodes from the camera one road quad spans two nodes (it looks the same that far away).
static void renderWorld(int32_t camS, int16_t camX, int16_t camZ, int16_t camYr)
{
  int16_t a = (int16_t)(camS >> 8);
  int16_t top = a + 1 + VIEW_N;
  if (top & 1) top++;                                           // the far end is an even node
  PH(2); roadPass(a, top, camS, camX, camZ, camYr);
  PH(1); drawSky();
  int16_t iB = top;
  for (int16_t i = top - 1; i >= a + 1; i--)
  {
    bool merged = i > a + MERGE_N;
    if (merged && (i & 1)) continue;
    PH(10); drawSeg(i, iB); drawMarks(i, iB);
    if (merged) { PH(5); drawSpire(i + 1); PH(6); drawRivalsAt(i + 1); }
    PH(5); drawSpire(i);
    PH(11); drawRing(i);
    PH(6); drawRivalsAt(i);
    iB = i;
  }
}
// ---- the HUD: LAP and the place at the top; at the bottom an 11 pixel strip (rows 53-63, row 53 black): the speed as
// a big number and a row of slanted steps (S; the last three tall), the fuel as a bar (F), and the shield as 12 blocks
// of 2x2 in 4 slanted stripes (mockups_hud/shield3.png, version 1) ----
static const uint8_t PROGMEM sfBits[6] = { 0xA, 0x9, 0x5, 0xF, 0x5, 0x1 };   // the letters S and F: 3 columns of 4 rows
static const uint8_t PROGMEM stepTop[15] = { 56, 56, 56, 56, 56, 56, 55, 55, 55, 55, 55, 54, 54, 54, 54 };   // the speed steps' tops
// a small white box (the HUD's pixels), straight into the buffer: the HUD is all within the screen
// digits of the font at scale sc (1 or 2), adv pixels apart
NOINLINE static void digits(const char *n, int8_t x, uint8_t y, uint8_t sc, uint8_t adv)
{
  for (; *n; n++, x += adv)
    for (uint8_t k = 0; k < 3; k++)
    {
      uint8_t b = pgm_read_byte(&fontBits[(*n - '0' + 5) * 3 + k]);
      for (uint8_t r = 0; r < 5; r++, b >>= 1) if (b & 1) dot(x + sc * k, y + sc * r, sc, sc);
    }
}
NOINLINE static void hudStep(uint8_t x, uint8_t top, uint8_t bot, bool lit)   // a speed step, 4 wide, leaning like the
{                                                               // shield's stripes: one pixel right every 3 rows up
  if (!lit) top = bot;                                          // (an unlit step: its bottom row only)
  while (top <= bot)                                            // in bands of rows with the same lean
  {
    uint8_t sh = (63 - top) / 3, end = 63 - 3 * sh;             // the last row of this band
    if (end > bot) end = bot;
    dot(x + sh, top, 4, end - top + 1);
    top = end + 1;
  }
}
// (DASH43) icons of 6 rows from y 56: one byte a column, bit 0 the top row (DASH49: here, for the finish strip too)
static const uint8_t PROGMEM icLock[6] = { 0x3C, 0x3F, 0x25, 0x3F, 0x3C, 0 };
static const uint8_t PROGMEM icOpen[6] = { 0x3C, 0x3C, 0x24, 0x3F, 0x3D, 0x03 };   // (DASH49) the shackle swung right, one leg free
static const uint8_t PROGMEM icMirror[7] = { 0x08, 0x1C, 0x00, 0x3E, 0x00, 0x1C, 0x08 };
static void icon(const uint8_t *c, uint8_t x, uint8_t n)
{
  for (; n; n--, x++)
    for (uint8_t b = pgm_read_byte(c++), y = 56; b; b >>= 1, y++) if (b & 1) dot(x, y, 1, 1);
}
// (DASH49) does this campaign finish open something? a track every 2 wins, TWIN at 3, FORK at 6, the rest as champion
static bool itemWon(uint8_t o)
{
  uint8_t n = sv.stage + 1;
  return !sv.champ && (o == 3 || (o < 2 && n > sv.best && (!(n & 1) || n == 3)));
}
NOINLINE static void drawHud()
{
  rect(0, 0, 31, 8, 0);
  text(PSTR("LAP"), 2, 1, 1);
  char lp[4] = { (char)('0' + lapOf()), '/', '0' + LAPS, 0 };
  text(lp, 18, 1, 1, true);
  rect(SCR_W - 22, 0, 22, 8, 0);
  char pp[5] = { 'P', (char)('0' + placeOf()), '/', (char)('1' + NUM_RIVALS), 0 };
  text(pp, SCR_W - 19, 1, 1, true);
  memset(gb + 7 * SCR_W, 0, SCR_W);                            // the strip, rows 53-63: page 7 and the
  for (uint8_t *p = gb + 6 * SCR_W; p < gb + 7 * SCR_W; p++) *p &= 0x1F;   // bottom 3 rows of page 6
#ifndef MOCKTEST
  if (finished)                                                 // (DASH49) the race is over: its result in the strip
  {
    uint8_t x = 36;
    if (wrecked) text(PSTR("WRECKED"), 4, 57, 1);
    else { char pp[3] = { 'P', (char)('0' + placeOf()), 0 }; text(pp, 4, 57, 1, true); x = 16; }
    if (camp)                                                   // what it means for the campaign
    {
      uint8_t o = campOutcome();
      const char *s = PSTR("NEXT\0002ND OK\0RACE OVER\0CHAMPION\0002X CHAMPION");
      for (uint8_t k = o; k; k--) s += strlen_P(s) + 1;
      text(s, x, 57, 1);
      if (itemWon(o)) { text(PSTR("ITEM"), 103, 57, 1); icon(icOpen, 119, 6); }
    }
    else if (!wrecked) text(PSTR("FINISH"), x, 57, 1);
    return;
  }
#endif
  char *n = numStr(((uint16_t)pV * 113) >> 6);                // the speed (km/h), twice the size, right-aligned at x 25
  digits(n, 25 - 8 * (int8_t)(numBuf + 5 - n), 54, 2, 8);
  const uint8_t *g = sfBits;                                   // S and F
  for (uint8_t y = 54; y < 60; y += 5)
    for (uint8_t x = 28; x < 31; x++)
    {
      uint8_t b = pgm_read_byte(g++);
      for (uint8_t r = 0; r < 4; r++, b >>= 1) if (b & 1) dot(x, y + r, 1, 1);
    }
  uint8_t lit = pV >> 4;                                        // speed: one step per 16 of pV; 12 small ones
  for (uint8_t i = 0; i < 15; i++)                              // (2-4 px), then 3 as tall as the number
    hudStep(33 + 5 * i, pgm_read_byte(&stepTop[i]), i < 12 ? 57 : 63, i < lit);
  for (uint8_t x = 33; x < 92; x += 2) dot(x, 60, 1, 1);        // fuel: a bar under the small steps, dotted where empty
  dot(33, 59, mul8(pFuel >> 8, 69), 3);
  uint8_t k = raceT / 20 - 1;                                   // the countdown: O, OO, OOO, GO at 2x in one box
  if (k < 4)                                                    // in the middle (the size of OOO)
  {
    static const char cdTxt[] = "KKK\0CK";                     // in RAM, as digits() reads (K and C are the glyphs O and G)
    uint8_t n = k < 3 ? k + 1 : 2;
    rectO(44, 13, 40, 18);
    digits(cdTxt + (k < 3 ? 2 - k : 4), 65 - 4 * n, 17, 2, 8);
  }
  // shield: 12 blocks of 2x2 in 4 stripes (columns 114-126, rows 55-62), each block one pixel right of the one below;
  // a block is about 21 shield points, and the rightmost stripe's top block goes first
  uint8_t nb = blocksOf(pShield);
  for (uint8_t j = 0, k = 0, b = 0; j < nb; j++)
  {
    dot(114 + 3 * k + b, 61 - 3 * b, 2, 2);
    if (++b == 3) { b = 0; k++; }
  }
}

// the chase camera of the mockup: 3.2 nodes behind the pod, 2.4 units up, looking at a point 3 nodes ahead.
// Works out yaw, pitch and roll, and where the first node ahead is in the camera's flat frame.
static int16_t camX0, camZ0, camYr0;
// (a * ka + b * kb) >> 14 with the shared multiply (the camera's offsets from the road's frame vectors)
NOINLINE static int16_t mix14(int16_t a, int16_t ka, int16_t b, int16_t kb) { return sh14(m16(a, ka) + m16(b, kb)); }
static int16_t camLat;                     // the pod's side position last frame (the camera leans with the steering)
NOINLINE static int32_t chaseCamera()
{
  // dynamic (DASH36): from 2.4 nodes behind and 3.4 units up when slow to 3.4 behind and 2.4 up at full speed
  int16_t cB = 620 + (pV >> 1), cU = 430 - (pV >> 2);
  int32_t u = sPos - cB;
  Frame back, ahead;
  frameAt(u, back);
  frameAt(sPos + 512, ahead);                                   // (DASH43: 2 nodes ahead, was 3: the pod sits higher, above the HUD)
  Frame pod; frameAt(sPos, pod);
  int16_t cl = mul8(pLat, 140);                                 // the camera follows 0.55 of the pod's side step
  int32_t cx = back.x + mix14(pod.U.x, cU, pod.R.x, cl);
  int16_t cy = back.y + mix14(pod.U.y, cU, pod.R.y, cl);
  int32_t cz = back.z + mix14(pod.U.z, cU, pod.R.z, cl);
  int32_t tx = ahead.x, tz = ahead.z;                           // it aims at the road 2 nodes ahead
  int16_t ty = ahead.y;
  int16_t dx = (int16_t)(tx - cx), dz = (int16_t)(tz - cz), dy = ty - cy;
  camYaw = iatan2(dx, dz);
  uint16_t hd = isqrt32((int32_t)dx * dx + (int32_t)dz * dz);
  camPitchA = (int16_t)iatan2(-dy, (int16_t)hd);
  cpitC = icos(camPitchA); cpitS = isin(camPitchA);
  uint16_t ia = (uint16_t)(sPos >> 8);
  uint16_t sp = camPitchA;                                      // in a loop the sky turns once, head over heels
  loopPn = ia;
  if (inLoop(ia)) sp -= easeTurn((int16_t)((((uint16_t)pcK << 8 | (uint8_t)sPos) / pcL) << 6));
  skyC = icos(sp); skyS = isin(sp);
  uint16_t pa = corkPsi(ia), pb = corkPsi(ia + 1);
  int16_t psi = pa + mul8((int16_t)(pb - pa), (uint8_t)sPos);
  int16_t roll = psi + mul14(pod.b - psi, 9830) + (pLat - camLat) * 60;   // 0.6 of the way to the road's bank, + the steering
  camLat = pLat;
  crolC = icos(roll); crolS = -isin(roll);
  // the first node ahead, relative to the camera, in the flat frame turned to the camera's heading
  uint16_t a = (uint16_t)(u >> 8);
  const Node &na = node(a), &nb = node(a + 1);
  int16_t wx = (int16_t)(nb.x - cx), wz = (int16_t)(nb.z - cz);
  int16_t cy2 = icos(camYaw), sy = isin(camYaw);
  camX0 = mulq(wx, cy2) - mulq(wz, sy);
  camZ0 = mulq(wx, sy) + mulq(wz, cy2);
  camYr0 = cy;
  return u;
}

// warp (DASH31): while the turbo runs, 14 speed lines shoot out from the middle of the screen, over everything
// (they invert what they cross); the first 2 frames of a boost the whole screen is inverted (a flash). In races only.
static const int8_t PROGMEM warpDir[32] = { 125, -15, 117, 34, 73, 73, 58, 79, -11, 89, -28, 87, -90, 63, -124, 20, -127, 8, -113, -41, -104, -51, -49, -82, 21, -88, 38, -85, 97, -57, 107, -47 };   // 16 directions (Q7), uneven, flatter than round
static int8_t warpC, warpS;                                     // a speed line's direction
NOINLINE static void warpTo(int16_t r, bool pen) { r >>= 2; skyLine(256 + ((r * warpC) >> 5), 128 + ((r * warpS) >> 5), pen); }   // (from the middle)
static void drawWarp()
{
  skyCol = 1;                                                   // (inverting; from the middle of the screen: where the camera looks)
  for (uint8_t i = 0; i < 14; i++)
  {
    uint8_t t = (raceT << 1) + i * 3;                           // each line runs out in 8 frames, then starts again
    const int8_t *d = warpDir + (((t >> 3) * 7 + i * 5) & 15) * 2;   // ... in another direction
    warpC = pgm_read_byte(d); warpS = pgm_read_byte(d + 1);
    int16_t r = 40 + (t & 7) * 50;
    warpTo(r, 0); warpTo(r + 80 + ((t & 0x38) << 1), 1);
  }
  skyCol = 0;
  if (pTurbo > 37) for (uint16_t i = 0; i < 1024; i++) gb[i] = ~gb[i];   // the flash
}

NOINLINE static void renderRace()
{
  PH(12); int32_t u = chaseCamera();
  renderWorld(u, camX0, camZ0, camYr0);
  PH(7); drawPodAt(podNo, sPos, pLat);
  PH(8); if (!demo) { drawHud(); if (pTurbo) drawWarp(); }      // (the warp over everything, the HUD too)
  PH(9);
}

#endif
