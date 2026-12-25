#ifndef GLOBALS_H
#define GLOBALS_H

// DASH 45, second start: the chase view of the look mockup. Everything is drawn by one small polygon rasterizer:
// white planes, black edges, black void. No sprites, no dither.

#include <Arduboy2.h>
#ifdef __AVR__                         // music (the PC test build has no sound)
#include "ATMconfig.h"
#include <ATMlib.h>
ATMsynth ATM;
#include "music.h"
#endif

Arduboy2Base arduboy;
#define gb (arduboy.getBuffer())       // the frame buffer (a constant address, never a pointer variable)

#define SCR_W 128
#define SCR_H 64
#define FRAME_RATE 25                  // a fixed 25 frames per second: every frame fits in time, so the speed never changes
// everything that moves was tuned per frame at 30 fps: at 25 fps one frame's step is 1.2 times as big
__attribute__((noinline)) static int16_t stepOf(int16_t v) { return v + v / 5; }   // speeds are tuned for 30 fps: * 1.2 at 25 fps
#define STEP(v) stepOf(v)

// world units: 1 unit = 128 (Q7). The track is a chain of nodes, DS apart. The road is 2 * RW wide.
#define UNIT 128
#define DS   256                       // 2.0 units between nodes
#define RW   461                       // 3.6 units: half the road width
#define FOC  76                        // focal length in pixels
#define NEARZ 32                       // 0.25 units: the near plane
#ifndef VIEW_N
#define VIEW_N 18                      // nodes drawn ahead of the camera
#endif

#ifndef MERGE_N
#define MERGE_N 8                        // beyond this many nodes from the camera every second node is left out
#endif

#define NOINLINE __attribute__((noinline))

#ifdef PHX
extern void phX(uint8_t n);
#define PH(n) phX(n)
#elif defined(PROFILE)
volatile uint8_t dbgPh;
#define PH(n) (dbgPh = (n))
#else
#define PH(n)
#endif

#endif
