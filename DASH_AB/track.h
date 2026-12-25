#ifndef TRACK_H
#define TRACK_H

// The tracks: per track a row of road pieces (straight, curve, bendy), a row of hill pieces and a row of width pieces (tracks.h, made by
// tools/pack_tracks.py from tools/tracks_pieces.py, which the track editor v3 writes). makeNode works out the turn and
// the climb of each new node from the piece it lies in; the nodes are kept in a ring of 32.

#include "fix.h"
#include "tracks.h"

#define LAP_NODES 360
// i % LAP_NODES without a division (a call of ~200 cycles): a few subtractions (the nodes of a race stay below 4 laps)
NOINLINE static uint16_t lapMod(uint16_t i) { if (i >= 4 * LAP_NODES) i %= LAP_NODES; while (i >= LAP_NODES) i -= LAP_NODES; return i; }
#define LAPS 3

#ifndef TRK
#define TRK 0
#endif
static uint8_t trackNo = TRK;
static const uint8_t *trkP;                // this track's record in trkData (set by trackReset)
static uint16_t corkRcp;                   // 65536 / corkscrew length

struct Node { int32_t x, z; int16_t y; uint16_t h; int16_t b; };   // position (Q7), heading, bank (angles)
#define NODE_RING 32
static Node nodes[NODE_RING];
static uint16_t nodeMade;                  // nodes 0 .. nodeMade-1 exist (the last NODE_RING of them in the ring)
static int16_t lastDh, lastDy;             // turn and climb from the last node to the next one

NOINLINE static uint16_t easeTurn(int16_t t) { return (uint16_t)(mulq(mulq(t, t), 24576 - t) << 3); }   // t 0..1 (Q14): one eased full turn
static uint16_t corkStart() { return pgm_read_byte(trkP) * 2; }
// roll of node k in the corkscrew: one full turn (65536), eased in and out (it turns right: the road ahead climbs up
// the right side; with bit 7 of the radius byte the turn is negative: it turns left); 0 outside it
static bool mirror;                         // (DASH40) mirrored: every bend, the corkscrew and the side marks the other way
static uint16_t corkPsi(uint16_t k)
{
  uint16_t j = lapMod(k);
  uint16_t st = corkStart();
  j = j >= st ? j - st : j + LAP_NODES - st;
  if (j >= pgm_read_byte(trkP + 1)) return 0;
  uint16_t t = easeTurn((int16_t)((j * corkRcp) >> 2));        // 0 .. 1 in Q14
  return (pgm_read_byte(trkP + 2) >> 7) ^ mirror ? -t : t;       // (radius byte bit 7: the other way round)
}
// the swing of the road's centre around the axis above it (the road's own roll takes the axis along)
static void corkSwing(uint16_t psi, uint16_t h, int16_t &sx, int16_t &sy, int16_t &sz)
{
  int16_t r = (pgm_read_byte(trkP + 2) & 0x7F) * 4;
  int16_t lat = -mulq(r, isin(psi));
  sy = r - mulq(r, icos(psi));
  sx = mulq(lat, icos(h)); sz = -mulq(lat, isin(h));
}

// the turn (angle units) or the climb (Q7) at node k of the lap. A piece of length L with b bends of angle a follows
// a * b * pi / (2 L) * sin(b * pi * (k + 0.5) / L): every bend turns a (hills: one bend, a = the height change).
// road pieces {length, angle / 4, bends}: 4 degrees = 728.18 angle units, so a * pi / 2 = a * 1143.8;
// hill pieces {length, height in units}: 1 unit = 128 (Q7), so h * pi / 2 = h * 201.06. Past the last piece: 0.
NOINLINE static int16_t pieceVal(bool hill, uint16_t k)
{
  uint8_t n = pgm_read_byte(trkP + 3);
  const uint8_t *p = trkP + 6;
  if (hill) { p += n * 3; n = pgm_read_byte(trkP + 4); }
  uint8_t L;
  for (;; p += hill ? 2 : 3)
  {
    if (!n--) return 0;
    L = pgm_read_byte(p);
    if (k < L) break;
    k -= L;
  }
  int8_t a = pgm_read_byte(p + 1);
  uint8_t b = hill ? 1 : pgm_read_byte(p + 2) & 15;            // (the high bits of a road piece's bends: its mark)
  if (!b) return 0;
  int16_t s = isin((uint16_t)(((uint32_t)((2 * k + 1) * b) << 14) / L));
  int32_t v = (int32_t)(a * b) * s;                             // a * b * sin, Q14
  return (int16_t)((((v >> 7) * (hill ? 201 : 1144)) / L) >> 7);
}
// the road piece at node i: its bytes (0 past the last piece); pcK = node i within it, pcL = its length
static uint8_t pcK, pcL;
NOINLINE static const uint8_t *pieceAt(uint16_t i)
{
  uint16_t k = lapMod(i);
  const uint8_t *p = trkP + 6;
  for (uint8_t n = pgm_read_byte(trkP + 3); n; n--, p += 3)
  {
    uint8_t L = pgm_read_byte(p);
    if (k < L) { pcK = k; pcL = L; return p; }
    k -= L;
  }
  return 0;
}
// the mark of the road piece at node i: 0 none, else bits 4-5 the kind (1 fuel, 2 turbo), bits 6-7 the part of the road
// it covers (0 the left half, 1 the right half, 2 the middle). A mark lies on the first nodes of its piece only:
// 10 for a fuel zebra, 3 for a turbo pad. Kind 3 is a loop (the whole piece, see loopLift): no mark on the road.
#define MARK_FUEL 0x10
#define MARK_LOOP 0x30
NOINLINE static uint8_t pieceMark(uint16_t i)
{
  const uint8_t *p = pieceAt(i);
  if (!p) return 0;
  uint8_t m = pgm_read_byte(p + 2) & 0xF0, kd = m & 0x30;
  if (mirror && kd && m < 0x80) m ^= 0x40;                      // (mirrored: left and right swap, the middle stays)
  return kd != MARK_LOOP && pcK < (kd == MARK_FUEL ? 10 : 3) ? m : 0;
}
// a loop (a fake one): node i lies in a loop piece. Seen from the pod at node pn the road ahead in the loop bends up
// into a wall: lift = 24 d * d (Q7), d = nodes from the pod or from the loop's start, whichever is nearer
static bool inLoop(uint16_t i) { const uint8_t *p = pieceAt(i); return p && (pgm_read_byte(p + 2) & 0x30) == MARK_LOOP; }
static uint16_t loopPn;                     // the pod's node, for loopLift (set by the camera every frame)
static int16_t loopLift(uint16_t i)
{
  uint16_t pn = loopPn;
  if (i <= pn || !inLoop(i)) return 0;
  uint8_t d = i - pn < pcK ? i - pn : pcK;
  return 24 * d * d;
}
// where a mark lies across the road: from, to (Q14 of the half width; - = left)
static const int16_t PROGMEM markSide[3][2] = { { -12000, -1500 }, { 1500, 12000 }, { -5000, 5000 } };
// half the road width (Q7) at node i. Width pieces {length, half width / 4}: the width eases (smoothstep) from the one
// before (for the first piece: the last one, so a lap joins the next) to the piece's own; past the last piece it stays.
// No width pieces: RW everywhere.
NOINLINE static int16_t roadHalf(uint16_t i)
{
  uint8_t n = pgm_read_byte(trkP + 5);
  if (!n) return RW;
  const uint8_t *p = trkP + 6 + pgm_read_byte(trkP + 3) * 3 + pgm_read_byte(trkP + 4) * 2;
  uint8_t w0 = pgm_read_byte(p + n * 2 - 1), w1, L;
  uint16_t k = lapMod(i);
  for (;; p += 2, w0 = w1)
  {
    if (!n--) return w0 * 4;
    L = pgm_read_byte(p); w1 = pgm_read_byte(p + 1);
    if (k < L) break;
    k -= L;
  }
  if (w1 == w0) return w0 * 4;                                  // (DASH37: no change of width here, most of a track: no division)
  uint16_t f = ((2 * k + 1) << 7) / L;                          // (k + 0.5) / L in Q8, below 256 (16 bit: k < L < 256)
  uint16_t s = (((f * f) >> 8) * ((384 - f) >> 1)) >> 6;       // smoothstep t * t * (3 - 2 t), Q8, all 16 bit
  return w0 * 4 + (((int16_t)(w1 - w0) * (int16_t)s) >> 6);
}
// v * RW / w: undoes the road width in a screen vector, for what keeps its own size (pods, spires)
// (DASH37: the tracks are wide almost everywhere, so this divided at every call: now v * (RW / w), with RW / w (Q14)
// worked out once per width. It can differ by 1 (a quarter pixel) from the exact v * RW / w.)
static int16_t uwW, uwK;
NOINLINE static int16_t unWidth(int16_t v, int16_t w)
{
  if (w == RW) return v;
  if (w != uwW) { uwW = w; uwK = (int16_t)(((int32_t)RW << 14) / w); }
  return mul14(v, uwK);
}

NOINLINE static void makeNode()
{
  uint16_t k = nodeMade;
  uint16_t ki = lapMod(k);
  int16_t dh = pieceVal(false, ki), dy = pieceVal(true, ki);
  if (mirror) dh = -dh;
  Node n;
  int16_t qx = 0, qy = 0, qz = 0;
  if (k == 0) { n.x = 0; n.z = 0; n.y = 0; n.h = 0; }
  else
  {
    const Node &q = nodes[(k - 1) & (NODE_RING - 1)];
    corkSwing(corkPsi(k - 1), q.h, qx, qy, qz);                             // the node's own swing is not part of the path
    uint16_t hm = q.h + lastDh / 2;
    n.x = q.x - qx + (((int32_t)DS * isin(hm)) >> 14);
    n.z = q.z - qz + (((int32_t)DS * icos(hm)) >> 14);
    n.y = q.y - qy + lastDy;
    n.h = q.h + lastDh;
  }
  int16_t b = dh * 5;                                          // bank: 5 times the turn, at most half a radian (|dh| < 2600)
  if (b > 5215) b = 5215;
  if (b < -5215) b = -5215;
  int16_t sx, sy, sz;
  uint16_t psi = corkPsi(k);
  corkSwing(psi, n.h, sx, sy, sz);
  n.x += sx; n.z += sz; n.y += sy;
  n.b = (int16_t)(uint16_t)((uint16_t)b + psi);
  nodes[k & (NODE_RING - 1)] = n;
  lastDh = dh; lastDy = dy;
  nodeMade++;
}
static void trackReset()
{
  const uint8_t *p = trkData;
  for (uint8_t t = trackNo; t; t--) p += 6 + pgm_read_byte(p + 3) * 3 + (pgm_read_byte(p + 4) + pgm_read_byte(p + 5)) * 2;
  trkP = p;
  corkRcp = 65536UL / pgm_read_byte(p + 1);
  nodeMade = 0; makeNode(); makeNode();
}
static const Node &node(uint16_t i)
{
  while (nodeMade <= i + 1) makeNode();
  return nodes[i & (NODE_RING - 1)];
}

// a place on the track, s = node index * 256 + fraction: position, and the forward / right / up directions (Q14)
struct Frame { int32_t x, z; int16_t y; V3 R, U; int16_t b; };   // a place on the road: position, right and up, bank
NOINLINE static void frameAt(int32_t s, Frame &fr)
{
  if (s < 0) s = 0;
  uint16_t i = (uint16_t)(s >> 8);
  uint8_t t = s & 255;
  const Node &a = node(i);
  const Node &b = node(i + 1);
  fr.x = a.x + mul8((int16_t)(b.x - a.x), t);                  // (nodes are 2 units apart: the steps fit 16 bits)
  fr.z = a.z + mul8((int16_t)(b.z - a.z), t);
  fr.y = a.y + mul8(b.y - a.y, t);
  uint16_t h = a.h + mul8((int16_t)(b.h - a.h), t);
  int16_t bk = a.b + mul8(b.b - a.b, t);
  int16_t sh = isin(h), ch = icos(h), sb = isin(bk), cb = icos(bk);
  fr.R.x = mulq(ch, cb); fr.R.y = -sb; fr.R.z = -mulq(sh, cb);
  fr.U.x = mulq(ch, sb); fr.U.y = cb; fr.U.z = -mulq(sh, sb);
  fr.b = bk;
}
static void nodeDirs(const Node &n, V3 &R, V3 &U)             // right and up of a node (no pitch, like the mockup)
{
  int16_t sh = isin(n.h), ch = icos(n.h), sb = isin(n.b), cb = icos(n.b);
  R.x = mulq(ch, cb); R.y = -sb; R.z = -mulq(sh, cb);
  U.x = mulq(ch, sb); U.y = cb; U.z = -mulq(sh, sb);
}

#endif
