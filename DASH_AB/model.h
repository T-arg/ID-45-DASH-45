#ifndef MODEL_H
#define MODEL_H

// Pods are small polygon models (models.h, made by tools/gen_assets.py). Every face is a white plane with a black outline.
// Faces are culled, sorted far to near and filled. Far away a pod is one triangle.

#include "road.h"

#define MAX_V 12
#define MAX_F 14
#define FAR_Z 320                   // beyond this a pod is one triangle
#define RIVAL_NEAR 40               // a rival is drawn face by face only this close

#define RIVAL_FAR 160               // further it is one small triangle
#define CULL_SIGN 1                 // flips the culling if a model ever looks inside out

static int8_t mvZ[MAX_V];            // depth of the vertex relative to the pod's middle: only used to sort the faces
static int16_t msx[MAX_V], msy[MAX_V];
static uint8_t fOff[MAX_F];          // offset of the face in the face list (every model's list is < 256 bytes)
static int16_t fZ[MAX_F];

static_assert(MDL0_NV <= MAX_V && MDL1_NV <= MAX_V && MDL2_NV <= MAX_V && MDL0_NF <= MAX_F && MDL1_NF <= MAX_F && MDL2_NF <= MAX_F, "model too big");

// turn a model point (or normal) by roll, pitch and yaw (8 bit angles)
struct Rot { int8_t sr, cr, sp, cp, sy, cy; bool yawOnly; };
static void rotPt(const Rot &r, int8_t &x, int8_t &y, int8_t &z)
{
  int8_t y2 = y, z2 = z;
  if (!r.yawOnly)
  {
    int8_t x1 = (int8_t)(((int16_t)x * r.cr - (int16_t)y * r.sr) >> 7), y1 = (int8_t)(((int16_t)x * r.sr + (int16_t)y * r.cr) >> 7);   // roll
    y2 = (int8_t)(((int16_t)y1 * r.cp - (int16_t)z * r.sp) >> 7); z2 = (int8_t)(((int16_t)y1 * r.sp + (int16_t)z * r.cp) >> 7);       // pitch
    x = x1;
  }
  int8_t x3 = (int8_t)(((int16_t)x * r.cy + (int16_t)z2 * r.sy) >> 7), z3 = (int8_t)(((int16_t)z2 * r.cy - (int16_t)x * r.sy) >> 7);   // yaw
  x = x3; y = y2; z = z3;
}

// The outline of the projected points (convex hull, monotone chain). The sorted point list lives in mvZ, the hull in fOff, both free then.
// ox,oy,oz: where the model is, in camera space. yaw / roll / pitch: 8 bit angles
// midZ: beyond this distance only the silhouette is drawn (400 = always the full model)
// drop: how far the road is below the pod (0 = no shadow)
// Three levels of detail: near = every face, middle = a white silhouette, far = one triangle.
// All the model maths is 8 bit x 8 bit (muls): model coordinates stay below 100.
NOINLINE static void drawModel(uint8_t mi, int16_t ox, int16_t oy, int16_t oz, uint8_t yaw, uint8_t roll, uint8_t pitch)
{
  if (oz < ZNEAR + 12) return;
  uint8_t tier = planeInv ? (oz > RIVAL_FAR ? 2 : (oz > RIVAL_NEAR ? 1 : 0)) : (oz > FAR_Z ? 2 : 0);   // 1 = triangle and lines, 2 = far: one triangle (1 and 2: one scale for all vertices)
  const uint8_t *v = (const uint8_t *)pgm_read_word(&mdlVerts[mi]);
  uint8_t nv = tier == 2 ? 3 : pgm_read_byte(&mdlNV[mi]);
  Rot rot = { sinA(roll), cosA(roll), sinA(pitch), cosA(pitch), sinA(yaw), cosA(yaw), (roll == 0 && pitch == 0) };
  int16_t inv0 = (int16_t)((uint16_t)(FOC * 256) / (uint16_t)oz);           // distant pods: one scale for every vertex
  int16_t cx0 = 64 + (int16_t)(((int32_t)ox * inv0) >> 8), cy0 = horizonY - (int16_t)(((int32_t)oy * inv0) >> 8);
  for (uint8_t i = 0; i < nv; i++)
  {
    int8_t x = (int8_t)(pgm_read_byte(v++) - MDL_OX), y = (int8_t)(pgm_read_byte(v++) - MDL_OY), z = (int8_t)(pgm_read_byte(v++) - MDL_OZ);
    rotPt(rot, x, y, z);
    mvZ[i] = z;
    if (tier == 0) proj(ox + x, oy + y, oz + z, msx[i], msy[i]);
    else { msx[i] = cx0 + (int16_t)(((int16_t)x * inv0) >> 8); msy[i] = cy0 - (int16_t)(((int16_t)y * inv0) >> 8); }
  }
  if (tier == 2)                                              // far: one small triangle, with a one pixel black edge
  {
    planeFill(msx, msy, 3);
    return;
  }
  const uint8_t *f = (const uint8_t *)pgm_read_word(&mdlFaces[mi]);
  uint8_t nf = pgm_read_byte(&mdlNF[mi]), cnt = 0;
  if (tier == 1)                                              // middle: the outline filled, then every line of the pod once
  {
    planeFill(msx, msy, 3);   // the outline (further away: just the far triangle), then the lines
    uint8_t o = 0;
    for (uint8_t k = 0; k < nf; k++)
    {
      uint8_t n = pgm_read_byte(f + o++) & 15;
      for (uint8_t q = 0; q < n; q++)
      {
        uint8_t a = pgm_read_byte(f + o + q), b = pgm_read_byte(f + o + (q + 1 == n ? 0 : q + 1));
        if (a < b) line(msx[a], msy[a], msx[b], msy[b], 1);
      }
      o += n;
    }
    return;
  }
  uint8_t off = 0;
  for (uint8_t k = 0; k < nf; k++)
  {
    uint8_t hdr = pgm_read_byte(f + off), n = hdr & 15;
    uint8_t i0 = pgm_read_byte(f + off + 1), i1 = pgm_read_byte(f + off + 2), i2 = pgm_read_byte(f + off + 3);
    int32_t area = (int32_t)(msx[i1] - msx[i0]) * (msy[i2] - msy[i0]) - (int32_t)(msy[i1] - msy[i0]) * (msx[i2] - msx[i0]);
    if ((hdr & 0x10) || (CULL_SIGN > 0 ? area < 0 : area > 0))
    {
      uint8_t o = cnt;
      fZ[o] = mvZ[i0] + mvZ[i1] + mvZ[i2];
      fOff[o] = off;
      while (o > 0 && fZ[o - 1] < fZ[o])                     // insertion sort, far first
      {
        int16_t tz = fZ[o]; fZ[o] = fZ[o - 1]; fZ[o - 1] = tz;
        uint8_t to = fOff[o]; fOff[o] = fOff[o - 1]; fOff[o - 1] = to;
        o--;
      }
      cnt++;
    }
    off += n + 1;
  }
  // the faces, far to near: every face a plain plane with an outline (white with black lines, black with white lines for the rivals)
  for (uint8_t k = 0; k < cnt; k++)
  {
    uint8_t n = pgm_read_byte(f + fOff[k]) & 15;
    int16_t xs[4], ys[4];                                     // (no face has more than 4 corners)
    for (uint8_t q = 0; q < n; q++)
    {
      uint8_t idx = pgm_read_byte(f + fOff[k] + 1 + q);
      xs[q] = msx[idx]; ys[q] = msy[idx];
    }
    planeFill(xs, ys, n);
  }
}

#endif
