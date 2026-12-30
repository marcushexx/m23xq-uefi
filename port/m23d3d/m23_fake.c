// PC only: takes the place of the GPU. Draws nothing, but reads every command the way the GPU would and complains about anything our phone would choke on.
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "m23_umd.h"
void m23_fake_submit (uint8_t *heap, uint32_t size, const m23_list_t *l); void m23_fake_report (void);
static const uint32_t PROTECT[32] = {
#include "m23_protect.inc"
};
static uint8_t *H; static uint32_t N; unsigned m23_fake_bad, m23_fake_packets, m23_fake_draws, m23_fake_blits; static unsigned Ops[128]; static float Const[4], Seen[64][4]; static unsigned SeenN;
static void Bad (const char *s, uint32_t a, uint32_t b) { if (m23_fake_bad++ < 40) { printf ("GPU: %s %x %x\n", s, a, b); fflush (stdout); } }
static uint32_t Odd (uint32_t v) { return !(__builtin_popcount (v) & 1); }
static uint32_t *At (uint32_t lo, uint32_t hi, uint32_t bytes, const char *w) { if (hi || lo < M23_HEAP_VA || lo - M23_HEAP_VA >= N || bytes > N - (lo - M23_HEAP_VA) || (lo & 3)) { Bad (w, lo, hi); return 0; } return (uint32_t *)(H + (lo - M23_HEAP_VA)); }
static int Allowed (uint32_t r) { for (int i = 0; i < 32; i++) { uint32_t p = PROTECT[i], a = p & 0x3FFFF, n = (p >> 18) & 0x1FFF; if (i == 31 ? r >= a : r >= a && r <= a + n) return (p >> 31) == 0 && 0; } return 1; }
static void Walk (const uint32_t *w, uint32_t n, int depth)
{
    uint32_t p = 0, i;
    if (depth > 3) { Bad ("za gleboko", depth, 0); return; }
    while (p < n)
    {
        uint32_t h = w[p++], c, op; const uint32_t *a = w + p;
        if (h >> 28 == 4)
        {
            c = h & 0x7F; op = (h >> 8) & 0x3FFFF; if (((h >> 7) & 1) != Odd (c) || ((h >> 27) & 1) != Odd (op) || !c || p + c > n) { Bad ("pkt4", h, p); return; }
            for (i = 0; i < c; i++) if (!Allowed (op + i)) Bad ("rejestr zabroniony", op + i, a[i]);
        }
        else if (h >> 28 == 7)
        {
            c = h & 0x3FFF; op = (h >> 16) & 0x7F; if (((h >> 15) & 1) != Odd (c) || ((h >> 23) & 1) != Odd (op) || p + c > n) { Bad ("pkt7", h, p); return; }
            Ops[op]++; const uint32_t *t; uint32_t *m;
            if (op == 0x46 && c == 4) { if ((m = At (a[1], a[2], 4, "adres znacznika"))) *m = a[3]; }
            else if (op == 0x3D && c >= 3) { if ((m = At (a[0], a[1], 4 * (c - 2), "zapis"))) memcpy (m, a + 2, 4 * (c - 2)); }
            else if (op == 0x3F || op == 0x37) { if (depth > 1) Bad ("lista w liscie", depth, 0); if ((t = At (a[0], a[1], 4 * (a[2] & 0xFFFFF), "lista"))) Walk (t, a[2] & 0xFFFFF, depth + 1); }
            else if (op == 0x43) for (i = 0; i + 2 < c; i += 3) { if ((a[i] & 0xFFFF) && !(a[i] & 0x60000) && (t = At (a[i + 1], a[i + 2], 4 * (a[i] & 0xFFFF), "stan"))) Walk (t, a[i] & 0xFFFF, depth + 1); }    // CP_SET_DRAW_STATE
            else if (op == 0x34 || op == 0x36 || op == 0x32 || op == 0x30)       // CP_LOAD_STATE6; source 2 = from memory, type 1 = constants
            {
                if (((a[0] >> 16) & 3) == 2 && a[0] >> 22 && (t = At (a[1] & ~3u, a[2], 16, "shader lub stale")) && ((a[0] >> 14) & 3) == 1 && (a[0] >> 18 & 15) == 8) memcpy (Const, t, 16);     // block 8: vertex shader
            }
            else if (op == 0x5F || op == 0x66) Bad ("polecenie zastrzezone", op, a[0]);
            if (op == 0x38 || op == 0x24 || op == 0x28 || op == 0x29 || op == 0x2A) { m23_fake_draws++; if (op == 0x38 && SeenN < 64 && (!SeenN || memcmp (Seen[SeenN - 1], Const, 16))) memcpy (Seen[SeenN++], Const, 16); }
            if (op == 0x2C || op == 0x3B) m23_fake_blits++;
        }
        else { Bad ("slowo", h, p - 1); return; }
        m23_fake_packets++; p += c;
    }
}
void m23_fake_submit (uint8_t *heap, uint32_t size, const m23_list_t *l)
{
    H = heap; N = size; if (l->magic != M23_LIST || l->at || l->size != size || !l->n || l->n > M23_LIST_MAX) Bad ("naglowek listy", l->n, l->size);
    for (unsigned i = 0; i < l->n; i++) { if ((l->ib[i].offset & 3) || l->ib[i].offset >= size || l->ib[i].words > (size - l->ib[i].offset) / 4) Bad ("pozycja listy", l->ib[i].offset, l->ib[i].words); else Walk ((uint32_t *)(heap + l->ib[i].offset), l->ib[i].words, 1); }
}
void m23_fake_report (void) { printf ("GPU udawane: pakietow %u, rysowan %u, kopiowan %u, bledow %u; polecenia:", m23_fake_packets, m23_fake_draws, m23_fake_blits, m23_fake_bad); for (int i = 0; i < 128; i++) if (Ops[i]) printf (" %x:%u", i, Ops[i]); printf ("\nstale kolejnych rysowan:"); for (unsigned i = 0; i < SeenN; i++) printf (" (%g %g %g %g)", Seen[i][0], Seen[i][1], Seen[i][2], Seen[i][3]); puts (""); }
