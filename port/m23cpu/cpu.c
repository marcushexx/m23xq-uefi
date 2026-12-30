#include "cpu.h"
#define EN    0x000
#define LUT   0x110
#define VOLT  0x114
#define PERF  0x920
#define TSENS 0x0C2630A0u
#define WARM  750       // 0.1 C: from here slower step by step
#define COOL  680
#define HOT   850       // straight back to the speed found at start
int cpu_temp (cpu_t *c)
{
    int i, ok = 0, max = -1000;
    for (i = 1; i <= 12; i++)           // 1-6 small cores, 7-8 cluster, 9-12 big cores
    {
        u32 v = c->rd (TSENS + 4 * i); int t = (int)(v & 0xFFF); if (!(v >> 21 & 1)) continue;
        if (t & 0x800) t -= 0x1000;
        if (t < -200 || t > 1250) return 10000;
        ok++; if (t > max) max = t;
    }
    return ok >= 8 ? max : 10000;
}
int cpu_read (cpu_t *c)
{
    int d, i;
    c->d[0].base = 0x18323000u; c->d[1].base = 0x18325800u; c->hot = 0;
    for (d = 0; d < 2; d++)
    {
        dom_t *m = &c->d[d]; u32 prev = 0; int last = -1; m->n = 0; m->top = -1;
        if (!(c->rd (m->base + EN) & 1)) return E_OFF;
        for (i = 0; i < ROWS; i++)
        {
            u32 v = c->rd (m->base + LUT + 32 * i), f = v >> 30 ? 19200 * (v & 0xFF) : 300000, cores = v >> 16 & 7;
            if (f == prev) break;                                   // the table ends by repeating its last row
            if (f < prev || f < 200000 || f > 2500000) return E_TABLE;
            m->khz[i] = f; m->mv[i] = c->rd (m->base + VOLT + 32 * i) & 0xFFF; if (cores != 1) last = i;
            prev = f; m->n = i + 1;
        }
        m->first = m->cur = (int)c->rd (m->base + PERF);
        if (m->n < 4 || m->n >= ROWS || last < 0 || m->first < 0 || m->first >= m->n) return E_TABLE;
        m->idle = m->first; while (m->khz[m->idle] < 700000 && m->idle < last) m->idle++;      // never doze below that: the big cores were left at 300 MHz
        m->top = last;                                              // rows for a single core only (boost) are left alone
    }
    return cpu_temp (c) < 10000 ? E_OK : E_TEMP;
}
static void set (cpu_t *c, int d, int row) { c->d[d].cur = row; c->wr (c->d[d].base + PERF, (u32)row); }
void cpu_restore (cpu_t *c) { set (c, 0, c->d[0].first); set (c, 1, c->d[1].first); }
int cpu_raise (cpu_t *c)
{
    int d, i;
    for (d = 0; d < 2; d++)
    {
        dom_t *m = &c->d[d]; int limit = m->top; m->top = m->first;
        for (i = m->first + 1; i <= limit; i++)
        {
            u32 f; int t = cpu_temp (c);
            if (t == 10000) { cpu_restore (c); return E_TEMP; }
            if (t >= WARM) { c->say ("za cieplo na nastepny krok, stopni", d, (u32)(t / 10)); break; }
            c->say ("ustawiam MHz", d, m->khz[i] / 1000); set (c, d, i); c->wait ();
            f = c->measure (d); c->say ("zmierzone MHz", d, f / 1000);
            if (f > m->khz[i] / 100 * 108) { cpu_restore (c); return E_FAST; }
            if (f < m->khz[i] / 100 * 92) { c->say ("telefon sam ogranicza, zostaje MHz", d, m->khz[m->top] / 1000); break; }
            m->top = i;
        }
        set (c, d, m->first);
    }
    return E_OK;
}
void cpu_tick (cpu_t *c, const u32 busy[2])
{
    int d, t = cpu_temp (c), span = c->d[0].top - c->d[0].first; if (c->d[1].top - c->d[1].first > span) span = c->d[1].top - c->d[1].first;
    if (t >= HOT) c->hot = span;                                    // hot = rows given up because of heat; an untrusted sensor counts as hot
    else if (t >= WARM) { if (c->hot < span) c->hot++; }
    else if (t < COOL && c->hot) c->hot--;
    for (d = 0; d < 2; d++)
    {
        dom_t *m = &c->d[d]; int cap = m->top - c->hot, r = m->cur, low = m->idle < m->top ? m->idle : m->top; u32 want = m->khz[m->cur] / 70 * busy[d];      // aim at 70 % busy
        if (cap < m->first) cap = m->first;
        if (busy[d] >= 70) r = cap;                                 // up at once, down one row at a time
        else if (r > low && m->khz[r - 1] >= want) r--;
        if (r < low) r = low;
        if (r > cap) r = cap;
        set (c, d, r);                                              // written every time: sleep may have reset it
    }
}
