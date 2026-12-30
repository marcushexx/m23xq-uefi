// Same order and values as Linux (a6xx_gmu.c legacy path, gpucc-sm6350.c, gcc-sm6350.c), which runs this GPU on this phone.
#include "gx.h"
#define GCC(o)   (0x00100000u + (o))
#define CC(o)    (0x03D90000u + (o))
#define GMU(o)   (0x03D00000u + (o) * 4)
#define RSCC(o)  (0x03D8D000u + (o) * 4)
#define PDC(o)   (0x0B290000u + (o) * 4)
#define SEQ(o)   (0x0B490000u + (o) * 4)
#define SMMU     0x03D40000u
#define CMDDB    0x80860000u
#define OFF      0x80000000u
#define IOVA     0x60000000u
typedef unsigned short u16_t;

typedef struct { u32 a, v; } save_t;
static void set (const gx_t *g, save_t *s, int *n, u32 a, u32 clr, u32 or)
{
    u32 v = g->rd (a);
    s[*n].a = a; s[*n].v = v; (*n)++;
    g->wr (a, (v & ~clr) | or);
}
static int wait (const gx_t *g, u32 a, u32 mask, u32 val, u32 us)
{
    for (u32 t = 0; ; t += 20) { if ((g->rd (a) & mask) == val) return 1; if (t >= us) return 0; g->us (20); }
}

// Index of the first voltage level >= want in the phone's own table (cmd-db); clamp = highest if none
static int arc (const gx_t *g, u32 id0, u32 id1, u32 want, int clamp, u32 *lvl)
{
    if (g->rd (CMDDB + 4) != 0x0C0330DBu) return -1;
    for (int i = 0; i < 8; i++)
    {
        u32 h = CMDDB + 8 + 16 * i, a = g->rd (h), b = g->rd (h + 4), cnt = b >> 16, ho = a >> 16, dof = b & 0xFFFF;
        if (!(a & 0xFFFF)) break;
        if (cnt > 256) return -1;
        for (u32 j = 0; j < cnt; j++)
        {
            u32 e = CMDDB + 8 + 128 + 8 + ho + 24 * j, lo;
            if ((e & 3) || e > CMDDB + 0x1FF00) return -1;
            if (g->rd (e) != id0 || g->rd (e + 4) != id1) continue;
            lo = g->rd (e + 20);
            u32 len = (lo & 0xFFFF) / 2, d = CMDDB + 8 + 128 + 8 + dof + (lo >> 16), k, v = 0;
            if (len == 0 || len > 16 || d > CMDDB + 0x1FF00) return -1;
            for (k = 0; k < len; k++)
            {
                u32 x = d + 2 * k; v = (g->rd (x & ~3u) >> ((x & 2) * 8)) & 0xFFFF;
                if (k && v == 0) { k = len; break; }
                if (v >= want) { *lvl = v; return (int)k; }
            }
            if (!clamp) return -1;
            *lvl = v; return (int)len - 1;
        }
    }
    return -1;
}

// The GMU (stream 5) and the GPU (stream 0) see only 45 pages of ours at 0x60000000; everything else from the GPU faults inside its own SMMU
static int no_tlb (const gx_t *g) { g->wr (SMMU + 0x68, 0); g->wr (SMMU + 0x6C, 0); g->wr (SMMU + 0x70, 0); return wait (g, SMMU + 0x74, 1, 0, 10000); }
static int smmu (const gx_t *g, save_t *s, int *n, u32 *id1, u32 *cb)
{
    u32 id0 = g->rd (SMMU + 0x20), ps, i, nsmr = id0 & 0xFF; u64 p = g->buf_pa;
    *id1 = g->rd (SMMU + 0x24);
    ps = (*id1 & OFF) ? 0x10000 : 0x1000;
    if (!(g->rd (SMMU + 0x28) & (1u << 12))) return 0;          // needs the 64-bit 4 KB table format
    if (!(id0 & (1u << 27)) || !nsmr || (*id1 & 0xFF) < 2) return 0;
    *cb = SMMU + (2u << ((*id1 >> 28) & 7)) * ps + ps;          // context bank 1
    if (*cb >= SMMU + 0x20000) return 0;
    g->buf[2 * 1] = (u32)(p + 0x1000) | 3; g->buf[2 * 1 + 1] = (u32)((p + 0x1000) >> 32);
    g->buf[1024 + 2 * 256] = (u32)(p + 0x2000) | 3; g->buf[1024 + 2 * 256 + 1] = (u32)((p + 0x2000) >> 32);
    for (i = 0; i < WIN_PAGES; i++) { u64 q = p + 0x3000 + 0x1000 * i; g->buf[2048 + 2 * i] = (u32)q | 0xE43; g->buf[2048 + 2 * i + 1] = (u32)(q >> 32); }
    for (i = 0; i < g->vid_pages && i < VID_TABS * 512; i++)     // the big memory, page by page: it does not have to be one piece
    {
        u64 q = g->vid[i] << 12, t = p + 0x1000 * (VID_PAGE + i / 512); u32 k = 1024 * VID_PAGE + 2 * i;
        if (!(i % 512)) { u32 l = 1024 + 2 * (((VID_VA >> 21) & 511) + i / 512); g->buf[l] = (u32)t | 3; g->buf[l + 1] = (u32)(t >> 32); }
        g->buf[k] = (u32)q | 0xE43; g->buf[k + 1] = (u32)(q >> 32);
    }
    (void)g->buf[2048];
    set (g, s, n, SMMU, 0, 0);
    g->wr (SMMU, 1);                                            // clients off while changing
    for (i = 0; i < nsmr && i < 32; i++) { g->wr (SMMU + 0x800 + 4 * i, 0); g->wr (SMMU + 0xC00 + 4 * i, 2u << 16); }
    g->wr (*cb, 0);
    g->wr (SMMU + ps + 0x800 + 4, 1);
    g->wr (SMMU + ps + 4, 1u << 16 | 3u << 8 | 0xFu << 12);
    g->wr (*cb + 0x10, 7u << 15 | 1);
    g->wr (*cb + 0x30, 1u << 23 | 32);
    g->wr (*cb + 0x20, (u32)p); g->wr (*cb + 0x24, (u32)(p >> 32));
    g->wr (*cb + 0x38, 0x00000444); g->wr (*cb + 0x3C, 0);
    g->wr (*cb + 0x58, g->rd (*cb + 0x58));
    if (!no_tlb (g)) return 0;
    g->wr (*cb, 0x1127);
    g->wr (SMMU + 0xC00, 1);
    g->wr (SMMU + 0xC00 + 4, 1);
    g->wr (SMMU + 0x800, OFF | 5);
    g->wr (SMMU + 0x800 + 4, OFF | 0);                          // stream 0: the drawing half itself, same window
    g->wr (SMMU, 1u << 10 | 1u << 2 | 1u << 1);                 // on, unknown streams fault
    return (g->rd (SMMU) & 0x401) == 0x400;
}

static void rpmh_init (const gx_t *g)
{
    static const u32 seq[5] = { 0xa7a506a0, 0xa1e6a6e7, 0xa2e081e1, 0xe9a982e2, 0x0020e8a8 };
    static const u32 pdc[5] = { 0xfebea1e1, 0xa5a4a3a2, 0x8382a6e0, 0xbce3e284, 0x002081fc };
    static const u32 adr[3] = { 0x30010, 0x30000, 0x300a0 }, up[3] = { 1, 0, 0 }, dn[3] = { 2, 2, 3 };
    int i;
    g->wr (RSCC (0x4), 1u << 24);
    g->wr (RSCC (0xB), 1);
    g->wr (RSCC (0xE), 0); g->wr (RSCC (0xD), 0);
    g->wr (RSCC (0x10), 0); g->wr (RSCC (0xF), 0);
    g->wr (RSCC (0x12), OFF); g->wr (RSCC (0x11), 0);
    g->wr (RSCC (0x100), 0);
    g->wr (RSCC (0x8), 0x4520); g->wr (RSCC (0x9), 0x4510); g->wr (RSCC (0xA), 0x4514);
    for (i = 0; i < 5; i++) g->wr (RSCC (0x180 + i), seq[i]);
    for (i = 0; i < 5; i++) g->wr (SEQ (i), pdc[i]);
    for (int t = 0; t < 2; t++)
    {
        u32 c = t ? 0x15D6 : 0x1572;
        g->wr (PDC (c + 1), 7); g->wr (PDC (c + 2), 0); g->wr (PDC (c), 0);
        for (i = 0; i < 3; i++) { g->wr (PDC (c + 3 + 4 * i), 0x10108); g->wr (PDC (c + 4 + 4 * i), adr[i]); g->wr (PDC (c + 5 + 4 * i), t ? dn[i] : up[i]); }
    }
    g->wr (PDC (0x1148), 0);
    g->wr (PDC (0x1140), 0x80000001);
}

static int oob (const gx_t *g, u32 set, u32 ack, u32 *info)
{
    int ok;
    g->wr (GMU (0x1f994), 1u << set);
    ok = wait (g, GMU (0x1f992), 1u << ack, 1u << ack, 20000);
    *info = g->rd (GMU (0x1f992));
    g->wr (GMU (0x1f991), 1u << ack);
    return ok;
}
static void sptp_off (const gx_t *g)
{
    g->wr (GMU (0x24403), g->rd (GMU (0x24403)) | 1u << 11);
    g->wr (GMU (0x1a881), 0x778001);
    wait (g, GMU (0x1f8d0), 4, 4, 10000);
}

static void pll (const gx_t *g, u32 o, u32 frac)
{
    g->wr (CC (o + 0x04), 0x1A); g->wr (CC (o + 0x38), frac);
    g->wr (CC (o + 0x14), 0x20485699); g->wr (CC (o + 0x18), 0x2067);
    g->wr (CC (o + 0x0C), 1); g->wr (CC (o + 0x10), 0x4805);
    g->wr (CC (o + 0x1C), 0x40000000); g->wr (CC (o + 0x20), 2);
    g->wr (CC (o), g->rd (CC (o)) | 1u << 23);
    g->wr (CC (o), g->rd (CC (o)) | 1u << 2);
}

// Message queues at window + 0x8000: table page, commands to the GMU, its replies, its debug output (a6xx_hfi.c, version 1)
static void hfi_init (const gx_t *g)
{
    static const u32 id[3] = { 0, 4, 5 }; volatile u32 *t = g->buf + 1024 * (3 + 8); int i;
    t[0] = 0; t[1] = 24 + 3 * 48; t[2] = 6; t[3] = 12; t[4] = 3; t[5] = 3;
    for (i = 0; i < 3; i++)
    {
        volatile u32 *h = t + 6 + 12 * i;
        h[0] = 1; h[1] = IOVA + 0x9000 + 0x1000 * i; h[2] = 10 << 8 | id[i]; h[3] = 1024; h[4] = 0; h[5] = 0;
        h[6] = 1; h[7] = 1; h[8] = 1; h[9] = 0; h[10] = 0; h[11] = 0;
    }
}
static int msg (const gx_t *g, u32 id, u32 seq, const u32 *d, u32 n, u32 *info)   // n dwords including the header
{
    volatile u32 *t = g->buf + 1024 * (3 + 8), *c = t + 6, *a = t + 18, *cd = t + 1024, *ad = t + 2048; u32 i, w = c[11], ms;
    *info = id << 24 | 0xFFFF;
    cd[w] = seq << 20 | n << 8 | id; w = (w + 1) & 1023;
    for (i = 1; i < n; i++) { cd[w] = d[i - 1]; w = (w + 1) & 1023; }
    (void)cd[(w - 1) & 1023];
    c[11] = w; (void)c[11];
    g->wr (GMU (0x1f994), 1);
    for (ms = 0; ms < 1000; ms++)
    {
        u32 x = g->rd (GMU (0x1f992)), r = a[10];
        if (x & (1u << 23)) { *info = id << 24 | 0xFA17; return 0; }           // GMU firmware crashed
        if (x & 1) g->wr (GMU (0x1f991), 1);
        while (r != a[11] && r < 1024)
        {
            g->rd (GMU (0x1f992));                                              // orders the data reads after the index
            u32 h = ad[r], s = (h >> 8) & 0xFF, ret = ad[(r + 1) & 1023], err = ad[(r + 2) & 1023];
            if (!s) { *info = id << 24 | 0xBAD; return 0; }
            r = (r + s) & 1023; a[10] = r;
            if ((h & 0xFF) == 100) { *info = id << 24 | 0x640000 | (ret & 0xFFFF); continue; }   // error report, keep waiting
            if (ret >> 20 != seq) continue;
            *info = id << 24 | (err & 0xFFFF);
            return err == 0;
        }
        g->us (1000);
    }
    return 0;
}
// GPU speeds every version of this chip may run at (sm6350.dtsi), the voltage level each needs, and the memory speed the phone's own table pairs with it (0: no wish)
static const u32 KHZ[LEVELS + 1] = { 0, 253000, 355000, 430000, 565000 }, WANT[LEVELS + 1] = { 0, 64, 128, 192, 256 }, BUS[LEVELS + 1] = { 0, 0, 7, 8, 9 };
static u32 vote[LEVELS + 1], levels;
static int hfi_start (const gx_t *g, u32 cx, u32 *info)
{
    static const u16_t bw[13][3] = { {0,0,0}, {0x30c,0xdb,8}, {0x618,0x1b6,8}, {0x925,0x291,8}, {0xdc1,0x3dc,8}, {0x10ad,0x4ae,8}, {0x14c3,0x5d4,8},
        {0x176a,0x693,8}, {0x1f01,0x8b5,8}, {0x2940,0xb95,8}, {0x2f68,0xd50,8}, {0x3700,0xf71,8}, {0x3fce,0x11ea,8} };
    u32 m[159], i, j;
    g->wr (GMU (0x1f986), 1);
    if (!wait (g, GMU (0x1f980), 1, 1, 10000)) return 16;
    m[0] = 0; m[1] = IOVA + 0xC000; m[2] = 0x4000; m[3] = 1;                    // debug buffer, cold boot
    if (!msg (g, 0, 1, m, 5, info)) return 17;
    m[0] = 1u << 28 | 1u << 19 | 1u << 17;
    if (!msg (g, 1, 2, m, 2, info)) return 17;
    for (i = 0; i < 42; i++) m[i] = 0;                                          // GPU: off, then its speeds; GMU: off, 200 MHz
    m[0] = levels + 1; m[1] = 2; for (i = 1; i <= levels; i++) { m[2 + 2 * i] = vote[i]; m[3 + 2 * i] = KHZ[i]; } m[36] = cx; m[37] = 200000;
    if (!msg (g, 4, 3, m, 43, info)) return 17;
    for (i = 0; i < 159; i++) m[i] = 0;
    m[0] = 13; m[1] = 1; m[2] = 3; m[5] = 0x50054; m[11] = 0x40000000;
    m[23] = 0x50000; m[24] = 0x50004; m[25] = 0x50080;
    for (i = 0; i < 13; i++) for (j = 0; j < 3; j++) m[31 + 8 * i + j] = (i ? 0x60000000u : 0x40000000u) | bw[i][j];
    if (!msg (g, 3, 4, m, 160, info)) return 17;
    msg (g, 5, 5, m, 1, &j);                                                    // "no more messages"; Linux ignores the result too
    return 0;
}

static u32 par (u32 v) { v ^= v >> 16; v ^= v >> 8; v ^= v >> 4; return (0x9669u >> (v & 15)) & 1; }
static u32 pkt4 (u32 reg, u32 n) { return 4u << 28 | n | par (n) << 7 | reg << 8 | par (reg) << 27; }
static u32 pkt7 (u32 op, u32 n) { return 7u << 28 | n | par (n) << 15 | op << 16 | par (op) << 23; }
static int submit (const gx_t *g, u32 wptr)
{
    (void)g->buf[1024 * (3 + 36)];
    g->wr (GMU (0x807), wptr);
    return wait (g, GMU (0x806), 0xFFFFF, wptr, 100000) && wait (g, GMU (0x210), ~1u, 0, 100000);
}
static void wr64 (const gx_t *g, u32 o, u32 lo, u32 hi) { g->wr (GMU (o), lo); g->wr (GMU (o + 1), hi); }

// hw_init from a6xx_gpu.c without the parts that only drawing needs (clock gating, UBWC, protection)
static void gpu_init (const gx_t *g)
{
    static const u32 mode[12] = { 0x842, 0xC01, 0x8601, 0x8E05, 0x9E01, 0xBE05, 0xA601, 0x9601, 0xE00, 0xAE01, 0xB601, 0xF810 };
    volatile u32 *sqe = g->buf + 1024 * (3 + 16), *rb = g->buf + 1024 * (3 + 36); u32 i;
    for (i = 1; i < g->sqe_size / 4; i++) sqe[i - 1] = g->sqe[i];
    rb[0] = pkt7 (0x48, 8); rb[1] = 0x2F; rb[2] = 3; rb[3] = 0x20000000; for (i = 4; i < 9; i++) rb[i] = 0;   // CP_ME_INIT
    rb[9] = pkt4 (0x883, 2); rb[10] = 0x4D323347; rb[11] = 0x50553031;                                        // GPU writes its scratch registers
    g->wr (GMU (0x3c45), 0); g->rd (GMU (0x3c45)); g->wr (GMU (0x16), 0); g->rd (GMU (0x16));
    g->wr (GMU (0xF803), 0);
    wr64 (g, 0xF800, 0, 0); g->wr (GMU (0xF802), 0);
    for (i = 0; i < 12; i++) g->wr (GMU (mode[i]), 1);
    g->wr (GMU (0x10), 3);
    wr64 (g, 0xE05, 0xFFFFFFC0, 0x1FFFF); wr64 (g, 0xE09, 0xFFFFF000, 0x1FFFF); wr64 (g, 0xE07, 0xFFFFF000, 0x1FFFF);
    wr64 (g, 0xE0B, 0x100000, 0); wr64 (g, 0xE0D, 0x17FFFF, 0);
    g->wr (GMU (0xE18), 0x804); g->wr (GMU (0xE17), 4);
    g->wr (GMU (0x8C2), 0x010000C0); g->wr (GMU (0x8C1), 0x8040362C); g->wr (GMU (0x8C3), 128);
    g->wr (GMU (0x9E00), 0x18000);
    g->wr (GMU (0x98D), 1);
    g->wr (GMU (0x500), 1); g->wr (GMU (0x8D0), 0);
    g->wr (GMU (0xE19), 0x81);
    g->wr (GMU (0x883), 0); g->wr (GMU (0x884), 0);
    wr64 (g, 0x830, IOVA + 0x10000, 0);
    wr64 (g, 0x800, IOVA + 0x24000, 0);
    g->wr (GMU (0x802), 1u << 27 | 2u << 8 | 12);
}

#include "proto.h"
#include "state.h"
// TrustZone (qcom_scm.c, 64-bit convention). Peripheral 13 = GPU. The file layout was checked on the PC: signature data = whole .mdt,
// one loadable relocatable segment (.b02, 0x7C0 bytes) at offset 0 of a 0x1000 byte image.
#define SCM(s, c) (0x42000000u | (s) << 8 | (c))
static u32 res (u64 x0, u64 x1) { return x0 ? 0x80000000u | ((u32)x0 & 0xFFFF) : (u32)x1 & 0x7FFFFFFF; }
static int zap_load (const gx_t *g, u32 *r)
{
    volatile u32 *m = g->buf + 1024 * META_PAGE, *z; const u32 *h = g->mdt; u64 v, x; u32 i, at = ZAP_PA + 0xC00;     // first the page-aligned half of the region
    if (g->mdt_size != 6708 || g->b02_size != 0x7C0 || h[0] != 0x464C457F || h[13 + 16 + 5] != 0x7C0 || (h[13 + 16 + 6] >> 27 & 1) != 1) return 19;
    x = g->smc (SCM (6, 1), 1, 0x02000601, 0, 0, &v); r[X_SCM] = res (x, v); if (r[X_SCM] != 1) return 20;
    x = g->smc (SCM (2, 7), 1, 13, 0, 0, &v); r[X_PASOK] = res (x, v);       // for information: the phone answers 0, and Linux never asks this for the GPU
    for (i = 0; i < g->mdt_size / 4; i++) m[i] = h[i];
    (void)m[i - 1]; g->rd (CC (0x106C));
    x = g->smc (SCM (2, 1), 0x82, 13, g->buf_pa + 0x1000 * META_PAGE, 0, &v); r[X_PINIT] = res (x, v); if (r[X_PINIT]) return 22;
    x = g->smc (SCM (2, 2), 3, 13, at, 0x1000, &v); r[X_PMEM] = res (x, v);
    if (r[X_PMEM]) { r[X_PMEM1] = r[X_PMEM]; at = ZAP_PA; x = g->smc (SCM (2, 2), 3, 13, at, 0x1000, &v); r[X_PMEM] = res (x, v); }
    r[X_ZAPAT] = at;
    if (r[X_PMEM]) return 23;
    z = g->zap + (at - ZAP_PA) / 4;
    for (i = 0; i < g->b02_size / 4; i++) z[i] = g->b02[i];
    for (; i < 0x400; i++) z[i] = 0;
    for (i = 0; i < g->b02_size / 4; i++) if (z[i] != g->b02[i]) return 23;
    g->rd (CC (0x106C));
    x = g->smc (SCM (2, 5), 1, 13, 0, 0, &v); r[X_PAUTH] = res (x, v); if (r[X_PAUTH]) return 24;
    return 0;                                   // from here on the ZAP_PA range belongs to TrustZone: never touch it again
}
static save_t s[20]; static int n, bad, started, rail, sptp, hs, cp, hfi, on; static u32 cb, at, seq;
#define RING 8192u
static u32 heap, heap_n;       // what HEAP_VA shows: first 2 MB piece of the big memory + 1, pieces
static int run_list (const gx_t *g, u32 *r, u32 base, const u32 *l, u32 n, int fresh)
{
    volatile u32 *rb = g->buf + 1024 * (3 + 36), *o = g->buf + 1024 * (3 + 44) + 8; u32 i, t;
    if (at + 4 * n + 17 >= RING) { rb[at] = pkt7 (0x10, RING - at - 1); for (i = at + 1; i < RING; i++) rb[i] = 0; at = 0; if (!submit (g, 0)) goto dead; }   // skip to the start of the ring
    rb[at++] = pkt7 (0x5F, 1); rb[at++] = 1;                                                       // CP_SET_PROTECTED_MODE: the list in PROTECT is off limits from here
    if (fresh) for (i = 0; i < 3; i++) { static const u32 ev[3] = { 24, 25, 49 }; rb[at++] = pkt7 (0x46, 1); rb[at++] = ev[i]; }     // depth, colour and general caches: forget everything, as a6xx_submit does
    for (i = 0; i < n; i++) { rb[at++] = pkt7 (0x3F, 3); rb[at++] = base + l[2 * i]; rb[at++] = 0; rb[at++] = l[2 * i + 1]; }           // CP_INDIRECT_BUFFER
    rb[at++] = pkt7 (0x26, 0);
    rb[at++] = pkt7 (0x46, 4); rb[at++] = 4; rb[at++] = IOVA + 0x2C020; rb[at++] = 0; rb[at++] = ++seq;
    (void)rb[at - 1];
    g->wr (GMU (0x807), at);
    for (t = 0; t < 600 || !g->late (t == 600); t++)                                               // 12 ms busy (a nap can last much longer than asked), then naps up to 1.2 s: Windows itself gives up after 2 s
    {
        if (*o == seq && (g->rd (GMU (0x806)) & 0xFFFFF) == at && !(g->rd (GMU (0x210)) & ~1u)) return 1;
        if (t < 600) g->us (20); else g->nap ();
    }
dead:
    bad = 40; r[X_BUSY] = g->rd (GMU (0x210)); r[X_CPST] = g->rd (GMU (0x825)); r[X_RPTR] = g->rd (GMU (0x806));
    return -1;
}
// a6xx_gmu_set_freq: the controller changes voltage and clock in the right order by itself. 1 done, 0 it said no, -1 no answer
static int dcvs (const gx_t *g, u32 *r, u32 k, u32 bus)
{
    u32 x; int i;
    g->wr (GMU (0x1cbfc), 0); g->wr (GMU (0x1cbfd), 3u << 28 | k); g->wr (GMU (0x1cbfe), bus);
    i = oob (g, 23, 31, &x);
    g->wr (GMU (0x1f994), 1u << 31);
    if (!i) { r[X_GMUIRQ] = x; return -1; }
    r[X_DCVS] = g->rd (GMU (0x1cbff));
    return !r[X_DCVS];
}
static u32 khz (const gx_t *g) { u32 x = g->rd (GMU (0x400)); g->us (1000); return g->rd (GMU (0x400)) - x; }
int gx_level (const gx_t *g, u32 *r, u32 k)
{
    int i;
    if (!on || bad || k < 1 || k > r[X_TOP]) return 0;
    if (k == r[X_CUR]) return 1;
    i = dcvs (g, r, k, BUS[k]);
    if (!i) { r[X_TOP] = 1; k = 1; i = dcvs (g, r, 1, 0) > 0 ? 1 : -1; }        // refused: stay slow until the next start
    if (i < 0) { bad = 29; return -1; }
    r[X_CUR] = k; return 1;
}
u32 gx_cap (int t, u32 cap, u32 top)
{
    if (t >= 850) return 1;                             // where Linux starts to slow the GPU down
    if (t >= 750) return cap > 1 ? cap - 1 : 1;
    if (t < 680 && cap < top) return cap + 1;
    return cap > top ? top : cap;
}
int gx_submit (const gx_t *g, u32 *r, u32 offset, u32 words)
{
    u32 l[2]; l[0] = offset; l[1] = words;
    if (!on || bad) return 0;
    if (offset < M23_USER || offset >= M23_END || (offset & 63) || !words || words > (M23_END - offset) / 4) return 0;
    return run_list (g, r, IOVA, l, 1, 0);
}
int gx_submit_list (const gx_t *g, u32 *r, u32 from, u32 size, const u32 *l, u32 n)
{
    volatile u32 *t = g->buf + 1024; u32 i, k = (from - VID_VA) >> 21, m = (size + 0x1FFFFF) >> 21, v = g->vid_pages / 512, h = (HEAP_VA >> 21) & 511, s = (VID_VA >> 21) & 511;
    if (!on || bad || !n || n > LIST_MAX || from < VID_VA || (from & 0x1FFFFF) || !size || size > VID_TABS * 0x200000u || k >= v || m > v - k) return 0;
    for (i = 0; i < n; i++) if ((l[2 * i] & 3) || l[2 * i] >= size || !l[2 * i + 1] || l[2 * i + 1] > 0xFFFFF || l[2 * i + 1] > (size - l[2 * i]) / 4) return 0;
    if (heap != k + 1 || heap_n != m)           // nothing runs between submissions, so the view can change here
    {
        for (i = 0; i < VID_TABS; i++) { t[2 * (h + i)] = i < m ? t[2 * (s + k + i)] : 0; t[2 * (h + i) + 1] = i < m ? t[2 * (s + k + i) + 1] : 0; }
        (void)t[2 * (h + VID_TABS - 1) + 1]; heap = 0;
        if (!no_tlb (g)) { bad = 41; return -1; }
        heap = k + 1; heap_n = m;
    }
    return run_list (g, r, HEAP_VA, l, n, 1);
}
int gx_start (const gx_t *g, u32 *r)
{
    int gi, mi, ci, cm; u32 i, l = 0, m = 0, x, cl = 0, cml = 0;
    n = bad = started = rail = sptp = hs = cp = hfi = on = 0; cb = at = seq = heap = heap_n = 0;
    for (i = 0; i < X_MAX; i++) r[i] = 0;
    if (g->fw_size < 0x1000 || g->fw_size > 0x8000 || (g->fw_size & 3) || g->sqe_size < 0x1000 || g->sqe_size > 0x14000 || (g->sqe_size & 3)) return (int)(r[X_FAIL] = 1);

    g->step (1);    // voltage table: lowest level this GPU runs at (253 MHz point)
    gi = arc (g, 0x2E786667, 0x006C766C, 64, 0, &l);            // "gfx.lvl"
    mi = gi < 0 ? -1 : arc (g, 0x6C2E786D, 0x00006C76, l, 1, &m); // "mx.lvl"
    vote[1] = l << 16 | (u32)(mi & 0xFF) << 8 | (u32)(gi & 0xFF);
    for (levels = 1; levels < LEVELS; levels++)
    {
        u32 a = 0, b = 0; int p = arc (g, 0x2E786667, 0x006C766C, WANT[levels + 1], 0, &a), q = p < 1 ? -1 : arc (g, 0x6C2E786D, 0x00006C76, a, 1, &b);
        if (p < 1 || q < 1) break;
        vote[levels + 1] = a << 16 | (u32)q << 8 | (u32)p;
    }
    r[X_GFXLVL] = l << 16 | m; r[X_VOTES] = (u32)(mi & 0xFF) << 8 | (u32)(gi & 0xFF);
    ci = arc (g, 0x6C2E7863, 0x00006C76, 48, 0, &cl);           // "cx.lvl" for the GMU itself
    cm = ci < 0 ? -1 : arc (g, 0x6C2E786D, 0x00006C76, cl, 1, &cml);
    if (gi < 1 || mi < 1 || ci < 1 || cm < 1) return (int)(r[X_FAIL] = 2);

    g->step (2);    // clocks and power of the always-on half, as in the first test
    set (g, s, &n, GCC (0x45004), 0, 1);
    if (!wait (g, GCC (0x45004), OFF, 0, 5000)) { bad = 3; goto out; }
    set (g, s, &n, GCC (0x52008), 0, 3u << 7);                  // 600/300 MHz source for the GMU
    set (g, s, &n, GCC (0x45F00), 0, 3);
    set (g, s, &n, CC (0x1078), 0, 1);
    set (g, s, &n, CC (0x106C), 1, 0);
    if (!wait (g, CC (0x1540), OFF, OFF, 5000)) { bad = 4; goto out; }
    r[X_CX] = g->rd (CC (0x1540));
    g->us (100);
    pll (g, 0x000, 0x5AAA); pll (g, 0x100, 0xC555);             // set up, not started: the GMU owns them
    g->wr (CC (0x1124), 6u << 8 | 2);                           // 300 MHz / 1.5
    g->wr (CC (0x1120), g->rd (CC (0x1120)) | 1);
    if (!wait (g, CC (0x1120), 1, 0, 1000)) { bad = 5; goto out; }
    set (g, s, &n, CC (0x109C), 0, 1);
    set (g, s, &n, CC (0x1098), 0xFF0, 0xFF1);
    set (g, s, &n, GCC (0x2D038), 0, 1);
    set (g, s, &n, GCC (0x4500C), 0, 1);
    set (g, s, &n, GCC (0x45014), 0, 1);
    if (!wait (g, CC (0x109C), OFF, 0, 5000) || !wait (g, CC (0x1098), OFF, 0, 5000) || !wait (g, GCC (0x45014), OFF, 0, 5000)) { bad = 6; goto out; }
    r[X_GMUCLK] = g->rd (CC (0x1098));
    g->us (100);

    g->step (3);    // private memory window
    if (!smmu (g, s, &n, &r[X_SMMU1], &cb)) { bad = 7; goto out; }

    g->step (4);    // voltage voting hardware
    rpmh_init (g);
    hfi_init (g);

    g->step (5);    // firmware into the GMU, read back, start
    g->wr (GMU (0x23b04), ~0u); g->wr (GMU (0x23b06), ~0u); g->wr (GMU (0x1f993), ~0u);
    g->wr (GMU (0x1f9cc), 1);
    g->wr (GMU (0x1f800), 1);
    for (i = 0; i < g->fw_size / 4; i++) g->wr (GMU (0x1b400 + i), g->fw[i]);
    for (i = 0; i < g->fw_size / 4; i++) if (g->rd (GMU (0x1b400 + i)) != g->fw[i]) { bad = 8; goto out; }
    g->wr (GMU (0x1f81c), 0);
    g->wr (GMU (0x1f801), 2);
    g->wr (GMU (0x1f985), IOVA + 0x8000);
    g->wr (GMU (0x1f984), 1);
    g->wr (GMU (0x23b11), OFF | 0xAu << 18 | 0xA0);
    g->wr (GMU (0x1f82d), 0x4052);
    g->wr (GMU (0x1f982), 0x06019000);
    g->wr (GMU (0x1f900), (IOVA + 0x1000) | 3);
    g->wr (GMU (0x1f40f), 1); g->wr (GMU (0x1f400), 1); g->wr (GMU (0x1f401), 1);
    g->wr (GMU (0x1f8c0), 0x9c40400);
    g->wr (GMU (0x1f8e8), g->rd (GMU (0x1f8e8)) | 0xF11);
    x = g->rd (GMU (0x1c400 + 0xff8)); r[X_FWVER] = x;
    g->wr (GMU (0x1f901), 0);
    started = 1;
    g->wr (GMU (0x1f800), 0);
    i = x <= 0x20010004 ? wait (g, GMU (0x1f81c), ~0u, 0xbabeface, 200000) : wait (g, GMU (0x1f81c), 0x1ff, 0x100, 200000);
    r[X_INIT] = g->rd (GMU (0x1f81c));
    if (!i) { bad = 9; goto out; }

    g->step (6);    // the GMU raises the drawing half's voltage and turns it on
    g->wr (GMU (0x1cbf8), 0);
    g->wr (GMU (0x1cbf9), (u32)gi); g->wr (GMU (0x1cbfa), (u32)mi);
    rail = 1;
    if (!oob (g, 22, 30, &r[X_OOB])) { bad = 10; goto out; }

    g->step (7);    // shader core power
    sptp = 1;
    g->wr (GMU (0x1a881), 0x778000);
    i = (u32)wait (g, GMU (0x1f8d0), 0x38, 0x28, 2000);
    r[X_PWR] = g->rd (GMU (0x1f8d0)); r[X_GXPWR] = g->rd (CC (0x100C));
    if (!i || (r[X_PWR] & 0xC0)) { bad = 11; goto out; }

    g->step (8);    // registers inside the drawing half
    r[X_RBBM] = g->rd (GMU (0x210));
    g->wr (GMU (0x883), 0x4D323301); r[X_SCR0] = g->rd (GMU (0x883));
    g->wr (GMU (0x883), 0xB2CDCCFE); r[X_SCR1] = g->rd (GMU (0x883));
    g->wr (GMU (0x883), 0);
    if (r[X_SCR0] != 0x4D323301 || r[X_SCR1] != 0xB2CDCCFE) { bad = 12; goto out; }

    g->step (9);    // tell the GMU about buffers, speeds, voltages and memory bandwidth
    i = (u32)hfi_start (g, cl << 16 | (u32)cm << 8 | (u32)ci, &r[X_HFI]);
    if (i) { bad = (int)i; goto out; }
    hfi = 1;
    g->wr (GMU (0x1f991), ~0u);

    g->step (10);   // GPU clock: 253 MHz, the lowest
    if (dcvs (g, r, 1, 0xFF) < 0) { bad = 18; goto out; }

    g->step (11);   // prepare the command processor
    r[X_SQEVER] = g->sqe[1];
    hs = 1;
    if (!oob (g, 16, 24, &r[X_GPUOOB])) { bad = 13; goto out; }
    gpu_init (g);
    g->wr (GMU (0x84F), 0xB); for (i = 0; i < 32; i++) g->wr (GMU (0x850 + i), PROTECT[i]);     // programs must not reach power, memory protection or the ring

    g->step (12);   // it reads its firmware from RAM and runs CP_ME_INIT
    cp = 1;
    g->wr (GMU (0x808), 1);
    i = (u32)submit (g, 9);
    r[X_RPTR] = g->rd (GMU (0x806)); r[X_RBBM] = g->rd (GMU (0x210));
    if (!i) { bad = 14; goto out; }

    g->step (13);   // second command: the GPU itself writes two registers
    i = (u32)submit (g, 12);
    r[X_RPTR] = g->rd (GMU (0x806)); r[X_RBBM] = g->rd (GMU (0x210));
    r[X_CPSCR0] = g->rd (GMU (0x883)); r[X_CPSCR1] = g->rd (GMU (0x884));
    r[X_CYCLES] = khz (g);   // GPU clock in kHz, about 5 % too high because the wait takes longer than asked
    if (!i || r[X_CPSCR0] != 0x4D323347 || r[X_CPSCR1] != 0x50553031) { bad = 15; goto out; }

    g->step (14);   // TrustZone checks and starts the phone's signed file
    i = (u32)zap_load (g, r);
    if (i) { bad = (int)i; goto out; }

    g->step (15);   // CP_SET_SECURE_MODE 0
    {
        volatile u32 *rb = g->buf + 1024 * (3 + 36), *o = g->buf + 1024 * (3 + 44);
        rb[12] = pkt7 (0x66, 1); rb[13] = 0;
        i = (u32)submit (g, 14);
        r[X_SEC] = i; r[X_RPTR] = g->rd (GMU (0x806)); r[X_RBBM] = g->rd (GMU (0x210));
        if (!i) { bad = 25; goto out; }

        g->step (16);   // CP_MEM_WRITE: the GPU writes two words into our page
        rb[14] = pkt7 (0x3D, 4); rb[15] = IOVA + 0x2C000; rb[16] = 0; rb[17] = 0x4D323352; rb[18] = 0x414D4F4B; rb[19] = pkt7 (0x12, 0);
        i = (u32)submit (g, 20);
        for (x = 0; x < 1000 && o[1] != 0x414D4F4B; x++) g->us (20);
        r[X_RPTR] = g->rd (GMU (0x806)); r[X_RBBM] = g->rd (GMU (0x210)); r[X_MEM0] = o[0]; r[X_MEM1] = o[1];
        if (!i || o[0] != 0x4D323352 || o[1] != 0x414D4F4B) { bad = 26; goto out; }

        g->step (17);   // CP_EVENT_WRITE CACHE_FLUSH_TS: write through the GPU's cache, as after drawing
        rb[20] = pkt7 (0x46, 4); rb[21] = 4; rb[22] = IOVA + 0x2C010; rb[23] = 0; rb[24] = 0x4650554B;
        i = (u32)submit (g, 25);
        for (x = 0; x < 1000 && o[4] != 0x4650554B; x++) g->us (20);
        r[X_RPTR] = g->rd (GMU (0x806)); r[X_RBBM] = g->rd (GMU (0x210)); r[X_MEM2] = o[4];
        if (!i || o[4] != 0x4650554B) { bad = 27; goto out; }

        at = 25; seq = 0;
    }
    // every higher speed once: change, measure against the lowest one, let the GPU write to RAM
    r[X_TOP] = r[X_CUR] = 1;
    for (i = 2; i <= levels; i++)
    {
        u32 want = (u32)((u64)r[X_CYCLES] * KHZ[i] / KHZ[1]), got; int k, j;
        if (g->lvl) g->lvl (KHZ[i] / 1000);
        k = dcvs (g, r, i, BUS[i]); if (k < 0) { bad = 29; goto out; }
        got = khz (g); r[X_KHZ2 + i - 2] = got;
        if (!k || got < want - want / 16 || got > want + want / 16) break;
        for (j = 0; j < 50; j++) { if (run_list (g, r, 0, 0, 0, 1) < 0) goto out; g->us (200); }
        r[X_TOP] = i;
    }
    if (levels > 1 && dcvs (g, r, 1, 0) < 0) { bad = 29; goto out; }
    on = 1;
    return 0;

out:
    on = 1; gx_stop (g, r);
    return bad;
}
void gx_stop (const gx_t *g, u32 *r)
{
    u32 i, x;
    if (!on) return;
    on = 0; r[X_FAIL] = (u32)bad;
    if (!bad && r[X_CUR] > 1) { dcvs (g, r, 1, 0); r[X_CUR] = 1; }
    if (cb) { r[X_FSR] = g->rd (cb + 0x58); r[X_FAR] = g->rd (cb + 0x60); }
    if (cp) { r[X_IRQ] = g->rd (GMU (0x201)); r[X_CPINT] = g->rd (GMU (0x823)); }
    r[X_GMUIRQ] |= started ? g->rd (GMU (0x1f992)) : 0;
    // From here in the order of a6xx_hw_init's end and a6xx_gmu_shutdown
    g->step (18);   // results are in the log by now; hand the GPU back to the GMU
    if (rail && !hs && hfi && bad != 10) { hs = 1; oob (g, 16, 24, &x); }   // the GMU only sleeps cleanly after one such handshake
    if (hs) g->wr (GMU (0x1f994), 1u << 24);
    if (hfi) { g->wr (GMU (0x1f994), 1u << 30); wait (g, GMU (0x1f8ec), 0xFF, 0, 10000); }   // out of the special boot mode, then idle
    r[X_IDLE] = started ? g->rd (GMU (0x1f8ec)) : 0;
    g->step (19);   // drain the GPU's memory traffic. This GPU has the GBIF bus; the older VBIF registers (0x30xx) do not exist here
    if (cp)
    {
        if (bad == 14 || bad == 15 || (bad >= 25)) { g->wr (GMU (0x808), 3); g->wr (GMU (0x16), 1); wait (g, GMU (0x17), 1, 1, 10000); }
        g->wr (GMU (0x3c45), 1); r[X_HALT] = (u32)wait (g, GMU (0x3c46), 1, 1, 10000);
        g->wr (GMU (0x3c45), 2); r[X_HALT] |= (u32)wait (g, GMU (0x3c46), 2, 2, 10000) << 1;
        g->wr (GMU (0x3c45), 0);
    }
    g->step (20);   // GMU to sleep
    if (started)
    {
        u32 t = 0;
        g->wr (GMU (0x1f840), 0);
        if (sptp) sptp_off (g);
        if (rail && bad != 10)
        {
            g->wr (GMU (0x1cbf8), 1);
            oob (g, 22, 30, &t);
            g->wr (GMU (0x1f994), 1u << 30);
            r[X_SLUMBER] = g->rd (GMU (0x1f8ec));
            g->wr (GMU (0x23b10), 0);
            wait (g, GMU (0x23b0c), 1u << 30, 0, 100000);
        }
        g->step (21);   // everything off
        for (i = 0; i < 4; i++) wait (g, RSCC (0x346 + 0xA8 * i), 1, 1, 10000);
        g->wr (GMU (0x23b14), 7); g->wr (GMU (0x23b10), 0);
        g->wr (GMU (0x1f800), 1);
        g->wr (GMU (0x23b07), 1);
        wait (g, RSCC (0x4), 1u << 16, 1u << 16, 10000);
        r[X_RSC] = g->rd (RSCC (0x4));
        g->wr (GMU (0x23b07), 0);
        // never cut the always-on half from under a drawing half that is still powered
        if (g->rd (CC (0x100C)) & OFF) { r[X_LEFT] = 1; goto end; }
    }
    if (r[X_GMUCLK]) { g->wr (CC (0x1124), 0); g->wr (CC (0x1120), g->rd (CC (0x1120)) | 1); wait (g, CC (0x1120), 1, 0, 1000); }
    while (n > 0) { n--; g->wr (s[n].a, s[n].v); g->us (5); }
end:
    r[X_FAIL] = (u32)bad;
}
