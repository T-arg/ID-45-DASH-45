#ifndef MODEL_H
#define MODEL_H

// Pods are small polygon models (models.h, made by tools/gen_assets.py). Every face is a white plane with a black outline.
// Faces are culled, sorted far to near and filled. Far away a pod is one triangle.

#include "road.h"

#define MAX_V 24
#define MAX_F 24
#define HALO 2                      // black border around a pod, in pixels
#define CULL_SIGN 1                 // flips the culling if a model ever looks inside out

static int16_t mvZ[MAX_V], msx[MAX_V], msy[MAX_V], shx[3], shy[3];
static uint16_t fOff[MAX_F];
static int16_t fZ[MAX_F];

// ox,oy,oz: where the model is, in camera space. yaw / roll / pitch: 8 bit angles
// drop: how far the road is below the pod (0 = no shadow)
static void drawModel(uint8_t mi, int16_t ox, int16_t oy, int16_t oz, uint8_t yaw, uint8_t roll, uint8_t pitch, bool farLod, int16_t drop = 0)
{
  if (oz < ZNEAR + 12) return;
  const int8_t *v = (const int8_t *)pgm_read_word(&mdlVerts[mi]);
  uint8_t nv = farLod ? 3 : pgm_read_byte(&mdlNV[mi]);
  int16_t sr = sinA(roll), cr = cosA(roll), sp = sinA(pitch), cp = cosA(pitch), sy = sinA(yaw), cy = cosA(yaw);
  for (uint8_t i = 0; i < nv; i++)
  {
    int16_t x = (int8_t)pgm_read_byte(v++), y = (int8_t)pgm_read_byte(v++), z = (int8_t)pgm_read_byte(v++);
    int16_t x1 = (x * cr - y * sr) >> 7, y1 = (x * sr + y * cr) >> 7;       // roll
    int16_t y2 = (y1 * cp - z * sp) >> 7, z2 = (y1 * sp + z * cp) >> 7;     // pitch
    int16_t x3 = (x1 * cy + z2 * sy) >> 7, z3 = (z2 * cy - x1 * sy) >> 7;   // yaw
    mvZ[i] = oz + z3;
    proj(ox + x3, oy + y2, oz + z3, msx[i], msy[i]);
    if (i < 3) proj(ox + x3, oy - drop, oz + z3, shx[i], shy[i]);
  }
  if (drop)                                                   // the shadow on the road: a black triangle
  {
    int16_t cx = (shx[0] + shx[1] + shx[2]) / 3, cy = (shy[0] + shy[1] + shy[2]) / 3;
    int16_t xs[3], ys[3];
    for (uint8_t q = 0; q < 3; q++)
    {
      xs[q] = shx[q] + ((shx[q] > cx) ? HALO : (shx[q] < cx ? -HALO : 0));
      ys[q] = shy[q] + ((shy[q] > cy) ? HALO : (shy[q] < cy ? -HALO : 0));
    }
    polyFill(xs, ys, 3, 0);
  }
  if (farLod)
  {
    int16_t xs[3] = { msx[0], msx[1], msx[2] }, ys[3] = { msy[0], msy[1], msy[2] };
    polyFill(xs, ys, 3, 1);
    return;
  }
  const uint8_t *f = (const uint8_t *)pgm_read_word(&mdlFaces[mi]);
  uint8_t nf = pgm_read_byte(&mdlNF[mi]), cnt = 0;
  uint16_t off = 0;
  for (uint8_t k = 0; k < nf; k++)
  {
    uint8_t hdr = pgm_read_byte(f + off), n = hdr & 15;
    uint8_t i0 = pgm_read_byte(f + off + 1), i1 = pgm_read_byte(f + off + 2), i2 = pgm_read_byte(f + off + 3);
    int32_t area = (int32_t)(msx[i1] - msx[i0]) * (msy[i2] - msy[i0]) - (int32_t)(msy[i1] - msy[i0]) * (msx[i2] - msx[i0]);
    if ((hdr & 0x10) || (CULL_SIGN > 0 ? area < 0 : area > 0))
    {
      uint16_t o = cnt;
      fZ[o] = (mvZ[i0] + mvZ[i1] + mvZ[i2]) / 3;
      fOff[o] = off;
      while (o > 0 && fZ[o - 1] < fZ[o])                     // insertion sort, far first
      {
        int16_t tz = fZ[o]; fZ[o] = fZ[o - 1]; fZ[o - 1] = tz;
        uint16_t to = fOff[o]; fOff[o] = fOff[o - 1]; fOff[o - 1] = to;
        o--;
      }
      cnt++;
    }
    off += n + 1;
  }
  // pass 1: a black halo, every face grown by one pixel, so the pod stands out on the white road
  for (uint8_t k = 0; k < cnt; k++)
  {
    uint8_t n = pgm_read_byte(f + fOff[k]) & 15;
    int16_t xs[8], ys[8], cx = 0, cy = 0;
    for (uint8_t q = 0; q < n; q++)
    {
      uint8_t idx = pgm_read_byte(f + fOff[k] + 1 + q);
      xs[q] = msx[idx]; ys[q] = msy[idx]; cx += xs[q]; cy += ys[q];
    }
    cx /= n; cy /= n;
    for (uint8_t q = 0; q < n; q++)
    {
      xs[q] += (xs[q] > cx) ? HALO : (xs[q] < cx ? -HALO : 0);
      ys[q] += (ys[q] > cy) ? HALO : (ys[q] < cy ? -HALO : 0);
    }
    polyFill(xs, ys, n, 0);
  }
  // pass 2: the white planes with black edges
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
