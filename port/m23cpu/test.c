#include <stdio.h>
#include <string.h>
#include "cpu.h"
static u32 F[2][ROWS], perf[2], en = 1, invalid; static int temp = 400, over, under[2] = { 99, 99 }, maxw[2], badw, noise, Z, N; static int turbo = 99;
static int dom (u32 a, u32 *o) { if (a >= 0x18323000u && a < 0x18323940u) { *o = a - 0x18323000u; return 0; } if (a >= 0x18325800u && a < 0x18326140u) { *o = a - 0x18325800u; return 1; } return -1; }
static u32 rd (u32 a)
{
    u32 o; int d = dom (a, &o), i;
    if (d < 0) { i = (int)(a - 0x0C2630A0u) / 4; if (i < 1 || i > 12) badw++; return i > (int)(12 - invalid) ? 0 : 1u << 21 | ((u32)(temp - i) & 0xFFF); }
    if (o == 0) return en; if (o == 0x920) return perf[d];
    i = (int)(o - 0x110) / 32; if (o < 0x110 || i >= ROWS || (o & 31) != 0x10 && (o & 31) != 0x14) { badw++; return 0; }
    if ((o & 31) == 0x14) return 600 + i * 20; return F[d][i] == 300000 ? 6u << 16 : 1u << 30 | (i == turbo ? 1u : 6u) << 16 | F[d][i] / 19200;
}
static void wr (u32 a, u32 v) { u32 o; int d = dom (a, &o); if (d < 0 || o != 0x920 || v >= ROWS) { badw++; return; } perf[d] = v; if ((int)v > maxw[d]) maxw[d] = (int)v; }
static u32 measure (int d) { u32 f = F[d][perf[d]]; if ((int)perf[d] >= under[d]) f = F[d][under[d] - 1]; if (over) f = f * 2; return f / 1000 * (995 + noise); }
static void wait_ (void) { } static void say (const char *s, int d, u32 v) { (void)s; (void)d; (void)v; }
static cpu_t C;
static void init (void)
{
    static const u32 a[] = { 300000, 576000, 768000, 1017600, 1248000, 1324800, 1516800, 1612800, 1708800, 1804800 }, b[] = { 300000, 787200, 979200, 1036800, 1248000, 1401600, 1555200, 1766400, 1900800, 2073600, 2208000 };
    int i; for (i = 0; i < ROWS; i++) { F[0][i] = a[i < 10 ? i : 9]; F[1][i] = b[i < 11 ? i : 10]; }
    perf[0] = 2; perf[1] = 1; en = 1; invalid = 0; temp = 400; over = 0; under[0] = under[1] = 99; maxw[0] = maxw[1] = badw = 0; turbo = 99; memset (&C, 0, sizeof C); C.rd = rd; C.wr = wr; C.measure = measure; C.wait = wait_; C.say = say;
}
#define T(n, x) do { int k = !!(x); N++; Z += !k; printf ("%s %s\n", k ? "ok  " : "ZLE ", n); } while (0)
int main (void)
{
    u32 hi[2] = { 100, 100 }, lo[2] = { 3, 3 }, mid[2] = { 50, 50 }; int i, ok;
    init (); T ("odczyt tabeli", cpu_read (&C) == 0 && C.d[0].n == 10 && C.d[1].n == 11 && C.d[0].top == 9 && C.d[1].top == 10 && C.d[0].khz[2] == 768000 && !maxw[0] && !maxw[1]);
    T ("temperatura", cpu_temp (&C) == 399); temp = -50; T ("ponizej zera", cpu_temp (&C) == -51); temp = 400;
    T ("podnoszenie do konca", cpu_raise (&C) == 0 && C.d[0].top == 9 && C.d[1].top == 10 && maxw[0] == 9 && maxw[1] == 10 && perf[0] == 2 && perf[1] == 1);
    cpu_tick (&C, hi); T ("obciazenie: pelna predkosc od razu", perf[0] == 9 && perf[1] == 10); for (i = 0; i < 20; i++) cpu_tick (&C, lo); T ("bezczynnosc: wraca do poczatkowej", perf[0] == 2 && perf[1] == 1);
    cpu_tick (&C, hi); for (i = 0; i < 40; i++) { mid[0] = 90000000 / F[0][perf[0]]; mid[1] = 60000000 / F[1][perf[1]]; cpu_tick (&C, mid); } T ("srednie obciazenie: predkosc posrednia", F[0][perf[0]] >= 1248000 && F[0][perf[0]] <= 1516800 && F[1][perf[1]] >= 787200 && F[1][perf[1]] <= 1036800);
    temp = 760; for (ok = 1, i = 0; i < 4; i++) { u32 p = perf[1]; cpu_tick (&C, hi); if (i) ok &= perf[1] == p - 1; } T ("cieplo: zwalnia krok po kroku", ok); for (i = 0; i < 30; i++) cpu_tick (&C, hi); T ("dalej cieplo: predkosc poczatkowa", perf[0] == 2 && perf[1] == 1);
    temp = 600; for (i = 0; i < 30; i++) cpu_tick (&C, hi); T ("ostygl: pelna predkosc", perf[0] == 9 && perf[1] == 10); temp = 860; cpu_tick (&C, hi); T ("goraco: od razu w dol", perf[0] == 2 && perf[1] == 1);
    temp = 600; for (i = 0; i < 30; i++) cpu_tick (&C, hi); invalid = 6; cpu_tick (&C, hi); T ("czujniki zamilkly: w dol", perf[0] == 2 && perf[1] == 1);
    init (); cpu_read (&C); cpu_raise (&C); cpu_tick (&C, hi); cpu_restore (&C); T ("przywracanie", perf[0] == 2 && perf[1] == 1);
    init (); en = 0; T ("uklad wylaczony: bez zapisu", cpu_read (&C) == E_OFF && !maxw[0]); init (); F[0][4] = 100; T ("dziwna tabela: bez zapisu", cpu_read (&C) == E_TABLE && !maxw[0]);
    init (); perf[1] = 30; T ("dziwny krok: bez zapisu", cpu_read (&C) == E_TABLE); init (); invalid = 8; T ("brak czujnikow: bez zapisu", cpu_read (&C) == E_TEMP && !maxw[0]);
    init (); for (i = 0; i < ROWS; i++) F[0][i] = 300000 + 19200 * i; T ("tabela bez konca odrzucona", cpu_read (&C) == E_TABLE);
    init (); cpu_read (&C); over = 1; T ("za szybko: powrot", cpu_raise (&C) == E_FAST && perf[0] == 2 && perf[1] == 1 && maxw[0] == 3);
    init (); cpu_read (&C); under[1] = 6; T ("ograniczenie telefonu szanowane", cpu_raise (&C) == 0 && C.d[1].top == 5 && C.d[0].top == 9 && maxw[1] == 6);
    init (); cpu_read (&C); temp = 780; T ("cieply na starcie: bez podnoszenia", cpu_raise (&C) == 0 && C.d[0].top == 2 && maxw[0] == 2);
    init (); turbo = 10; T ("krok dla jednego rdzenia pominiety", cpu_read (&C) == 0 && C.d[1].top == 9 && cpu_raise (&C) == 0 && maxw[1] == 9);
    init (); perf[0] = 9; perf[1] = 10; T ("juz na maksimum", cpu_read (&C) == 0 && cpu_raise (&C) == 0 && C.d[0].top == 9); cpu_tick (&C, lo); T ("maksimum zostaje", perf[0] == 9);
    init (); perf[1] = 0; cpu_read (&C); cpu_raise (&C); cpu_tick (&C, lo); T ("duze rdzenie nie drzemia na 300 MHz", perf[1] == 1); temp = 900; cpu_tick (&C, lo); T ("goraco: takze 300 MHz", perf[1] == 0);
    T ("tylko wlasciwe rejestry", !badw); printf ("%d przypadkow, zle %d %s\n", N, Z, Z ? "TEST_ZLE" : "TEST_OK"); return Z;
}
