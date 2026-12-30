// Fake SPMI arbiter: channel 3 and 7 both belong to block 0x008, only 7 may be written by this processor
#include <stdio.h>
#include "twrp.h"
static u32 reg8F, sub, typ, ver, imem, wd, st, rdv; static int bad, fail, foreign;
static u32 rd (u32 a)
{
    if (a == 0xC440000) return ver;
    if (a == 0xC440004) return 200;
    if (a >= 0xC440900 && a < 0xC440900 + 800) { u32 i = (a - 0xC440900) / 4; return ((i == 3 || i == 7) ? 0x008 : 0x100 + i) << 8 | 0x5A; }
    if (a >= 0xC40A700 && a < 0xC40A700 + 800) return (a - 0xC40A700) / 4 == 7 && !foreign ? 0 : 2;
    if (a == 0xE600000 + 0x80 * 7 + 8 || a == 0xC600000 + 0x70000 + 8) return st;
    if (a == 0xE600000 + 0x80 * 7 + 0x18) return rdv;
    if (a == 0x146AA65C) return imem;
    bad++; return 0;
}
static void wr (u32 a, u32 v)
{
    if (a == 0xE600000 + 0x80 * 7) { u32 o = v >> 4 & 0xFF; if (v >> 27 != 1) bad++; rdv = o == 4 ? typ : o == 5 ? sub : o == 0x8F ? reg8F : (bad++, 0); st = 1; return; }
    if (a == 0xC600000 + 0x70000 + 0x10) { wd = v; return; }
    if (a == 0xC600000 + 0x70000) { if (v != 0x8F0) bad++; if (fail) st = 5; else { reg8F = wd & 0xFF; st = 1; } return; }
    if (a == 0x146AA65C) { imem = v; return; }
    bad++;
}
static void us (u32 n) { (void)n; }
int main (void)
{
    io_t io = { rd, wr, us }; int z = 0;
    struct { u32 ver, typ, sub, v; int fail, foreign, want; u32 after; } T[] = {
        {0x50000000,1,4,0x01,0,0,0,0x03}, {0x50000000,1,1,0x83,0,0,0,0x07}, {0x50020000,1,4,0x40,0,0,0,0x02},
        {0x70000000,1,4,0,0,0,1,0}, {0x50000000,1,4,0,0,1,3,0}, {0x50000000,9,4,0x55,0,0,5,0x55}, {0x50000000,1,4,0x10,1,0,7,0x10} };
    for (unsigned k = 0; k < sizeof T / sizeof *T; k++)
    {
        u32 r[T_MAX]; ver = T[k].ver; typ = T[k].typ; sub = T[k].sub; reg8F = T[k].v; fail = T[k].fail; foreign = T[k].foreign; imem = bad = st = 0;
        int e = twrp_signal (&io, r), ok = e == T[k].want && reg8F == T[k].after && !bad && (imem == 0x77665502) == (e == 0); if (!ok) z = 1;
        printf ("przypadek %u: blad %d rejestr %02x->%02x imem %08x obce zapisy %d %s\n", k, e, T[k].v, reg8F, imem, bad, ok ? "ok" : "ZLE");
    }
    puts (z ? "TEST_ZLE" : "TEST_OK"); return z;
}
