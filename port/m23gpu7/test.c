// Fake phone for gx.c: register file plus rules. A read or write of a block without its power or clock counts as a hang.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "gx.h"
#include "frame.h"
static struct { u32 a, v; } H[1 << 17]; static u32 *reg (u32 a) { u32 i = (a * 2654435761u) >> 15; while (H[i].a && H[i].a != a) i = (i + 1) & 0x1FFFF; H[i].a = a; return &H[i].v; }
static int hang, dead, gx, sptp, run, steps, hsk, cpon, drained, me, hf, dc, tz, sec; static u64 zat; static u32 db[0x8000], fw[0x1800], sq[0x2000], buf[1024 * BUF_PAGES];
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
    case G (0x806): return V (a);
    case G (0x210): return me == 9 ? 0x81 : 1;
    case G (0x3c46): return V (G (0x3c45)); case G (0x17): return V (G (0x16)); case G (0x1f8ec): return v;
    case G (0x400): return V (a) += 1000;
    case 0x3D40074: return 0;
    case G (0x1f8d0): return (sptp ? 0x28 : 0x14) | (gx ? 0 : 0xC0);
    }
    return v;
}
static int walk (u32 iova)      // what the GMU would reach
{
    u32 cb = 0x3D40000 + (2 << 3) * 0x1000 + 0x1000; if ((V (0x3D40000) & 0x401) != 0x400 || V (0x3D40800) != 0x80000005 || V (0x3D40C00) != 1 || V (0x3D40804) != 0x80000000 || V (0x3D40C04) != 1 || !(V (cb) & 1) || V (cb + 0x20) != 0xA0000000) return 0;
    u32 l1 = buf[2 * (iova >> 30)], l2; if ((l1 & 3) != 3) return 0; l2 = buf[((l1 & ~0xFFFu) - 0xA0000000) / 4 + 2 * ((iova >> 21) & 511)]; if ((l2 & 3) != 3) return 0;
    u32 l3 = buf[((l2 & ~0xFFFu) - 0xA0000000) / 4 + 2 * ((iova >> 12) & 511)]; if ((l3 & 0xFFF) != 0xE43) return 0;
    u32 pa = l3 & ~0xFFFu; return pa >= 0xA0003000 && pa < 0xA0000000 + BUF_PAGES * 0x1000;
}
// An independent reader of the command stream: checks parity, keeps the registers, fills and rasterises in plain C
static u32 S[0x10000], pos; static int live;
static int odd (u32 v) { return !(__builtin_popcount (v) & 1); }
static u32 *mem (u32 a) { if (a < 0x60000000 || a >= 0x60000000 + 0x1000 * WIN_PAGES || !walk (a)) { hang++; printf ("adres %x\n", a); return buf; } return buf + 1024 * 3 + (a - 0x60000000) / 4; }
static float F (u32 v) { float f; memcpy (&f, &v, 4); return f; }
static int prot, evil;            // protected mode on; a program touched a protected register
static int allowed (u32 r)
{
    for (int i = 0; i < 32; i++) { u32 p = V (G (0x850 + i)), a = p & 0x3FFFF, n = (p >> 18) & 0x1FFF; if (i == 31 ? r >= a : r >= a && r <= a + n) return 0; }
    return V (G (0x84F)) == 0xB;
}
static void draw (u32 *w, u32 v, int depth)
{
    u32 pos = 0;
    if (sec || me != 1) hang++;
    while (pos < v)
    {
        u32 h = w[pos++], n, op, i;
        if (h >> 28 == 4)
        {
            n = h & 0x7F; op = (h >> 8) & 0x3FFFF; if (((h >> 7) & 1) != (u32)odd (n) || ((h >> 27) & 1) != (u32)odd (op) || (op > 0xFFFF && !(depth && prot))) { hang++; puts ("pkt4"); return; }
            for (i = 0; i < n; i++) { if (depth && prot && !allowed (op + i)) { evil = 1; return; } S[op + i] = w[pos + i]; }
        }
        else if (h >> 28 == 7)
        {
            n = h & 0x3FFF; op = (h >> 16) & 0x7F; if (((h >> 15) & 1) != (u32)odd (n) || ((h >> 23) & 1) != (u32)odd (op)) { hang++; puts ("pkt7"); return; }
            u32 *a = w + pos;
            if (op == 0x46 && n == 4) *mem (a[1]) = a[3];
            else if (op == 0x3F) { if (depth || n != 3 || a[1]) hang++; else { draw (mem (a[0]), a[2], 1); if (evil) return; } }
            else if (op == 0x5F) { if (depth) hang++; prot = a[0]; }
            else if (op == 0x10) ;
            else if (op == 0x2C)
            {
                if (S[0x8C00] != 0x00F03080 || S[0x8400] != S[0x8C00] || S[0xACC0] != 0xF180 || S[0x8C17] != 0x30 || S[0x8E07] != 0x08000000 || (S[0x8C18] & 63)) { hang++; puts ("wypelnianie"); }
                u32 c = S[0x8C2C] | S[0x8C2D] << 8 | S[0x8C2E] << 16 | S[0x8C2F] << 24; 
                for (u32 y = S[0x8405] >> 16; y <= S[0x8406] >> 16; y++) for (u32 x = S[0x8405] & 0x3FFF; x <= (S[0x8406] & 0x3FFF); x++) *mem (S[0x8C18] + y * (S[0x8C1A] << 6) + 4 * x) = c;
            }
            else if (op == 0x38)
            {
                float p[3][4]; u32 c = 0, *ps = mem (S[0xA983]), *vs = mem (S[0xA81C]); int end = 0;
                if (n != 3 || a[0] != 0x84 || a[1] != 1 || a[2] != 3 || (S[0xA983] & 127) || (S[0xA81C] & 127) || S[0xA824] != 1 || S[0xAB05] != 1 || vs[1] != 0x03000000) { hang++; puts ("rysowanie"); }
                if ((S[0xA800] >> 7 & 63) != 1 || (S[0xA980] >> 7 & 63) != 1 || !(S[0xA823] & 256) || !(S[0xAB04] & 256) || !(S[0xB800] & 256) || !(S[0xBB10] & 256)) { hang++; puts ("shadery"); }
                if (S[0x8000] != 0x381 || S[0x8800] != 0xC00000 || S[0x80A1] != 0xC00000 || S[0x9301] != 0xFF0004 || S[0xA803] != 0xF00 || S[0xA802] != 1 || S[0x9B01] != 4 || S[0xA000] != 0x101 || S[0xA0D0] != 15 || S[0xA090] != 0xC8200000) { hang++; puts ("stan"); }
                for (i = 0; i < 16 && !end; i++) { u32 l = ps[2 * i], u = ps[2 * i + 1]; if (u == 0x03000000) end = 1; else if ((u & ~3u) == 0x20444000) c |= (u32)(F (l) * 255 + 0.5f) << (8 * (u & 3)); else if (u | l) { hang++; puts ("instrukcja"); } }
                if (!end || S[0xA98E] || S[0xA98B] != 15 || S[0x880D] != 15 || S[0x880C] != 1 || S[0xA98D] != 1 || S[0x8820] != 0x780 || S[0x8822] != 0x30 || S[0xA996] != 0x30) { hang++; puts ("wyjscie"); }
                for (i = 0; i < 12; i++) p[i / 4][i % 4] = F (*mem (S[0xA010] + (i / 4) * S[0xA013] + 4 * (i % 4)));
                if (S[0xA012] < 48) hang++;
                
                for (int y = 0; y <= (int)(S[0x80F1] >> 16); y++) for (int x = 0; x <= (int)(S[0x80F1] & 0x3FFF); x++)
                {
                    int s = 0; for (int k = 0; k < 3; k++) { float *q = p[k], *z = p[(k + 1) % 3]; s += (z[0] - q[0]) * (y + 0.5f - q[1]) - (z[1] - q[1]) * (x + 0.5f - q[0]) >= 0 ? 1 : -1; }
                    if (s == 3 || s == -3) *mem (S[0x8825] + y * (S[0x8823] << 6) + 4 * x) = c;
                }
            }
            else if (op != 0x46 && op != 0x26 && op != 0x65 && op != 0x1D && op != 0x64) { hang++; printf ("pakiet %x\n", op); }
        }
        else { hang++; printf ("slowo %x na %u\n", h, pos - 1); return; }
        pos += n;
    }
    if (pos != v) { hang++; puts ("dlugosc"); }
}
static void ringrun (u32 *w, u32 v)
{
    if (v < pos) { if (v) { hang++; puts ("zawiniecie"); } draw (w + pos, 8192 - pos, 0); } else draw (w + pos, v - pos, 0);
    if (evil || dead == 40) return;
    pos = v; V (G (0x806)) = v;
}
static void wr (u32 a, u32 v)
{
    chk (a); if (a >= G (0x3000) && a < G (0x3c00)) { hang++; puts ("VBIF"); }
    if (a == 0x3D91120) v &= ~1u;
    if (a == G (0x1b400 + 5) && dead == 8) v ^= 1;
    if (a == 0x3D9106C && (v & 1) && gx) hang++;                 // cutting CX under GX
    V (a) = v;
    if (a == G (0x1f800)) { run = !(v & 1); if (run) { if (memcmp (&(u32){V (G (0x1b400))}, fw, 4) || V (0xB290000 + 0x1140 * 4) != 0x80000001) hang++; if (!walk (0x60001000) || !walk (0x60008000) || !walk (0x60010000) || !walk (0x6002BFFC) || !walk (0x601FFFFC) || walk (0x60200000)) hang++; if (dead != 9) V (G (0x1f81c)) = 0xbabeface; } }
    if (a == G (0x1f994) && (v & (1u << 22)) && run && dead != 10) { int on = !V (G (0x1cbf8)); if (on && (V (G (0x1cbf9)) != 3 || V (G (0x1cbfa)) != 2)) hang++; if (!on && cpon && drained != 3) hang++; gx = on; if (!on) { ; V (G (0x1f8ec)) = 0xF; if (sptp) hang++; } V (G (0x1f992)) |= 1u << 30; }
    if (a == G (0x1f986) && v == 1 && dead != 16) V (G (0x1f980)) = 1;
    if (a == G (0x1f994) && v == 1)
    {
        static const u32 ord[5] = {0, 1, 4, 3, 5}, sz[5] = {5, 2, 43, 160, 1}; u32 *t = buf + 1024 * 11, *c = t + 6, *q = t + 18, h = t[1024 + c[10]];
        if (!V (G (0x1f980)) || !sptp || t[1] != 168 || t[2] != 6 || t[3] != 12 || c[1] != 0x60009000 || q[1] != 0x6000A000 || q[2] != 0xA04) hang++;
        if (hf > 4 || (h & 0xFF) != ord[hf] || ((h >> 8) & 0xFF) != sz[hf] || c[11] != ((c[10] + sz[hf]) & 1023)) { hang++; printf ("wiadomosc %x\n", h); return; }
        u32 *b = t + 1024 + c[10];
        if (hf == 2 && (b[1] != 2 || b[5] != 0x400203 || b[6] != 253000 || b[37] != 0x400202 || b[38] != 200000)) { hang++; printf ("predkosci %x %x\n", b[5], b[37]); }
        if (hf == 3 && (b[1] != 13 || b[6] != 0x50054 || b[24] != 0x50000 || b[32] != 0x40000000 || b[40] != 0x6000030c || b[129] != 0x600011ea)) { hang++; puts ("przepustowosc"); }
        c[10] = c[11];
        if (hf == 3 && dead == 17) { V (G (0x1f992)) |= 1u << 23; return; }
        if (hf == 1) { u32 e = q[11]; t[2048 + e] = 2 << 8 | 100; t[2049 + e] = 5; q[11] += 2; }       // an unrelated error report first
        { u32 e = q[11]; t[2048 + e] = 4 << 8 | 126; t[2049 + e] = h; t[2050 + e] = 0; q[11] = e + 4; }
        hf++; V (G (0x1f992)) |= 1;
    }
    if (a == G (0x1f994) && (v & (1u << 23))) { if (hf == 5 && V (G (0x1cbfd)) == 0x30000001 && dead != 18) { dc = 1; V (G (0x1cbff)) = 0; V (G (0x1f992)) |= 1u << 31; } else V (G (0x1f992)) |= 1u << 23; }
    if (a == G (0x1f994) && (v & (1u << 16))) { if (dc && dead != 13) { hsk = 1; V (G (0x1f992)) |= 1u << 24; } else V (G (0x1f992)) |= 1u << 23; }   // what the real phone did without messages
    if (a == G (0x3c45) && v == 1) drained = 1; if (a == G (0x3c45) && v == 2 && drained == 1) drained = 2; if (a == G (0x3c45) && !v && drained == 2) drained = 3;
    if (a == G (0x807) && V (G (0x808)) == 1)
    {
        u32 *w = buf + 1024 * 39, *q = buf + 1024 * 19; cpon = 1;
        if (!hsk || V (G (0x830)) != 0x60010000 || V (G (0x800)) != 0x60024000 || q[0] != sq[1] || q[0x1FFE] != sq[0x1FFF] || (V (G (0x802)) & 0x3F) != 12) hang++;
        if (v == 9 && w[0] == 0x70C80008 && w[1] == 0x2F && w[2] == 3 && dead != 14) { me = 9; V (G (0x806)) = 9; me = 1; }
        if (v == 14 && dead != 25) { if (tz != 3 || w[12] != 0x70E60001 || w[13]) { hang++; printf ("tryb %x\n", w[12]); } sec = 0; V (G (0x806)) = 14; }
        if (v == 20) { if (sec) hang++; if ((w[14] >> 16 & 0x7F) != 0x3D || (w[14] & 0x3FFF) != 4 || (w[19] >> 16 & 0x7F) != 0x12 || (w[19] & 0x3FFF) || !walk (w[15])) hang++; V (G (0x806)) = 20; if (dead != 26) { u32 *o = buf + 1024 * 3 + (w[15] - 0x60000000) / 4; o[0] = w[17]; o[1] = w[18]; } }
        if (v == 25) { if (sec || (w[20] >> 16 & 0x7F) != 0x46 || (w[20] & 0x3FFF) != 4 || w[21] != 4 || !walk (w[22])) hang++; V (G (0x806)) = 25; if (dead != 27) buf[1024 * 3 + (w[22] - 0x60000000) / 4] = w[24]; }
        if (live) { ringrun (w, v); return; }
        if (v == 12 && me == 1) { V (G (0x806)) = 12; if ((w[9] >> 28) == 4 && ((w[9] >> 8) & 0x3FFFF) == 0x883 && (w[9] & 0x7F) == 2 && dead != 15) { V (G (0x883)) = w[10]; V (G (0x884)) = w[11]; } }
    }
    if (a == G (0x1f991)) V (G (0x1f992)) &= ~v;
    if (a == G (0x1a881)) sptp = !(v & 1) && gx && dead != 11;
    if (a == G (0x23b07) && v == 1) V (0x3D8D010) |= 1u << 16;
    if (a == G (0x883) && dead == 12) V (a) = 0;
}
static u32 mdt[1677], b02[496], zapm[0x800];
static u64 smc (u32 fn, u64 info, u64 a, u64 b, u64 c, u64 *r1)
{
    *r1 = 0; if (!gx || !sptp || me != 1) hang++;
    switch (fn) {
    case 0x42000601: if (info != 1 || a != 0x02000601) hang++; *r1 = dead != 20; return 0;
    case 0x42000207: if (info != 1 || a != 13) hang++; *r1 = 0; return 0;
    case 0x42000201: if (tz || info != 0x82 || a != 13 || b != (0xA0000000 + 0x1000 * META_PAGE) || memcmp (buf + 1024 * META_PAGE, mdt, 6708)) hang++; if (dead == 22) return (u64)-2; tz = 1; return 0;
    case 0x42000202: if (tz != 1 || info != 3 || a != 13 || (b != 0x8B716000 && b != 0x8B715400) || c != 0x1000) hang++; if (dead == 23 || (dead == 28 && b == 0x8B716000)) { *r1 = 5; return 0; } tz = 2; zat = b; return 0;
    case 0x42000205: if (tz != 2 || info != 1 || a != 13 || memcmp (zapm + (zat - 0x8B715400) / 4, b02, 0x7C0) || zapm[(zat - 0x8B715400) / 4 + 0x1F0]) hang++; if (dead == 24) { *r1 = 0x13; return 0; } tz = 3; return 0;
    }
    hang++; return (u64)-1;
}
static void us (u32 n) { (void)n; } static void step (int n) { if (n < steps) hang++; steps = n; }
static void mkdb (void)
{
    unsigned char *b = (unsigned char *)db; memset (db, 0, sizeof db); db[1] = 0x0C0330DB;
    unsigned short *h = (unsigned short *)(b + 8); h[0] = 3; h[1] = 0; h[2] = 0x100; h[3] = 3;
    unsigned char *e = b + 144; memcpy (e, "mx.lvl", 6); *(unsigned short *)(e + 20) = 12; *(unsigned short *)(e + 22) = 0;
    memcpy (e + 24, "gfx.lvl", 7); *(unsigned short *)(e + 44) = 16; *(unsigned short *)(e + 46) = 12;
    memcpy (e + 48, "cx.lvl", 6); *(unsigned short *)(e + 68) = 12; *(unsigned short *)(e + 70) = 28; memcpy (e + 0x100 + 28, (unsigned short[6]){0, 16, 64, 128, 256, 384}, 12);
    unsigned short mx[6] = {0, 16, 64, 128, 256, 384}, gf[8] = {0, 16, 48, 64, 128, 192, 256, 0}; memcpy (e + 0x100, mx, 12); memcpy (e + 0x100 + 12, gf, 16);
}
static void nap (void) {}
static u32 rr[X_MAX];
static u32 *user (u32 o) { return buf + 1024 * 3 + o / 4; }
static void put (u32 o, const void *p, u32 n) { memcpy (user (o), p, n); }
static int programs (const gx_t *g)      // what the driver does for programs, 1500 pictures, so the ring wraps
{
    float v[24]; int t, z = 0; u32 seqs = 0;
    put (F_CMD, FILL, sizeof FILL); put (F_CMD + sizeof FILL, TRI1, sizeof TRI1); put (F_CMD + sizeof FILL + sizeof TRI1, TRI2, sizeof TRI2);
    put (F_SH, VS, sizeof VS); put (F_SH + 0x100, PS1, sizeof PS1); put (F_SH + 0x200, PS2, sizeof PS2);
    if (gx_submit (g, rr, 0x24000, 10) || gx_submit (g, rr, M23_END, 1) || gx_submit (g, rr, F_CMD, 0) || gx_submit (g, rr, F_CMD + 4, 1) || gx_submit (g, rr, M23_END - 64, 17) || gx_submit (g, rr, F_CMD, 0xFFFFFFFF)) { puts ("przyjete zle polecenie"); return 0; }
    for (t = 0; t < 12; t++)
    {
        frame (t * 97, v); put (F_SH + 0x300, v, 48); put (F_SH + 0x340, v + 12, 48); memset (user (F_IMG), 0x33, FN * FN * 4);
        if (gx_submit (g, rr, F_CMD, F_WORDS) != 1) { puts ("obrazek nie gotowy"); return 0; }
        z += check (user (F_IMG), v); if (t == 5) { v[0] += 40; if (!check (user (F_IMG), v)) { puts ("kontrola nie widzi bledu"); return 0; } }
    }
    { u32 nop[2] = { 0x70268000, 0x70268000 }; put (F_CMD + 0x3000, nop, 8); }
    for (t = 0; t < 3000; t++) { if (gx_submit (g, rr, F_CMD + 0x3000, 2) != 1) { printf ("polecenie %d\n", t); return 0; } seqs++; }
    if (z) printf ("zle piksele %d\n", z);
    return !z && seqs == 3000;
}
int main (void)
{
    int D[] = {0, 2, 3, 4, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 20, 28, 22, 23, 24, 25, 26, 27, 19, 40, 41, 42}, z = 0;
    for (u32 i = 0; i < 0x1800; i++) fw[i] = i * 0x01010101 + 7;
    for (int i = 0; i < 1677; i++) mdt[i] = i * 31 + 5;
    mdt[0] = 0x464C457F; mdt[34] = 0x7C0; mdt[35] = 0x08000007; for (int i = 0; i < 496; i++) b02[i] = i * 13 + 1;
    for (int k = 0; k < 28; k++)
    {
        memset (H, 0, sizeof H); memset (buf, 0, sizeof buf); hf = dc = tz = 0; sec = 1; pos = 25; live = prot = evil = 0; memset (S, 0, sizeof S); hsk = cpon = drained = me = 0; for (u32 i = 0; i < 0x2000; i++) sq[i] = i * 77 + 3; memset (zapm, 0x55, sizeof zapm); hang = gx = sptp = run = steps = 0; dead = D[k]; mkdb (); if (dead == 2) db[1] = 0;
        V (0x145004) = 0x80000000; V (0x3D9106C) = 1; V (0x145014) = 0; V (0x152008) = 0x40; V (0x3D91098) = 0x4220; V (0x3D40000) = 1; V (G (0x1c400 + 0xff8)) = 0x20010004;
        gx_t g = { rd, wr, us, nap, step, fw, sizeof fw, sq, sizeof sq, buf, 0xA0000000, smc, mdt, dead == 19 ? 6000 : 6708, b02, 0x7C0, zapm }; u32 r[X_MAX]; int e = gx_start (&g, r), want = dead == 28 || dead >= 40 ? 0 : dead, prog = 1; live = 1;
        if (e == 0)
        {
            if (!gx || !sptp || steps != 17) hang++;
            if (dead == 0) prog = programs (&g);
            if (dead >= 40)     // 40 the GPU hangs; 41 and 42 a program goes for the memory protection / the ring address
            {
                u32 c[2] = { dead == 42 ? 0x48080001 : 0x49000001, 0 };
                u32 reg = dead == 42 ? 0x800 : 0x10000; c[0] = 4u << 28 | 1 | (u32)odd (1) << 7 | reg << 8 | (u32)odd (reg) << 27; if (dead == 40) c[0] = c[1] = 0x70268000;
                put (F_CMD, c, 8); prog = gx_submit (&g, rr, F_CMD, 2) == -1 && gx_submit (&g, rr, F_CMD, 2) == 0 && evil == (dead > 40);
            }
            gx_stop (&g, r); gx_stop (&g, r);
        }
        else if (gx_submit (&g, rr, F_CMD, 2)) prog = 0;
        int back = !(V (0x145004) & 1) && (V (0x3D9106C) & 1) && V (0x152008) == 0x40 && !(V (0x14500C) & 1) && !(V (0x12D038) & 1);
        int ok = e == want && prog && steps <= 21 && !hang && !gx && !sptp && back && !run; if (!ok) z = 1;
        printf ("usterka %d -> blad %d krok %d glosy %x init %x wpis %x uspienie %x zawieszenia %d przywrocone %d %s\n", dead, e, steps, r[X_VOTES], r[X_INIT], r[X_CPSCR0], r[X_SLUMBER], hang, back, ok ? "ok" : "ZLE");
    }
    puts (z ? "TEST_ZLE" : "TEST_OK"); return z;
}
