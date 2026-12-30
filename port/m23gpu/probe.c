// Order and addresses from Linux (gcc-sm6350.c, gpucc-sm6350.c, a6xx_gmu.xml), where this GPU works on this phone. Each step is
// checked before the next block is touched: reading a block without clock or power hangs the phone.
#include "probe.h"
#define GCC       0x00100000u
#define CFG_AHB   (GCC + 0x45004)
#define MEMNOC    (GCC + 0x4500C)
#define SNOC_DVM  (GCC + 0x45014)
#define GPUCC     0x03D90000u
#define G_GX      (GPUCC + 0x100C)
#define G_CX      (GPUCC + 0x106C)
#define G_AHB     (GPUCC + 0x1078)
#define G_GMU     (GPUCC + 0x1098)
#define G_CXO     (GPUCC + 0x109C)
#define G_CXSTAT  (GPUCC + 0x1540)
#define GMU_CNT   (0x03D00000u + 0x1F888 * 4)
#define SMMU      0x03D40000u

typedef struct { u32 a, v; } save_t;
static void set (const io_t *io, save_t *s, int *n, u32 a, u32 clr, u32 or)
{
    u32 v = io->rd (a);
    s[*n].a = a; s[*n].v = v; (*n)++;
    io->wr (a, (v & ~clr) | or);
}
static int wait (const io_t *io, u32 a, u32 mask, u32 val)
{
    for (int i = 0; i < 500; i++) { if ((io->rd (a) & mask) == val) return 1; io->us (10); }
    return 0;
}

// 0 = every step up to "stage" passed; otherwise the number of the step that failed
int gpu_probe (const io_t *io, int stage, u32 *r)
{
    save_t s[8]; int n = 0, bad = 0;
    for (int i = 0; i < R_MAX; i++) r[i] = 0;
    // 1: only look at the main clock controller, which is always on
    r[R_STAGE] = 1;
    r[R_CFGAHB] = io->rd (CFG_AHB);
    if (stage < 2) goto out;
    // 2: bus clock to the GPU's clock controller, then read that
    r[R_STAGE] = 2;
    set (io, s, &n, CFG_AHB, 0, 1);
    if (!wait (io, CFG_AHB, 0x80000000u, 0)) { bad = 2; goto out; }
    r[R_CFGAHB] = io->rd (CFG_AHB);
    r[R_CXPWR] = io->rd (G_CXSTAT);
    r[R_GXPWR] = io->rd (G_GX);
    if (stage < 3) goto out;
    // 3: power for the always-on half and its clocks
    r[R_STAGE] = 3;
    // The AHB clock belongs to this half, so it only runs once the power is on (first try on the phone: 0x80000001 before that)
    set (io, s, &n, G_AHB, 0, 1);
    set (io, s, &n, G_CX, 1, 0);
    if (!wait (io, G_CXSTAT, 0x80000000u, 0x80000000u)) { r[R_CXPWR] = io->rd (G_CXSTAT); bad = 4; goto out; }
    r[R_CXPWR] = io->rd (G_CXSTAT);
    io->us (100);
    if (!wait (io, G_AHB, 0x80000000u, 0)) { r[R_GPUAHB] = io->rd (G_AHB); bad = 3; goto out; }
    r[R_GPUAHB] = io->rd (G_AHB);
    set (io, s, &n, G_CXO, 0, 1);
    set (io, s, &n, G_GMU, 0, 1);
    if (!wait (io, G_CXO, 0x80000000u, 0) || !wait (io, G_GMU, 0x80000000u, 0)) { r[R_GMUCLK] = io->rd (G_GMU); bad = 5; goto out; }
    r[R_GMUCLK] = io->rd (G_GMU);
    if (stage < 4) goto out;
    // 4: the counter inside the GPU, twice, 10 ms apart: 19.2 MHz gives about 192000
    r[R_STAGE] = 4;
    { u32 c = io->rd (GMU_CNT); io->us (10000); r[R_CNT] = io->rd (GMU_CNT) - c; }
    if (r[R_CNT] < 150000 || r[R_CNT] > 300000) { bad = 6; goto out; }
    if (stage < 5) goto out;
    // 5: the GPU's own memory unit, read only
    r[R_STAGE] = 5;
    set (io, s, &n, MEMNOC, 0, 1);
    set (io, s, &n, SNOC_DVM, 0, 1);
    if (!wait (io, SNOC_DVM, 0x80000000u, 0)) { bad = 7; goto out; }
    io->us (100);
    r[R_SMMU0] = io->rd (SMMU + 0x20);
    r[R_SMMU7] = io->rd (SMMU + 0x3C);
    if (r[R_SMMU0] == 0 || r[R_SMMU0] == 0xFFFFFFFFu) bad = 8;
out:
    // everything back as it was, last change first
    while (n > 0) { n--; io->wr (s[n].a, s[n].v); io->us (5); }
    r[R_FAIL] = (u32)bad;
    return bad;
}
