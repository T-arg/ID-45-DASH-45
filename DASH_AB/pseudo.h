#ifndef PSEUDO_H
#define PSEUDO_H

// The pseudo 3D road. Like the old racers: no world coordinates and no camera matrix per node.
// The road is followed node by node in flat top view (turn and climb per node), starting at the camera, each node is
// projected once into a small record (a section), and the road is filled and drawn from those records.

#include "track.h"
#include "gfx.h"
#include "podmesh.h"

// view -> screen (Q2). z must be >= NEARZ.
static int16_t scr12(int16_t c, uint16_t k)                    // (c * k) >> 12, kept within +-16000
{
  int32_t p = m16su(c, k);
  int16_t hi = (int16_t)(p >> 16);
  if (hi > 975) return 16000;
  if (hi < -976) return -16000;
  return (int16_t)(((uint16_t)hi << 4) | ((uint16_t)p >> 12));
}
#define MAXSEC 22
struct Sec { int16_t cx, cy, rx, ry, ux, uy; };   // screen (Q2): the centre, the offset to the right road edge, the offset up to the rail top
static Sec sec[MAXSEC];
static int16_t secA;                              // the node before the first section (the camera's node)
static uint8_t vis[MAXSEC + 2];                   // bit 0 = the road edge shows, bit 1 = an object there would show
static int16_t visBase;
static bool objVis(int16_t i) { int16_t k = i - visBase; return (uint16_t)k >= sizeof vis || (vis[k] & 2); }

// the camera, set once per frame
static uint16_t camYaw;                           // the heading the camera looks along
static int16_t cpitC, cpitS, crolC, crolS;        // pitch (down) and roll, cos and sin (Q14)
static int16_t camPitchA;                         // the pitch (down), angle units
static int16_t skyC = 16384, skyS;                 // the sky's pitch (the sun, the horizon): the camera's, minus a loop's turn

// the angle (65536 = full turn) whose sine is ~ a and cosine ~ b
static uint16_t iatan2(int16_t a, int16_t b)
{
  uint16_t aa = a < 0 ? -a : a, bb = b < 0 ? -b : b;
  bool sw = aa > bb;
  if (sw) { uint16_t t = aa; aa = bb; bb = t; }
  uint16_t t = bb ? (uint16_t)(((uint32_t)aa << 12) / bb) : 0;           // 0 .. 4096
  int32_t t2 = ((int32_t)t * t) >> 12;
  int32_t r = ((int32_t)t * (3983 - ((786 * t2) >> 12))) >> 12;          // atan in radians (Q12), 0 .. 0.785
  uint16_t ang = (uint16_t)((r * 10430L) >> 12);
  if (sw) ang = 16384 - ang;                                              // 90 degrees less
  if (b < 0) ang = 32768 - ang;
  if (a < 0) ang = -ang;
  return ang;
}

#define RAIL_UP 70                         // 0.55 units
#define LANE_IN 90                         // 0.7 units
#define OBJ_UP 12

// a node's section: centre (X, Yr, Z) in the camera's flat frame (Q7), turned by pitch and roll on the screen
static void buildSec(Sec &s, const Node &n, int16_t X, int16_t Yr, int16_t Z, int16_t w)
{
  uint16_t hh = n.h - camYaw;
  int16_t sh = isin(hh), ch = icos(hh), sb = isin(n.b), cb = icos(n.b);
  int16_t Rx = mulq(ch, cb), Ry = -sb, Rz = -mulq(sh, cb);
  int16_t Ux = mulq(ch, sb), Uy = cb, Uz = -mulq(sh, sb);
  int16_t yp = mulq(Yr, cpitC) + mulq(Z, cpitS);
  int16_t zp = mulq(Z, cpitC) - mulq(Yr, cpitS);
  if (zp < NEARZ) zp = NEARZ;
  uint16_t k = kz(zp);
  int16_t cx = scr12(X, k), cy = -scr12(yp, k);
  int16_t Ryp = mulq(Ry, cpitC) + mulq(Rz, cpitS), Uyp = mulq(Uy, cpitC) + mulq(Uz, cpitS);
  int16_t rx = scr12(mulq(Rx, w), k), ry = -scr12(mulq(Ryp, w), k);   // w: half the road width here
  int16_t ux = scr12(mulq(Ux, RAIL_UP), k), uy = -scr12(mulq(Uyp, RAIL_UP), k);
  s.cx = 256 + mulq(cx, crolC) - mulq(cy - 0, crolS);
  s.cy = 128 + mulq(cx, crolS) + mulq(cy, crolC);
  s.rx = mulq(rx, crolC) - mulq(ry, crolS); s.ry = mulq(rx, crolS) + mulq(ry, crolC);
  s.ux = mulq(ux, crolC) - mulq(uy, crolS); s.uy = mulq(ux, crolS) + mulq(uy, crolC);
}

// which side of the line p - q the point t is on (screen points, Q2)
static int32_t sideOf(const Pt2 &p, const Pt2 &q, int16_t tx, int16_t ty)
{
  return m16f(q.x - p.x, ty - p.y) - m16f(q.y - p.y, tx - p.x);
}

static inline Pt2 P2(int16_t x, int16_t y) { Pt2 p = { x, y }; return p; }
static inline Pt2 secL(const Sec &s) { return P2(s.cx - s.rx, s.cy - s.ry); }
static inline Pt2 secR(const Sec &s) { return P2(s.cx + s.rx, s.cy + s.ry); }

// Pass 1, near to far: the sections, and the outline of the road into the even-odd fill, hidden nodes (behind a hill) left out
NOINLINE static void roadPass(int16_t a, int16_t top, int32_t camS, int16_t camX, int16_t camZ, int16_t camYr)
{
  // the node after the camera (a + 1) in the flat frame
  int16_t i0 = a + 1;
  visBase = i0; secA = a;
  bool haveLip = false, inRun = false;
  Pt2 lipL = { 0, 0 }, lipR = { 0, 0 }, prevMid = { 256, 15000 }, pl = { 0, 0 }, pr = { 0, 0 }, capL = { 0, 0 }, capR = { 0, 0 };
  bool sNear = false;
  int16_t X = camX, Z = camZ;
  for (int16_t i = i0; i <= top; i++)
  {
    const Node &n = node(i), &n1 = node(i + 1);
    bool skip = i > a + MERGE_N && (i & 1);
    if (skip) vis[i - i0] = 3;
    else
    {
      Sec &s = sec[i - i0];
      buildSec(s, n, X, n.y - camYr + loopLift(i), Z, roadHalf(i));   // (a loop: the wall ahead)
      Pt2 sl = secL(s), sr = secR(s);
      uint8_t f = 3;
      bool show = true;
      int16_t mx = s.cx, my = s.cy;
      if (haveLip)
      {
        bool a1 = (sideOf(lipL, lipR, sl.x, sl.y) > 0) != sNear, b1 = (sideOf(lipL, lipR, sr.x, sr.y) > 0) != sNear;
        show = a1 || b1;
        if (!show)
        {
          int16_t w = s.rx < 0 ? -s.rx : s.rx; if (w < 0) w = 0;
          int16_t wy = s.ry < 0 ? -s.ry : s.ry;
          int16_t up = (int16_t)(((int32_t)(w + wy) * OBJ_UP) >> 4);
          f = ((sideOf(lipL, lipR, mx, my - up) > 0) != sNear) ? 2 : 0;
        }
      }
      if (show)
      {
        lipL = sl; lipR = sr;
        sNear = sideOf(lipL, lipR, prevMid.x, prevMid.y) > 0;
        prevMid.x = mx; prevMid.y = my;
        haveLip = true;
      }
      vis[i - i0] = f;
      if (i > a + MERGE_N + 1 && !(i & 1)) vis[i - 1 - i0] = f;
      if (show)
      {
        if (!inRun) { inRun = true; capL = sl; capR = sr; }
        else { xorEdge(pl, sl); xorEdge(pr, sr); }
        pl = sl; pr = sr;
      }
      else if (inRun)
      {
        inRun = false;
        xorEdge(capL, capR); xorEdge(pl, pr);
      }
    }
    // on to the next node: the piece of road in the middle of the turn
    uint16_t hm = n.h + (int16_t)(n1.h - n.h) / 2 - camYaw;
    X += isin(hm) >> 6; Z += icos(hm) >> 6;
  }
  if (inRun) { xorEdge(capL, capR); xorEdge(pl, pr); }
}

// ---- lines of one road piece, from the sections of its two nodes ----
NOINLINE static int16_t absI(int16_t v) { return v < 0 ? -v : v; }
static void segLine(int16_t ax, int16_t ay, int16_t bx, int16_t by, uint8_t c) { lineQ(ax, ay, bx, by, c); }

NOINLINE static void drawSeg(int16_t i, int16_t iB)
{
  if (!(vis[i - visBase] & vis[iB - visBase] & 1)) return;
  const Sec &A = sec[i - visBase], &B = sec[iB - visBase];
  int16_t wpx = (absI(A.rx) + absI(A.ry)) >> 1;
  Pt2 aL = secL(A), aR = secR(A), bL = secL(B), bR = secR(B);
  if (wpx > 40 || (wpx > 20 && !(i & 1))) segLine(aL.x, aL.y, aR.x, aR.y, 0);   // (DASH39: only close by, was 26 / 12)
  if (wpx > 9)
  {
    segLine(aL.x, aL.y, bL.x, bL.y, 0); segLine(aR.x, aR.y, bR.x, bR.y, 0);
    segLine(aL.x + A.ux, aL.y + A.uy, bL.x + B.ux, bL.y + B.uy, 1); segLine(aR.x + A.ux, aR.y + A.uy, bR.x + B.ux, bR.y + B.uy, 1);
    if (!(i & 3)) { segLine(aL.x, aL.y, aL.x + A.ux, aL.y + A.uy, 1); segLine(aR.x, aR.y, aR.x + A.ux, aR.y + A.uy, 1); }
  }
  if (wpx > 40)                                                 // (DASH39: only close by, was 18)
  {
    int16_t ax = mulq(A.rx, 13184), ay = mulq(A.ry, 13184), bx = mulq(B.rx, 13184), by = mulq(B.ry, 13184);
    segLine(A.cx - ax, A.cy - ay, B.cx - bx, B.cy - by, 0); segLine(A.cx + ax, A.cy + ay, B.cx + bx, B.cy + by, 0);
  }
  if (wpx > 30 && !(i & 1)) segLine(A.cx, A.cy, B.cx, B.cy, 0);
}


// ---- fuel and turbo marks: black shapes on the road (xorPoly turns the white road black inside them) ----
NOINLINE static void markPt(Pt2 &p, const Sec *S, int16_t l) { p.x = S->cx + mul14(S->rx, l); p.y = S->cy + mul14(S->ry, l); }
NOINLINE static void drawMarks(int16_t i, int16_t iB)
{
  if (i <= visBase || iB - i != 1 || !(vis[i - visBase] & vis[iB - visBase] & 1)) return;   // near pieces only, not the one at the camera
  uint8_t m = pieceMark(i);
  if (!m) return;
  bool fuel = (m & 0x30) == MARK_FUEL;
  if (fuel && (i & 1)) return;                                  // fuel: every other node black, a zebra
  const Sec *S = &sec[i - visBase];
  const int16_t *sd = markSide[m >> 6];
  int16_t l0 = pgm_read_word(sd), l1 = pgm_read_word(sd + 1);
  static Pt2 q[4];                                              // near left, near right, then far right, far left
  markPt(q[0], S, l0); markPt(q[1], S, l1); S++;
  markPt(q[2], S, fuel ? l1 : (l0 + l1) >> 1);                  // turbo: an arrow head to the far middle
  markPt(q[3], S, l0);
  xorPoly(q, fuel ? 4 : 3);
}

// ---- things standing on the road: found between the sections of the two nodes around them ----
static uint8_t secIdx(int16_t n)                  // the section of node n (far odd nodes share the even node below)
{
  if (n > secA + MERGE_N && (n & 1)) n--;
  return (uint8_t)(n - visBase);
}
static inline int16_t mag(int16_t x, int16_t y) { return absI(x) + absI(y); }
NOINLINE static int16_t lerp16(int16_t a, int16_t b, uint8_t t) { return a + (int16_t)(((int32_t)(b - a) * t) >> 8); }
// the screen place of a point on the road at s (node * 256 + fraction), lat across (Q7), up above it (Q7); m = road half width (Q2 pixels) there
static int16_t pUx, pUy, pFx, pFy;                               // set by roadPoint: the road's up and forward vectors on the screen there
NOINLINE static bool roadPoint(int32_t s, int16_t lat, int16_t up, Pt2 &p, int16_t &rsx, int16_t &rsy)
{
  int16_t n = (int16_t)(s >> 8);
  uint8_t t = (uint8_t)s;
  if (n < visBase || n >= visBase + MAXSEC - 3) return false;
  uint8_t ia, ib;
  if (n > secA + MERGE_N)
  {
    int16_t e = n & ~1;
    ia = (uint8_t)(e - visBase); ib = ia + 2;
    t = ((n & 1) << 7) | (t >> 1);
  }
  else { ia = (uint8_t)(n - visBase); ib = secIdx(n + 1); if (ib == ia) ib += 2; }
  if (!(vis[ia] & 2)) return false;
  const Sec &A = sec[ia], &B = sec[ib];
  int16_t cx = lerp16(A.cx, B.cx, t), cy = lerp16(A.cy, B.cy, t);
  rsx = lerp16(A.rx, B.rx, t); rsy = lerp16(A.ry, B.ry, t);
  int16_t ux = lerp16(A.ux, B.ux, t), uy = lerp16(A.uy, B.uy, t);
  pUx = ux; pUy = uy; pFx = B.cx - A.cx; pFy = B.cy - A.cy;
  if (ib - ia == 2) { pFx >>= 1; pFy >>= 1; }                    // two nodes apart: half of it is one node
  int16_t fl = mul8(lat, 142), fu = mul8(up, 936);   // lat / RW, up / RAIL_UP (Q8)
  p.x = cx + mul8(rsx, fl) + mul8(ux, fu);
  p.y = cy + mul8(rsy, fl) + mul8(uy, fu);
  return true;
}

// ---- pods: a few 8 bit points per pod. Every point is   place + x * right + y * up + z * forward   where right, up and
// forward are the road's own vectors on the screen at that place, so the pod banks, climbs and turns with the road.
// podmesh.h (tools/gen_pods.py) has the points scaled for that and the faces in a fixed far to near order. ----
// x * r >> 7 + y * u >> 5 + z * f >> 5 (one coordinate of a pod point), with the shared multiply
NOINLINE static int16_t podDot(int8_t x, int8_t y, int8_t z, int16_t r, int16_t u, int16_t f)
{ return mul8(x * 2, r) + mul8(y * 8, u) + mul8(z * 8, f); }
#define POD_HOVER 10                       // the gap between the road and the bottom of a pod: 0.2 units
NOINLINE static void drawPodAt(uint8_t mi, int32_t s, int16_t lat)
{
  Pt2 p, pb; int16_t rx, ry;
  bool okb = roadPoint(s + 512, lat, POD_HOVER, pb, rx, ry);
  if (!roadPoint(s, lat, POD_HOVER, p, rx, ry)) return;
  int16_t w = roadHalf((uint16_t)(s >> 8));                      // the pod keeps its size on a narrow or wide road
  rx = unWidth(rx, w); ry = unWidth(ry, w);
  int16_t m = absI(rx) + (absI(ry) >> 1);                        // the road's half width on the screen: the distance
  if (okb)                                                       // forward: measured on the road itself (2 nodes ahead), so the
  {                                                              // perspective is in it. From a node behind when that is on the
    int16_t lim = m - (m >> 2), fx, fy;                          // screen, else from the pod (near the camera): the nose stays low
    fx = (pb.x - p.x) >> 1; fy = (pb.y - p.y) >> 1;
    fx -= ((fx >> 1) * (m >> 2)) >> 7; fy -= ((fy >> 1) * (m >> 2)) >> 7;   // the nearer, the shorter: the nose stays near the road
    pFx = fx > lim ? lim : fx < -lim ? -lim : fx;                // clamped: across a crest it can run wild
    pFy = fy > lim ? lim : fy < -lim ? -lim : fy;
  }
  if (m > 290 || m < 6) return;                                  // not drawn once it is passed (about 1.3 units from the camera)
  const uint8_t *d = podMesh + pgm_read_byte(&podOff[mi]);
  uint8_t nv = pgm_read_byte(d++), nf = nv & 15;                 // points << 4 | faces
  nv >>= 4;
  bool far = m < 60;                                             // far (DASH39: sooner, was 39): one flat black triangle
  Pt2 v[12];                                                     // up to 12 points (the pod editor's limit)
  for (uint8_t i = 0; i < (far ? 3 : nv); i++, d += 3)
  {
    int8_t x = pgm_read_byte(d), y = pgm_read_byte(d + 1), z = pgm_read_byte(d + 2);
    v[i].x = p.x + podDot(x, y, z, rx, pUx, pFx);
    v[i].y = p.y + podDot(x, y, z, ry, pUy, pFy);
  }
  if (far) { fillInk = 0xFF; polyFill(v, 3); fillInk = 0; return; }   // (black: it shows on the white road)
  static Pt2 q[4];
  for (; nf; nf--)
  {
    uint8_t c = pgm_read_byte(d++);                             // a face: front bit, quad bit, then 4 bit point numbers
    uint8_t fc = c; bool pos = c & 128;                                          // (low nibble of this byte, then high and low nibbles of the next)
    uint8_t n = c & 64 ? 4 : 3;
    for (uint8_t k = 0; k < n; k++)
    {
      if (k & 1) { c = pgm_read_byte(d++); q[k] = v[c >> 4]; }
      else q[k] = v[c & 15];
    }
    int16_t area = ((q[1].x - q[0].x) >> 2) * ((q[2].y - q[0].y) >> 2) - ((q[1].y - q[0].y) >> 2) * ((q[2].x - q[0].x) >> 2);
    if (!(fc & 32) && (area > 0) != pos) continue;               // seen from behind (a 2-sided face, a fin, is drawn both ways)
    polyFill(q, n);
    if (m > 80) for (uint8_t k = 0; k < n; k++) { const Pt2 &a = q[k], &b = q[k + 1 == n ? 0 : k + 1]; lineQ(a.x, a.y, b.x, b.y, 0); }
  }
}

// ---- rings: a white half hexagon over the road every RING_EVERY nodes, ending at the road edges. Lines only. ----
#ifndef RING_EVERY
#define RING_EVERY 10
#endif
#define START_NODE 4                       // the start / finish line: a double ring
// the arch is half a hexagon: straight up from the road edges, two corners in, a flat top (5 lines)
static const int16_t PROGMEM ringA[6] = { 299, 299, 170, -170, -299, -299 };   // across, in road half widths (Q8)
static const int16_t PROGMEM ringB[6] = { 0, 1100, 1968, 1968, 1100, 0 };      // up, in rail heights (Q8)
// a point in the plane of ring section e: a across (road half widths, Q8), b up (rail heights, Q8)
NOINLINE static Pt2 ringPt2(const Sec &e, int16_t a, int16_t b)
{
  Pt2 p; p.x = e.cx + mul8(e.rx, a) + mul8(e.ux, b); p.y = e.cy + mul8(e.ry, a) + mul8(e.uy, b); return p;
}
static void panelCell(const Sec &e, int16_t a0, int16_t b0, int16_t a1, int16_t b1, bool black)
{
  static Pt2 q[4];
  q[0] = ringPt2(e, a0, b0); q[1] = ringPt2(e, a1, b0); q[2] = ringPt2(e, a1, b1); q[3] = ringPt2(e, a0, b1);
  if (black) xorPoly(q, 4); else polyFill(q, 4);
}
#define PANEL_A 192                        // the start / finish panel: 0.75 road half widths each side,
#define PANEL_B 1100                       // from 4.3 to 6.8 rail heights up (the arch's top is 7.7),
#define PANEL_H 320                        // 2 rows of 6 squares
static void drawRing(int16_t i)
{
  if (!objVis(i)) return;
  bool start = i >= START_NODE && lapMod(i - START_NODE) == 0;
  if (!start && (!i || i % RING_EVERY)) return;
  if (i < visBase || i >= visBase + MAXSEC - 2) return;
  const Sec &e = sec[secIdx(i)];
  int16_t wpx = (absI(e.rx) + absI(e.ry)) >> 1;
  Pt2 pv = ringPt2(e, pgm_read_word(&ringA[0]), 0);
  for (uint8_t k = 1; k < 6; k++)
  {
    Pt2 q = ringPt2(e, pgm_read_word(&ringA[k]), pgm_read_word(&ringB[k]));
    lineQ(pv.x, pv.y, q.x, q.y, 1);
    pv = q;
  }
  if (!start) return;
  // start / finish: an upright chequered panel hangs in the arch, facing the driver
  panelCell(e, -PANEL_A, PANEL_B, PANEL_A, PANEL_B + 2 * PANEL_H, false);
  if (wpx > 4)
    for (uint8_t r = 0; r < 2; r++)
      for (uint8_t c = r; c < 6; c += 2)
        panelCell(e, -PANEL_A + c * (PANEL_A / 3), PANEL_B + r * PANEL_H, -PANEL_A + (c + 1) * (PANEL_A / 3), PANEL_B + (r + 1) * PANEL_H, true);
}


// ---- crystals beside the track (DASH33): a leaning white shard with a black ridge and a smaller one leaning the other
// way, picked by a hash of the node number (one node in five, never two in a row), not in a loop ----
static uint16_t hash16(uint16_t i) { uint32_t h = (uint32_t)i * 2654435761UL; return (uint16_t)(h >> 16) ^ (uint16_t)(h >> 3); }
// (a * b) >> 8, at most 6000 (a crystal close by is huge)
NOINLINE static int16_t satMul8(int16_t a, int16_t b) { int32_t v = m16(a, b) >> 8; return v > 6000 ? 6000 : (int16_t)v; }
static int16_t spBx, spBy;                                      // the crystal's foot on the screen (Q2)
static Pt2 spTri[3];
NOINLINE static void spPt(uint8_t k, int16_t px, int16_t py)   // corner k: px right, py up from the foot, turned with the roll
{
  spTri[k].x = spBx + mul14(crolC, px) + mul14(crolS, py);
  spTri[k].y = spBy + mul14(crolS, px) - mul14(crolC, py);
}
NOINLINE static void drawSpire(int16_t i)
{
  if (!objVis(i) || inLoop(i)) return;                         // (none in a loop: they would climb the wall)
  uint16_t h = hash16(i);
  if ((h & 0xFF) >= 51) return;                                  // one node in five
  if ((hash16(i - 1) & 0xFF) < 51) return;                      // but never right after another one (no clusters)
  if (i < visBase || i >= visBase + MAXSEC - 2) return;
  const Sec &e = sec[secIdx(i)];
  int16_t w = roadHalf(i);
  int16_t m = unWidth(mag(e.rx, e.ry), w);                      // the screen size of the normal road width: the scale
  if (m < 6) return;
  int16_t lat = w + 4 * UNIT + (int16_t)((((h >> 8) & 15) * (9 * UNIT)) >> 4);
  if (h & 0x1000) lat = -lat;
  uint8_t k = (h >> 12) & 7;                                    // size
  int16_t sf = mul8(m, 142);                                    // screen Q2 per Q7 length, times 256
  int16_t fl = unWidth(mul8(lat, 142), w);                      // lat from the middle, against this road's half width
  int16_t dn = sf + (sf >> 1);                                  // the foot is 3 units below the road
  int16_t H = satMul8(535 + 120 * k, sf), hw = satMul8(130 + 29 * k, sf);   // height 3.6 * size, half base 0.9 * size
  spBx = e.cx + mul8(e.rx, fl) - mul14(crolS, dn);
  spBy = e.cy + mul8(e.ry, fl) + mul14(crolC, dn);
  if (spBx < -800 || spBx > 1800) return;
  int16_t lean = h & 0x2000 ? hw >> 1 : -(hw >> 1);
  spPt(0, -hw, 0); spPt(1, hw, 0); spPt(2, lean, H);            // the big one
  polyFill(spTri, 3);
  spPt(0, hw >> 2, 0); lineQ(spTri[0].x, spTri[0].y, spTri[2].x, spTri[2].y, 0);   // its ridge
  int16_t s = lean > 0 ? -hw - (hw >> 1) : hw + (hw >> 1);     // the small one, on the other side, leaning back
  spPt(0, s - (hw >> 1), 0); spPt(1, s + (hw >> 1), 0); spPt(2, s - lean, (H >> 1) + (H >> 3));
  polyFill(spTri, 3);
}
#endif
