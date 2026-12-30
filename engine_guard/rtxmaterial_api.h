/*
 * Copyright (c) 2026 native-loader contributors.
 * SPDX-License-Identifier: MIT
 */
/* What only the game's material says about a draw (ADR 0658 of the GMod native loader project). A Direct3D 9 draw of
   Source carries a texture and a tint, but not which texels take the tint ($blendtintbybasealpha), nor how wide the
   pupil of an EyeRefract eye is ($dilation). The runtime asks where a draw needs it: for a tint other than white, and
   for such an eye. The GMod native loader's engine guard answers. It has this file too, byte for byte. */
#ifndef RTXMATERIAL_API_H
#define RTXMATERIAL_API_H
#include <stdint.h>

#define RTXMATERIAL_API_VERSION 1u

/* Which texels take the draw's tint. */
#define RTXMATERIAL_TINT_ALL 0u
#define RTXMATERIAL_TINT_BY_ALPHA 1u  /* each as much as the texture's alpha says */
#define RTXMATERIAL_TINT_NONE 2u

typedef struct rtxmaterial_Draw {
  uint32_t structSize;    /* sizeof(rtxmaterial_Draw), set by the runtime */
  uint32_t tint;          /* RTXMATERIAL_TINT_* */
  float pupilDilation;    /* 0 narrow, 0.5 as the iris is painted, 1 wide */
} rtxmaterial_Draw;

#ifdef __cplusplus
extern "C" {
#endif
/* Describes the material of the draw that the calling thread is making: 1 with the answer in *draw, or 0 when the
   material cannot be told, and *draw is left alone. The runtime calls it inside Direct3D 9 draw calls, so it must
   neither draw nor wait for another thread. */
typedef int (*rtxmaterial_DescribeDrawFn)(rtxmaterial_Draw* draw);
/* RTXMATERIAL_API_VERSION. */
typedef uint32_t (*rtxmaterial_GetApiVersionFn)(void);
/* Who describes the draws of this process, NULL for nobody. Returns who did before. */
typedef rtxmaterial_DescribeDrawFn (*rtxmaterial_SetDescribeDrawFn)(rtxmaterial_DescribeDrawFn describe);
#ifdef __cplusplus
}
#endif
#endif
