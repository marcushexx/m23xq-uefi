// SPMI arbiter v5 (spmi-pmic-arb.c), PMIC slave 0, block 0x08 (power-on). Only register 0x88F is ever written.
#include "twrp.h"
#define CORE  0x0C440000u
#define CNFG  0x0C40A000u
#define CHNL  0x0C600000u
#define OBS   0x0E600000u
#define IMEM  0x146AA65Cu

static int done (const io_t *io, u32 base)
{
    for (int i = 0; i < 1000; i++) { u32 s = io->rd (base + 8); if (s & 1) return !(s & 0xE); io->us (1); }
    return 0;
}
static int rd8 (const io_t *io, u32 apid, u32 off, u32 *v)
{
    u32 b = OBS + 0x80 * apid;
    io->wr (b, (1u << 27) | (off << 4));
    if (!done (io, b)) return 0;
    *v = io->rd (b + 0x18) & 0xFF;
    return 1;
}

int twrp_signal (const io_t *io, u32 *r)
{
    u32 ver, n, i, apid = ~0u, type, sub, v, w, b;
    for (i = 0; i < T_MAX; i++) r[i] = 0;
    ver = io->rd (CORE);
    if (ver < 0x50000000u || ver >= 0x70000000u) return r[T_FAIL] = 1;
    n = io->rd (CORE + 4) & 0x7FF;
    if (n > 512) return r[T_FAIL] = 2;
    // the channel for block 0x008 that this processor may write
    for (i = 0; i < n; i++)
        if (((io->rd (CORE + 0x900 + 4 * i) >> 8) & 0xFFF) == 0x008 && (io->rd (CNFG + 0x700 + 4 * i) & 7) == 0) { apid = i; break; }
    if (apid == ~0u) return r[T_FAIL] = 3;
    r[T_APID] = apid;
    // make sure it really is the power-on block before writing
    if (!rd8 (io, apid, 0x04, &type) || !rd8 (io, apid, 0x05, &sub)) return r[T_FAIL] = 4;
    r[T_SUBTYPE] = type << 8 | sub;
    if (type != 1) return r[T_FAIL] = 5;
    if (!rd8 (io, apid, 0x8F, &v)) return r[T_FAIL] = 6;
    r[T_BEFORE] = v;
    w = (sub == 4 || sub == 5) ? ((v & 1) | 1 << 1) : ((v & 3) | 1 << 2);
    b = CHNL + 0x10000 * apid;
    io->wr (b + 0x10, w);
    io->wr (b, 0x8Fu << 4);
    if (!done (io, b)) return r[T_FAIL] = 7;
    if (!rd8 (io, apid, 0x8F, &v)) return r[T_FAIL] = 8;
    r[T_AFTER] = v;
    if (v != w) return r[T_FAIL] = 9;
    io->wr (IMEM, 0x77665502u);
    r[T_IMEM] = io->rd (IMEM);
    if (r[T_IMEM] != 0x77665502u) return r[T_FAIL] = 10;
    return 0;
}
