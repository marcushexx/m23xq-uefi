// Fake phone for gx.c: register file plus rules. A read or write of a block without its power or clock counts as a hang.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "gx.h"
static struct { u32 a, v; } H[1 << 17]; static u32 *reg (u32 a) { u32 i = (a * 2654435761u) >> 15; while (H[i].a && H[i].a != a) i = (i + 1) & 0x1FFFF; H[i].a = a; return &H[i].v; }
static int hang, dead, gx, sptp, run, steps; static u32 db[0x8000], fw[0x1800], buf[1024 * BUF_PAGES];
#define G(o) (0x3D00000u + (o) * 4)
#define V(a) (*reg (a))
static int gpucc (void) { return V (0x145004) & 1; }
static int cx (void) { return gpucc () && !(V (0x3D9106C) & 1) && dead != 4; }
static int gmu (void) { return cx () && (V (0x3D91078) & 1) && (V (0x3D91098) & 1); }
static int smmuok (void) { return cx () && (V (0x3D91078) & 1) && (V (0x14500C) & 1) && (V (0x145014) & 1); }
static void chk (u32 a)
{
    if (a >= 0x3D90000 && a < 0x3D99000) { if (!gpucc ()) hang++; }
    else if (a >= 0x3D40000 && a < 0x3D60000) { if (!smmuok ()) hang++; }
    else if (a >= G (0x1a800) && a < 0x3D9B000) { if (!gmu ()) hang++; }
    else if (a >= 0x3D00000 && a < 0x3D40000) { if (!gmu () || !gx || !sptp) hang++; }
    else if ((a >= 0xB290000 && a < 0xB2A0000) || (a >= 0xB490000 && a < 0xB4A0000)) { if (!gmu ()) hang++; }
    else if (a >= 0x100000 && a < 0x160000) ;
    else hang++;
}
static u32 rd (u32 a)
{
    if (a >= 0x80860000 && a < 0x80880000) return db[(a - 0x80860000) / 4];
    chk (a); u32 v = V (a);
    switch (a) {
    case 0x145004: return (v & 1) && dead != 3 ? v & ~0x80000000u : v | 0x80000000u;
    case 0x145014: return (v & 1) ? v & ~0x80000000u : v | 0x80000000u;
    case 0x3D91078: case 0x3D91098: case 0x3D9109C: return (v & 1) && cx () ? v & ~0x80000000u : v | 0x80000000u;
    case 0x3D91540: return cx () ? 0x80000000u : 0;
    case 0x3D9100C: return (v & 0x7FFFFFFF) | (gx ? 0x80000000u : 0);
    case 0x3D40020: return 0x48016605; case 0x3D40024: return dead == 7 ? 1 : 0x30000005;
    case 0x3D40028: return 0x7110;
    case 0x3D40074: return 0;
    case G (0x1f8d0): return (sptp ? 0x28 : 0x14) | (gx ? 0 : 0xC0);
    }
    return v;
}
static int walk (u32 iova)      // what the GMU would reach
{
    u32 cb = 0x3D40000 + (2 << 3) * 0x1000 + 0x1000; if ((V (0x3D40000) & 0x401) != 0x400 || V (0x3D40800) != 0x80000005 || V (0x3D40C00) != 1 || !(V (cb) & 1) || V (cb + 0x20) != 0xA0000000) return 0;
    u32 l1 = buf[2 * (iova >> 30)], l2; if ((l1 & 3) != 3) return 0; l2 = buf[((l1 & ~0xFFFu) - 0xA0000000) / 4 + 2 * ((iova >> 21) & 511)]; if ((l2 & 3) != 3) return 0;
    u32 l3 = buf[((l2 & ~0xFFFu) - 0xA0000000) / 4 + 2 * ((iova >> 12) & 511)]; if ((l3 & 0xFFF) != 0xE43) return 0;
    u32 pa = l3 & ~0xFFFu; return pa >= 0xA0003000 && pa < 0xA0000000 + BUF_PAGES * 0x1000;
}
static void wr (u32 a, u32 v)
{
    chk (a);
    if (a == 0x3D91120) v &= ~1u;
    if (a == G (0x1b400 + 5) && dead == 8) v ^= 1;
    if (a == 0x3D9106C && (v & 1) && gx) hang++;                 // cutting CX under GX
    V (a) = v;
    if (a == G (0x1f800)) { run = !(v & 1); if (run) { if (memcmp (&(u32){V (G (0x1b400))}, fw, 4) || V (0xB290000 + 0x1140 * 4) != 0x80000001) hang++; if (!walk (0x60001000) || !walk (0x60008000) || walk (0x60010000)) hang++; if (dead != 9) V (G (0x1f81c)) = 0xbabeface; } }
    if (a == G (0x1f994) && (v & (1u << 22)) && run && dead != 10) { int on = !V (G (0x1cbf8)); if (on && (V (G (0x1cbf9)) != 3 || V (G (0x1cbfa)) != 2)) hang++; gx = on; if (!on) { V (G (0x1f8ec)) = 0xF; if (sptp) hang++; } V (G (0x1f992)) |= 1u << 30; }
    if (a == G (0x1f991)) V (G (0x1f992)) &= ~v;
    if (a == G (0x1a881)) sptp = !(v & 1) && gx && dead != 11;
    if (a == G (0x23b07) && v == 1) V (0x3D8D010) |= 1u << 16;
    if (a == G (0x883) && dead == 12) V (a) = 0;
}
static void us (u32 n) { (void)n; } static void step (int n) { if (n < steps) hang++; steps = n; }
static void mkdb (void)
{
    unsigned char *b = (unsigned char *)db; memset (db, 0, sizeof db); db[1] = 0x0C0330DB;
    unsigned short *h = (unsigned short *)(b + 8); h[0] = 3; h[1] = 0; h[2] = 0x100; h[3] = 2;
    unsigned char *e = b + 144; memcpy (e, "mx.lvl", 6); *(unsigned short *)(e + 20) = 12; *(unsigned short *)(e + 22) = 0;
    memcpy (e + 24, "gfx.lvl", 7); *(unsigned short *)(e + 44) = 16; *(unsigned short *)(e + 46) = 12;
    unsigned short mx[6] = {0, 16, 64, 128, 256, 384}, gf[8] = {0, 16, 48, 64, 128, 192, 256, 0}; memcpy (e + 0x100, mx, 12); memcpy (e + 0x100 + 12, gf, 16);
}
int main (void)
{
    int D[] = {0, 2, 3, 4, 7, 8, 9, 10, 11, 12}, z = 0;
    for (u32 i = 0; i < 0x1800; i++) fw[i] = i * 0x01010101 + 7;
    for (int k = 0; k < 10; k++)
    {
        memset (H, 0, sizeof H); memset (buf, 0, sizeof buf); hang = gx = sptp = run = steps = 0; dead = D[k]; mkdb (); if (dead == 2) db[1] = 0;
        V (0x145004) = 0x80000000; V (0x3D9106C) = 1; V (0x145014) = 0; V (0x152008) = 0x40; V (0x3D91098) = 0x4220; V (0x3D40000) = 1; V (G (0x1c400 + 0xff8)) = 0x20010004;
        gx_t g = { rd, wr, us, step, fw, sizeof fw, buf, 0xA0000000 }; u32 r[X_MAX]; int e = gx_run (&g, r);
        int back = !(V (0x145004) & 1) && (V (0x3D9106C) & 1) && V (0x152008) == 0x40 && !(V (0x14500C) & 1) && !(V (0x12D038) & 1);
        int ok = e == dead && !hang && !gx && !sptp && back && !run; if (!ok) z = 1;
        printf ("usterka %d -> blad %d krok %d glosy %x init %x scratch %x uspienie %x zawieszenia %d przywrocone %d %s\n", dead, e, steps, r[X_VOTES], r[X_INIT], r[X_SCR0], r[X_SLUMBER], hang, back, ok ? "ok" : "ZLE");
    }
    puts (z ? "TEST_ZLE" : "TEST_OK"); return z;
}
