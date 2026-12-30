#include "bl.h"
static int up (bl_t *b) { int i; b->low (b->c, SCL, 0); b->half (b->c); for (i = 0; i < 300; i++) { if (b->get (b->c, SCL)) return 0; b->half (b->c); } return -1; }
static void down (bl_t *b) { b->low (b->c, SCL, 1); b->half (b->c); }
static int start (bl_t *b)
{
    int i; b->low (b->c, SDA, 0); if (up (b)) return -1;
    for (i = 0; i < 9 && !b->get (b->c, SDA); i++) { down (b); if (up (b)) return -1; }        // someone was cut off in the middle of a byte
    if (!b->get (b->c, SDA)) return -1;
    b->low (b->c, SDA, 1); b->half (b->c); down (b); return 0;
}
static void stop (bl_t *b) { b->low (b->c, SDA, 1); b->half (b->c); up (b); b->low (b->c, SDA, 0); b->half (b->c); }
static int put (bl_t *b, int v)         // 0 = the chip answered
{
    int i, a; for (i = 7; i >= 0; i--) { b->low (b->c, SDA, !(v >> i & 1)); b->half (b->c); if (up (b)) return -1; down (b); }
    b->low (b->c, SDA, 0); b->half (b->c); if (up (b)) return -1; a = b->get (b->c, SDA); down (b); return a ? -1 : 0;
}
static int take (bl_t *b)               // one byte, not acknowledged: always the last one
{
    int i, v = 0; b->low (b->c, SDA, 0); for (i = 0; i < 8; i++) { b->half (b->c); if (up (b)) return -1; v = v << 1 | b->get (b->c, SDA); down (b); }
    if (up (b)) return -1; down (b); return v;
}
static int wr (bl_t *b, int r, int v) { int e = start (b) || put (b, 0x22) || put (b, r) || put (b, v); stop (b); return e ? -1 : 0; }
static int rd (bl_t *b, int r) { int v = -1; if (!start (b) && !put (b, 0x22) && !put (b, r) && !start (b) && !put (b, 0x23)) v = take (b); stop (b); return v; }
int bl_open (bl_t *b)
{
    int en = rd (b, 0x08), lo = rd (b, 0x04), hi = rd (b, 0x05), v; if (en < 0 || lo < 0 || hi < 0) return 1; v = hi << 3 | (lo & 7);
    if (en != 0x13 || !v) return 2;
    b->first = b->level = v > BL_MAX ? BL_MAX : v; b->off = 0; return 0;
}
int bl_show (bl_t *b)
{
    int t, v = b->level < BL_MIN ? BL_MIN : b->level > BL_MAX ? BL_MAX : b->level, en = b->off ? 0 : 0x13;
    for (t = 0; t < 3; t++)
    {
        if (wr (b, 0x04, v & 7) || wr (b, 0x05, v >> 3) || wr (b, 0x08, en)) continue;
        if ((rd (b, 0x04) & 7) == (v & 7) && rd (b, 0x05) == v >> 3 && rd (b, 0x08) == en) return 0;
    }
    return -1;
}
int bl_level (int p) { if (p < 1) p = 1; if (p > 100) p = 100; p--; return BL_MIN + (BL_MAX - BL_MIN) * (p * p + 10 * p) / (99 * 99 + 990); }
int bl_percent (int v) { int p = 1; while (p < 100 && bl_level (p) < v) p++; return p; }
