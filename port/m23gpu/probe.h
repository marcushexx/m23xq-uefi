// GPU power probe for the SM7225 (Adreno 619): turns on the always-on (CX) half of the GPU, reads it, puts everything back.
#pragma once
typedef unsigned int u32;
typedef struct { u32 (*rd)(u32 a); void (*wr)(u32 a, u32 v); void (*us)(u32 n); } io_t;
enum { R_STAGE, R_CFGAHB, R_GPUAHB, R_CXPWR, R_GMUCLK, R_CNT, R_SMMU0, R_SMMU7, R_GXPWR, R_FAIL, R_MAX };
int gpu_probe (const io_t *io, int stage, u32 *r);
