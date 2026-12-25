#ifndef TITLE_H
#define TITLE_H

// The title screen (mock-up 1b, "attract"): the game's own chase camera drives the selected track with the selected pod,
// starting a little before the corkscrew. Logo band on top with a black dash through it, and at the bottom the
// track (LEFT / RIGHT) and the pod (UP / DOWN). A starts the race. The logo (128 x 32, tools/logo.png) is packed by
// tools/gen_logo.py into runs of equal rows and stretches of lit pixels (logo.h, 116 bytes): drawn over the demo,
// a black edge (the stretches one pixel bigger, small gaps filled) and then the white with dot().

#include "logo.h"


static void demoStart()                                  // a demo run: a few nodes before the corkscrew, already at speed
{
  startRace();
  int16_t s = corkStart() - 24;
  if (s < START_NODE) s = START_NODE;                            // (a corkscrew near the start: from the start line)
  sPos = (int32_t)s * 256;
  startPos = sPos; pV = 150; raceT = CD_GO + 20;            // (past the countdown)
  for (uint8_t i = 0; i < NUM_RIVALS; i++) { rivals[i].s = sPos + (uint16_t)(768 + i * 1280); rivals[i].v = 150; }
}

static uint8_t mSel;               // menu: 0 the main menu (FREE CAMPAIGN CONF BOOT), 2 FREE, 3 CONF, 8 CAMPAIGN,
                                 // 4 BOOT (the keys), 5 BOOT after A (into the bootloader at the end of this frame),
                                 // 6 BOOT after a missed upload (the bootloader gave up and the game started again)
static const char mMain[] PROGMEM = "FREE\0CAMPAIGN\0CONF\0BOOT";   // (DASH47: INFO gone, the T-arg logo says it; LOAD is BOOT)
static const uint8_t PROGMEM mX[4] = { 6, 34, 78, 106 };       // where each word starts (12 pixels between words)
static const uint8_t PROGMEM mGo[4] = { 2, 8, 3, 4 };          // the screen each one opens

static const char mKeys[] PROGMEM = "A: BOOT MODE     B: BACK";
static const char mWait[] PROGMEM = "UPLOAD SLOT: 8 SECONDS";
static const char mMiss[] PROGMEM = "MISSED THE UPLOAD SLOT";
#ifdef __AVR__
// set just before the jump into the bootloader; RAM in .noinit survives it, so if the bootloader gives up (about 8 s, no
// upload) the game starts again and sees it: menu 6. After a power-on it is random, hence the 16 bit key.
static uint16_t loadKey __attribute__((section(".noinit")));
#else
static uint16_t loadKey;
#endif
#define LOAD_KEY 0x4C44
static const char mSfx[2][8] PROGMEM = { "SFX OFF", "SFX ON" };
static const char mMus[2][10] PROGMEM = { "MUSIC OFF", "MUSIC ON" };
static uint8_t cSel;                                            // CONF: 0 SFX, 1 MUSIC
// DASH40: menu 2 = FREE (track and pod), menu 8 = CAMPAIGN
static uint8_t freeIdx;                                         // FREE's track (8 .. 15 mirrored)
static uint8_t freeOpen() { return sv.champ ? 16 : 4 + (sv.best >> 1); }   // tracks open in FREE
// (DASH43) all 16 tracks and 5 pods are shown; a locked one gets a lock, a mirrored track the mirror sign. Icons of
// 6 rows: one byte a column, bit 0 the top row
#define freeTrack() setTrack(freeIdx)

NOINLINE static uint8_t wrapStep(uint8_t v, int8_t d, uint8_t n)   // v + d, round in 0 .. n-1
{
  v += d;
  return v >= n ? (d > 0 ? 0 : n - 1) : v;
}

// ---- the intro (DASH42-45): the ARDUBOY letters, then the T-arg logo (ID-39's, 30 x 24). No skipping. ----
static const uint8_t PROGMEM tArg[90] = {
  0x00, 0xc0, 0x38, 0xc6, 0xe9, 0xad, 0xe1, 0xd1, 0xdd, 0xdd, 0xe1, 0xfd, 0xfd, 0xfd, 0xfd, 0xfd, 0xfd, 0xfd, 0xfd, 0xfd,
  0xfd, 0xfd, 0xf5, 0xbd, 0xf9, 0xc6, 0x38, 0xc2, 0x15, 0x02, 0x00, 0x41, 0x06, 0x08, 0x08, 0xc8, 0x48, 0x48, 0xd0, 0x00,
  0xf8, 0x1f, 0xdf, 0x5f, 0x5f, 0x9f, 0x3f, 0xff, 0x18, 0xc0, 0x50, 0x48, 0x08, 0x08, 0x08, 0x08, 0x66, 0x61, 0x00, 0x08,
  0x20, 0x50, 0x88, 0x50, 0x20, 0x03, 0x81, 0x39, 0x43, 0x98, 0x8a, 0x88, 0x8b, 0x88, 0x89, 0x8a, 0x88, 0x8a, 0x88, 0x9b,
  0x42, 0x3a, 0x03, 0x40, 0x12, 0x38, 0x10, 0x00, 0x02, 0x00 };
// first the ARDUBOY letters (the Arduboy's own, 8 x 8: ID-39's arduboy_intro.h) slide in from the right one after the
// other, each lands on a note (at 25 frames a second); then the T-arg logo, and with it the title's music
static const char introWord[] PROGMEM = "ARDUBOY";            // drawn with the font at 2x (glyph = letter - 4)
// ID-39's notes, one a letter: E2 C2 G2 D2 A2 F2 B2 (in 2 Hz steps), each fading out over 12 frames (48 -4 a tick)
static const uint8_t PROGMEM introNotes[7] = { 41, 33, 49, 37, 55, 44, 62 };
#define IN_LOGO (6 * 6 + 8 + 12)                                // frames: 7 letters 6 apart, 8 to slide, a pause
#define IN_END (IN_LOGO + 32)
static uint8_t introF;
static void intro()
{
  uint8_t f = introF;
  if (f < IN_LOGO)
    for (uint8_t i = 0, s = 0; i < 7 && f >= s; i++, s += 6)
    {
      uint8_t d = f - s, x = 36 + 8 * i;                        // d: frames since this letter started
      if (d < 8) x += 12 * (8 - d) - 2;                         // sliding in, 12 pixels a frame, 2 too far ...
      else if (d < 10) x += d - 10;                             // ... and bouncing back (as ID-39)
      if (d == 8) { sfxK = pgm_read_byte(&introNotes[i]); sfxT = 12; }   // it lands on its note
      char g[2] = { (char)(pgm_read_byte(&introWord[i]) - 4), 0 };   // rows 23-32, only once fully on the screen
      if (x < SCR_W - 6) digits(g, x, 23, 2, 0);
    }
  else
  {
    if (f == IN_LOGO) music();                                  // the title's music starts with the logo
    for (uint8_t r = 0, *p = gb + 2 * SCR_W + 49; r < 3; r++, p += SCR_W - 30)   // 3 pages from row 16, at column 49
      for (uint8_t c = 0; c < 30; c++) *p++ = pgm_read_byte(&tArg[r * 30 + c]);
  }
  ++introF;                                                     // then the title (no skipping)
}

static void titleScreen()
{
  if (!tFrame || finished) demoStart();                 // a new run: first time, after a track change, or when a lap set ends
  int8_t lr = arduboy.justPressed(RIGHT_BUTTON) - arduboy.justPressed(LEFT_BUTTON);
  int8_t ud = arduboy.justPressed(DOWN_BUTTON) - arduboy.justPressed(UP_BUTTON);
  bool a = arduboy.justPressed(A_BUTTON), b = arduboy.justPressed(B_BUTTON);
  if (lr || a || b) { sfxK = 2; sfxT = 2; }                     // a blip on every key
  bool fixed = menu == 8 && (sv.flags & SV_ON);                // a campaign under way: its race, its pod
  bool podLock = !sv.champ && !fixed && (int8_t)sv.best < 3 * podNo - 3;   // TWIN: 3 campaign wins, FORK 6, NOVA a champion's
  bool trackLock = menu == 2 && freeIdx >= freeOpen();
  bool locked = podLock || trackLock;
  if (menu == 2 || menu == 8)                                   // FREE, CAMPAIGN
  {
    if (menu == 2 && lr) { freeIdx = wrapStep(freeIdx, lr, 16); freeTrack(); demoStart(); music(); }   // (and its song)
    if (ud && !fixed) podNo = wrapStep(podNo, ud, POD_COUNT);   // the demo pod changes at once
    if (a && !locked)
    {
      camp = menu == 8;                                          // a new campaign: 8 races, a champion's 16
      if (camp && !fixed) { sv.stage = 0; sv.flags = sv.champ ? SV_TWO | SV_ON : SV_ON; sv.pod = podNo; saveGame(); }
      demo = false; startRace(); music(); renderRace(); return;  // (the track's song)
    }
    if (b) { menu = 0; music(); }                               // (the title's song again: INFINITY's)
  }
  else if (!menu)
  {
    mSel = wrapStep(mSel, lr, 4);
    if (a)
    {
      menu = pgm_read_byte(&mGo[mSel]);
      if (menu == 2 || menu == 8)                               // FREE: its track; CAMPAIGN: the next race (and its pod)
      {
        uint8_t i = freeIdx;
        if (menu == 8) { i = sv.stage; if (sv.flags & SV_ON) podNo = sv.pod; }
        setTrack(i); demoStart(); music();
      }
    }
  }
  else if (menu == 3 && !b) { cSel = wrapStep(cSel, lr, 2); if (a) { sndBits ^= cSel + 1; soundSet(); } }   // LEFT/RIGHT picks, A switches
  else if (menu >= 4 && a) menu = 5;
  else if (menu != 5 && (a || b)) menu = 0;

  updateRace();
  renderRace();
  uint8_t *p = gb;
  for (uint8_t pass = 0; pass < 2; pass++)                      // the logo over the demo (tools/gen_logo.py): first its
    for (const uint8_t *q = logoRle; uint8_t hd = pgm_read_byte(q); q++)   // black edge, then the white
    {
      uint8_t y = hd >> 2, n = hd & 3, x = pgm_read_byte(++q), e = 0;   // e: where the stretch before ended (0: none)
      for (uint8_t c; (c = pgm_read_byte(++q)); x += c & 15)
      {
        x += c >> 4;
        uint8_t w = c & 15;
        if (!w) continue;
        if (pass) dot(x, y, w, n);
        else                                                    // the edge: one pixel bigger (cleared straight in the buffer)
        {
          uint8_t a = e && x - e <= LOGO_GAP ? e : (x ? x - 1 : 0), b = x + w < SCR_W ? x + w + 1 : SCR_W;
          for (uint8_t r = y - 1; r <= y + n; r++)
          {
            uint8_t *p = gb + ((uint16_t)(r >> 3) << 7), m = ~(1 << (r & 7));
            for (uint8_t i = a; i < b; i++) p[i] &= m;
          }
        }
        e = x + w;
      }
    }
  LOGO_FIX();                                                   // the edge pixels the rule misses (logo.h)
  memset(p + 7 * SCR_W, 0, SCR_W);                              // bottom band: rows 55-63 black
  for (uint8_t x = 0; x < SCR_W; x++) p[6 * SCR_W + x] &= 0x7F;
  const char *w = 0;                                            // the bar: a text, and the selector (< and >) around
  uint8_t x = 0, sx = 0, sw = 0;                                // one word of it (sw = 0: no selector)
  if (!menu)                                                    // the main menu: four words
  {
    const char *t = mMain;
    for (uint8_t i = 0; i < 4; i++, t += strlen_P(t) + 1)
    {
      x = pgm_read_byte(&mX[i]);
      text(t, x, 57, 1);
      if (i == mSel) { sx = x + 2; sw = 4 * strlen_P(t) - 2; }   // (the arrows 1 pixel from the word: 3 closer than elsewhere)
    }
  }
  else if (menu > 3 && menu < 7)                               // BOOT: only the keys (or the upload slot) in the bar
  {                                                             // (DASH47: no box)
    w = menu == 4 ? mKeys : menu == 5 ? mWait : mMiss; x = menu == 4 ? 16 : 20;
  }
  else if (menu > 1)
  {
    if (menu == 3)                                              // SFX ON/OFF   MUSIC ON/OFF
    {
      w = mSfx[sndBits & 1]; x = 16;
      const char *m = mMus[sndBits >> 1];
      text(m, 72, 57, 1);
      if (cSel) { w = m; x = 72; text(mSfx[sndBits & 1], 16, 57, 1); }
    }
    else
    {
      w = (const char *)pgm_read_word(&trkName[trackNo]); x = 8;   // FREE: the track; CAMPAIGN: the next race's track
      if (fixed)                                                 // a campaign under way: which race (no pod to pick)
      {
        char *p = numStr(campRaces());                           // "3/8" .. "12/16", written backwards into numBuf
        uint8_t s = sv.stage + 1;
        *--p = '/';
        if (s > 9) { *--p = '0' + s - 10; s = 1; }
        *--p = '0' + s;
        text(p, 103, 57, 1, true);
      }
      else
      {
        char pn[] = { 'P', 'O', 'D', ' ', (char)('1' + podNo), 0 };
        text(pn, 103, 57, 1, true);
        dot(124, 56, 1, 1); dot(123, 57, 3, 1);                  // up and down arrows
        dot(123, 61, 3, 1); dot(124, 62, 1, 1);
      }
      uint8_t ix = 4 * strlen_P(w) + 15;                         // after the name and its selector arrow
      if (mirror) { icon(icMirror, ix, 7); ix += 9; }
      if (menu == 2) icon(trackLock ? icLock : icOpen, ix, 6);   // (DASH49) every track and pod: locked or open
      if (!fixed) icon(podLock ? icLock : icOpen, 96, 6);
      if (!locked && (tFrame & 16)) text(PSTR("PRESS A"), 67, 57, 1);   // (in the bar; DASH50: names of 9 letters at most, so the icons never reach it)
      if (menu == 8) { sw = 0; goto bar; }                       // (CAMPAIGN: nothing to pick with LEFT / RIGHT)
    }
    sx = x; sw = 4 * strlen_P(w) + 2;
  }
bar:
  if (w) text(w, x, 57, 1);
  if (sw) { text(PSTR("<"), sx - 6, 57, 1); text(PSTR(">"), sx + sw, 57, 1); }
  if (!++tFrame) tFrame = 1;
  if (menu == 5) { loadKey = LOAD_KEY; arduboy.display(); arduboy.exitToBootloader(); }   // (the bootloader waits about 8 s)
}

#endif
