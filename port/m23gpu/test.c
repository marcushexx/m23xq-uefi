// Fake phone: any access to a block without its clock or power counts as a hang
#include <stdio.h>
#include <string.h>
#include "probe.h"
static u32 R[8], INIT[8] = {0x80000000u,0x80000000u,0x80000000u,0x80000001u,0x80000000u,0x80000000u,0x80000000u,1}; // cfg mem dvm cx ahb gmu cxo gx
static int hang, dead, writes; static unsigned long long t;
static int ix (u32 a) { static const u32 A[8] = {0x145004,0x14500C,0x145014,0x3D9106C,0x3D91078,0x3D91098,0x3D9109C,0x3D9100C}; for (int i=0;i<8;i++) if (A[i]==a) return i; return -1; }
static u32 rd (u32 a)
{
    int gpucc = R[0] & 1, cx = gpucc && !(R[3] & 1) && dead != 4;
    if (a >= 0x3D90000 && a < 0x3D99000 && !gpucc) hang++;
    if (a == 0x3D7E220) { if (!cx || !(R[4]&1) || !(R[5]&1)) hang++; return dead == 6 ? 7 : (u32)(t * 192 / 10); }
    if (a == 0x3D40020 || a == 0x3D4003C) { if (!cx || !(R[4]&1) || !(R[1]&1) || !(R[2]&1)) hang++; return a == 0x3D40020 ? 0x7C013E05 : 0x20000000; }
    if (a == 0x3D91540) return cx ? 0x80000000u : 0;
    int i = ix (a); if (i < 0) { hang++; return 0; }
    if (i == 3) return R[3]; if (i == 7) return R[7];
    int on = (R[i] & 1) && !(dead == 2 && i == 0) && !(dead == 3 && i == 4) && !((i == 4 || i == 5 || i == 6) && !cx) && !(dead == 7 && i == 2);
    return (R[i] & 0x7FFFFFFFu) | (on ? 0 : 0x80000000u);
}
static void wr (u32 a, u32 v) { int i = ix (a); writes++; if (i < 0 || i == 7 || (i >= 3 && !(R[0] & 1))) { hang++; return; } R[i] = v; }
static void us (u32 n) { t += n; }
int main (void)
{
    io_t io = { rd, wr, us }; int bad = 0;
    int want[][3] = { {1,0,0},{2,0,0},{3,0,0},{4,0,0},{5,0,0},{5,2,2},{5,3,3},{5,4,4},{5,6,6},{5,7,7} };
    for (int k = 0; k < 10; k++)
    {
        u32 r[R_MAX]; memcpy (R, INIT, sizeof R); hang = writes = 0; dead = want[k][1];
        int e = gpu_probe (&io, want[k][0], r), back = 1;
        for (int i = 0; i < 8; i++) if ((R[i] ^ INIT[i]) & 0x7FFFFFFFu) back = 0;
        int ok = e == want[k][2] && !hang && back && (k || !writes); if (!ok) bad = 1;
        printf ("etap %d usterka %d -> blad %d licznik %u przywrocone %d zawieszenia %d %s\n", want[k][0], dead, e, r[R_CNT], back, hang, ok ? "ok" : "ZLE");
    }
    puts (bad ? "TEST_ZLE" : "TEST_OK"); return bad;
}
