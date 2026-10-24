#ifndef MODEL_H
#define MODEL_H

// Pods are small polygon models (models.h, made by tools/gen_assets.py). Every face is a white plane with a black outline.
// Faces are culled, sorted far to near and filled. Far away a pod is one triangle.

#include "road.h"

#define MAX_V 20
#define MAX_F 18
#define HALO 1                      // black border around a pod, in pixels
#define NEAR_Z 100                  // rivals further away than this are a white silhouette
#define FAR_Z 320                   // beyond this a pod is one triangle
#define CULL_SIGN 1                 // flips the culling if a model ever looks inside out

static int16_t mvZ[MAX_V], msx[MAX_V], msy[MAX_V], shx[3], shy[3];
static uint8_t fOff[MAX_F];          // offset of the face in the face list (every model's list is < 256 bytes)
static uint8_t hv[MAX_V + 2];        // convex hull of the projected pod (indices)
static int16_t fZ[MAX_F];

// convex hull of the projected vertices (monotone chain). The black halo of the pod is this hull, grown a bit.
static_assert(MDL0_NV <= MAX_V && MDL1_NV <= MAX_V && MDL2_NV <= MAX_V && MDL0_NF <= MAX_F && MDL1_NF <= MAX_F && MDL2_NF <= MAX_F, "model too big");

static int32_t hcross(uint8_t a, uint8_t b, uint8_t c)
{
  return (int32_t)(msx[b] - msx[a]) * (msy[c] - msy[a]) - (int32_t)(msy[b] - msy[a]) * (msx[c] - msx[a]);
}

NOINLINE static uint8_t buildHull(uint8_t nv)
{
  uint8_t ord[MAX_V], k = 0;
  for (uint8_t i = 0; i < nv; i++)
  {
    uint8_t o = i;
    while (o > 0 && msx[ord[o - 1]] > msx[i]) { ord[o] = ord[o - 1]; o--; }
    ord[o] = i;
  }
  for (uint8_t i = 0; i < nv; i++)
  {
    while (k >= 2 && hcross(hv[k - 2], hv[k - 1], ord[i]) <= 0) k--;
    hv[k++] = ord[i];
  }
  for (int8_t i = nv - 2, t = k + 1; i >= 0; i--)
  {
    while (k >= t && hcross(hv[k - 2], hv[k - 1], ord[i]) <= 0) k--;
    hv[k++] = ord[i];
  }
  return k - 1;
}

// the hull as a polygon, every corner pushed out from the middle by grow pixels
NOINLINE static void hullFill(uint8_t k, int8_t grow, uint8_t col)
{
  int16_t xs[12], ys[12], cx = 0, cy = 0;
  if (k > 12) k = 12;
  for (uint8_t i = 0; i < k; i++) { xs[i] = msx[hv[i]]; ys[i] = msy[hv[i]]; cx += xs[i]; cy += ys[i]; }
  cx /= k; cy /= k;
  for (uint8_t i = 0; i < k; i++)
  {
    xs[i] += (xs[i] > cx) ? grow : (xs[i] < cx ? -grow : 0);
    ys[i] += (ys[i] > cy) ? grow : (ys[i] < cy ? -grow : 0);
  }
  polyFill(xs, ys, k, col);
}

// the black outline of the hull
static void hullEdges(uint8_t k)
{
  for (uint8_t i = 0; i < k; i++)
  {
    uint8_t a = hv[i], b = hv[(i + 1 == k) ? 0 : i + 1];
    line(msx[a], msy[a], msx[b], msy[b], 0);
  }
}

// ox,oy,oz: where the model is, in camera space. yaw / roll / pitch: 8 bit angles
// midZ: beyond this distance only the silhouette is drawn (400 = always the full model)
// drop: how far the road is below the pod (0 = no shadow)
// Three levels of detail: near = every face, middle = a white silhouette, far = one triangle.
// All the model maths is 8 bit x 8 bit (muls): model coordinates stay below 100.
NOINLINE static void drawModel(uint8_t mi, int16_t ox, int16_t oy, int16_t oz, uint8_t yaw, uint8_t roll, uint8_t pitch, int16_t midZ, int16_t drop = 0)
{
  if (oz < ZNEAR + 12) return;
  uint8_t tier = (oz > FAR_Z) ? 2 : (oz > midZ ? 1 : 0);   // 1 = every face, but one scale for all vertices
  const int8_t *v = (const int8_t *)pgm_read_word(&mdlVerts[mi]);
  uint8_t nv = tier == 2 ? 3 : pgm_read_byte(&mdlNV[mi]);
  int8_t sr = sinA(roll), cr = cosA(roll), sp = sinA(pitch), cp = cosA(pitch), sy = sinA(yaw), cy = cosA(yaw);
  bool yawOnly = (roll == 0 && pitch == 0);
  int16_t inv0 = (int16_t)((uint16_t)(FOC * 256) / (uint16_t)oz);           // distant pods: one scale for every vertex
  int16_t cx0 = 64 + (int16_t)(((int32_t)ox * inv0) >> 8), cy0 = horizonY - (int16_t)(((int32_t)oy * inv0) >> 8);
  for (uint8_t i = 0; i < nv; i++)
  {
    int8_t x = pgm_read_byte(v++), y = pgm_read_byte(v++), z = pgm_read_byte(v++);
    int8_t y2 = y, z2 = z;
    if (!yawOnly)
    {
      int8_t x1 = (int8_t)(((int16_t)x * cr - (int16_t)y * sr) >> 7), y1 = (int8_t)(((int16_t)x * sr + (int16_t)y * cr) >> 7);   // roll
      y2 = (int8_t)(((int16_t)y1 * cp - (int16_t)z * sp) >> 7); z2 = (int8_t)(((int16_t)y1 * sp + (int16_t)z * cp) >> 7);       // pitch
      x = x1;
    }
    int8_t x3 = (int8_t)(((int16_t)x * cy + (int16_t)z2 * sy) >> 7), z3 = (int8_t)(((int16_t)z2 * cy - (int16_t)x * sy) >> 7);   // yaw
    mvZ[i] = oz + z3;
    if (tier == 0) proj(ox + x3, oy + y2, oz + z3, msx[i], msy[i]);
    else { msx[i] = cx0 + (int16_t)(((int16_t)x3 * inv0) >> 8); msy[i] = cy0 - (int16_t)(((int16_t)y2 * inv0) >> 8); }
  }
  if (tier == 2)                                              // far: one small triangle, with a one pixel black edge
  {
    planeFill(msx, msy, 3);
    return;
  }
  const uint8_t *f = (const uint8_t *)pgm_read_word(&mdlFaces[mi]);
  uint8_t nf = pgm_read_byte(&mdlNF[mi]), cnt = 0;
  uint8_t off = 0;
  for (uint8_t k = 0; k < nf; k++)
  {
    uint8_t hdr = pgm_read_byte(f + off), n = hdr & 15;
    uint8_t i0 = pgm_read_byte(f + off + 1), i1 = pgm_read_byte(f + off + 2), i2 = pgm_read_byte(f + off + 3);
    int32_t area = (int32_t)(msx[i1] - msx[i0]) * (msy[i2] - msy[i0]) - (int32_t)(msy[i1] - msy[i0]) * (msx[i2] - msx[i0]);
    if ((hdr & 0x10) || (CULL_SIGN > 0 ? area < 0 : area > 0))
    {
      uint8_t o = cnt;
      fZ[o] = (mvZ[i0] + mvZ[i1] + mvZ[i2]) / 3;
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
  // the white planes with black edges, far to near
  for (uint8_t k = 0; k < cnt; k++)
  {
    uint8_t n = pgm_read_byte(f + fOff[k]) & 15;
    int16_t xs[8], ys[8];
    for (uint8_t q = 0; q < n; q++)
    {
      uint8_t idx = pgm_read_byte(f + fOff[k] + 1 + q);
      xs[q] = msx[idx]; ys[q] = msy[idx];
    }
    planeFill(xs, ys, n);
  }
}

#endif
