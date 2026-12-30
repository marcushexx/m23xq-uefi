// One picture of the demo: a dark background, a green and an orange triangle turning in opposite directions. Used by the program and by the simulator.
#pragma once
#include "proto.h"
#include "state.h"
#define FN 512
#define F_CMD 0x30000u
#define F_SH  0x34000u
#define F_IMG 0x40000u
#define F_WORDS (sizeof FILL / 4 + sizeof TRI1 / 4 + sizeof TRI2 / 4)
#define K_BACK 0xFF401810u
#define K_ONE  0xFF00FF00u
#define K_TWO  0xFF0080FFu
static float fsin (float x)
{
    float y; int k = (int)(x / 6.2831853f); x -= (float)k * 6.2831853f; if (x > 3.14159265f) x -= 6.2831853f; if (x < -3.14159265f) x += 6.2831853f;
    if (x > 1.57079633f) x = 3.14159265f - x; if (x < -1.57079633f) x = -3.14159265f - x;
    y = x * x; return x * (1 - y / 6 * (1 - y / 20 * (1 - y / 42 * (1 - y / 72))));
}
static void corners (float *v, float a, float r)       // three corners, x y z w each
{
    for (int i = 0; i < 3; i++) { float b = a + 2.0943951f * (float)i; v[4 * i] = 256 + r * fsin (b); v[4 * i + 1] = 256 - r * fsin (b + 1.57079633f); v[4 * i + 2] = 0; v[4 * i + 3] = 1; }
}
static void frame (int t, float *v) { corners (v, 0.03f * (float)(t % 4189), 230); corners (v + 12, -0.05f * (float)(t % 2513), 90); }
static int side (const float *v, float x, float y)     // 1 inside, -1 outside, 0 within a pixel of an edge
{
    int in = 1, i;
    for (i = 0; i < 3; i++)
    {
        const float *p = v + 4 * i, *q = v + 4 * ((i + 1) % 3); float ex = q[0] - p[0], ey = q[1] - p[1], d = ex * (y - p[1]) - ey * (x - p[0]), l = ex * ex + ey * ey;
        if (d * d < 1.5f * l) in = in < 0 ? -1 : 0; else if (d < 0) in = -1;
    }
    return in;
}
static int check (const unsigned *img, const float *v) // wrong pixels, edges left out
{
    int bad = 0, x, y;
    for (y = 0; y < FN; y++) for (x = 0; x < FN; x++)
    {
        int a = side (v, (float)x + 0.5f, (float)y + 0.5f), b = side (v + 12, (float)x + 0.5f, (float)y + 0.5f); unsigned p = img[y * FN + x];
        if (!b || (b < 0 && !a)) continue;
        bad += p != (b > 0 ? K_TWO : a > 0 ? K_ONE : K_BACK);
    }
    return bad;
}
