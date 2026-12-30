// PC check: a pretend chip that follows the wires, so the bus code itself is tested
#include <stdio.h>
#include <string.h>
#include "bl.h"
static int M[2], S, R[256], bit, sh, st, ptr, reading, noack, Bad, writes, addrok, stretch, stuck;       // M: we pull low, S: the chip pulls SDA low
static int L (int p) { return p == SDA ? !(M[SDA] || S || stuck > 0) : !(M[SCL] || stretch > 0); }
static void edge (int sda0, int scl0)
{
    int sda = L (SDA), scl = L (SCL);
    if (scl0 && scl && sda0 != sda) { S = 0; bit = 0; sh = 0; st = sda ? 0 : 1; reading = 0; return; }     // start, stop
    if (!scl0 && scl && st)
    {
        if (bit < 8 && !reading) sh = sh << 1 | sda;
        bit++;
    }
    if (scl0 && !scl && stuck) stuck--;
    if (scl0 && !scl && st)
    {
        if (reading) { if (bit == 9) { S = 0; st = 0; } else if (bit == 8) S = 0; else S = !(R[ptr] >> (7 - bit) & 1); return; }
        if (bit == 8)
        {
            S = !noack; if (st == 1) { addrok = (sh >> 1) == 0x11; if (!addrok) { S = 0; st = 0; return; } }
            else if (st == 2) ptr = sh; else { if (ptr != 4 && ptr != 5 && ptr != 8) { printf ("zapis do obcego rejestru %02x\n", ptr); Bad++; } R[ptr] = sh; writes++; }
        }
        if (bit == 9) { int rdw = st == 1 && (sh & 1); S = 0; bit = 0; sh = 0; st = st == 1 ? 2 : 3; if (rdw) { reading = 1; S = !(R[ptr] >> 7 & 1); } }
    }
}
static void low (void *c, int p, int v) { int a = L (SDA), b = L (SCL); (void)c; M[p] = v; edge (a, b); }
static int get (void *c, int p) { (void)c; return L (p); }
static void half (void *c) { int a = L (SDA), b = L (SCL); (void)c; if (stretch > 0) stretch--; edge (a, b); }
static void reset (void) { memset (M, 0, sizeof M); S = bit = sh = st = ptr = reading = noack = writes = stretch = stuck = 0; for (int i = 0; i < 256; i++) R[i] = 0x5A; R[4] = 3; R[5] = 0xC2; R[8] = 0x13; }
#define T(n, x) do { int ok_ = (x); printf ("%s %s\n", ok_ ? "ok  " : "ZLE ", n); if (!ok_) Bad++; } while (0)
int main (void)
{
    bl_t b = { 0, low, get, half, 0, 0, 0 }; int p, good = 1, i, foreign = 1;
    reset (); T ("rozpoznanie, sam odczyt", !bl_open (&b) && b.level == 1555 && !writes); T ("100% to maksimum Samsunga", bl_level (100) == 1555 && bl_percent (1555) == 100);
    for (p = 1; p <= 100; p++) { b.level = bl_level (p); if (bl_show (&b) || (R[5] << 3 | R[4]) != bl_level (p) || R[8] != 0x13 || bl_percent (bl_level (p)) != p || (p > 1 && bl_level (p) < bl_level (p - 1))) good = 0; } T ("1-100%", good);
    b.level = 99999; T ("za duzo jest ograniczone", !bl_show (&b) && R[5] == 0xC2 && R[4] == 3); b.level = -5; T ("za malo jest ograniczone", !bl_show (&b) && (R[5] << 3 | R[4]) == BL_MIN);
    b.off = 1; T ("wygaszenie", !bl_show (&b) && R[8] == 0); b.off = 0; T ("powrot", !bl_show (&b) && R[8] == 0x13);
    for (i = 0; i < 256; i++) if (i != 4 && i != 5 && i != 8 && R[i] != 0x5A) foreign = 0; T ("inne rejestry nietkniete", foreign && L (SDA) && L (SCL));
    reset (); stretch = 50; T ("uklad wstrzymuje zegar", !bl_open (&b)); reset (); stuck = 5; T ("zablokowana linia sie uwalnia", !bl_open (&b));
    reset (); noack = 1; T ("brak ukladu", bl_open (&b) == 1 && !writes); reset (); stretch = 1 << 30; T ("martwa linia nie wiesza", bl_open (&b) == 1); reset (); R[8] = 0; T ("nieznany stan odrzucony", bl_open (&b) == 2 && !writes);
    printf ("%s\n", Bad ? "TEST_BLAD" : "TEST_OK"); return Bad != 0;
}
