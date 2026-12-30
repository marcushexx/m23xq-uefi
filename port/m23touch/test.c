/* Simulated NT36672C behind four pins. usage: test <firmware> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nvt.h"
static u8 mem[1 << 23], *fw; static u32 fwn, pg; static int clk, mosi, cs = 1, bits, nbytes, out, rdmode; static u8 in, sh; static u32 addr; static long edges, viol; static int dead, wantbad, boots, stopat = -1, ncalls;
static void boot(void)
{	/* the chip checks what the host loaded */
	u32 end = *(u32 *)fw, p; int ok = 1; const u32 *h = (u32 *)fw;
	if (!(mem[0x3f30e] & 0x80)) ok = 0;
	for (int i = 0; i < 2; i++) if (memcmp(mem + h[i * 3 + 1], fw + h[i * 3], h[i * 3 + 2] + 1)) { ok = 0; printf("sekcja %d zla\n", i); }
	for (p = 0x30; p < end; p += 16) { const u32 *s = (u32 *)(fw + p); if (s[1] && memcmp(mem + s[0], fw + s[2], s[1] + 1)) { ok = 0; printf("sekcja %x zla\n", p); } }
	if (memcmp(mem + 0x3f100, fw + 0x18, 4) || memcmp(mem + 0x3f104, fw + 0x1c, 4)) ok = 0;
	u32 l = mem[0x3f118] | mem[0x3f119] << 8 | mem[0x3f11a] << 16; if (l != h[2]) ok = 0;
	boots++; mem[0x22d60] = ok && !(wantbad && boots <= wantbad) ? 0xa1 : 0; if (!ok) printf("chip: zly start\n");
}
static void byte(u8 b)
{
	int i = nbytes++;
	if (i == 0) { in = b; addr = pg | (b & 0x7f); rdmode = 0; if (b == 0xff) rdmode = 2; else if (!(b & 0x80)) rdmode = 1; return; }
	if (rdmode == 2) { if (i == 1) pg = (u32)b << 15; else if (i == 2) pg |= (u32)b << 7; return; }
	if (rdmode == 1) return;
	mem[addr] = b;
	if (addr == 0x3f0fe && b == 0x69) { mem[0x3f0fe] = 0; const u8 id[] = {0x0c,0xff,0xff,0x72,0x66,0x03}; memcpy(mem + 0x3f004, id, 6); mem[0x3f310] = 0xff; }
	if (addr == 0x3f10d && b == 1) boot();
	addr++;
}
static u8 next(void) { return rdmode == 1 && nbytes >= 2 && !dead ? mem[addr + nbytes - 2] : 0xff; }
static void set(void *c, int pin, int v)
{
	edges++;
	if (pin == PIN_CS) { if (clk) viol++; if (cs == v) viol += bits != 0; cs = v; bits = nbytes = 0; rdmode = 0; out = 1; }
	else if (pin == PIN_MOSI) { if (clk && !cs) viol++; mosi = v; }
	else { if (!cs && v && !clk) { sh = (u8)(sh << 1 | mosi); if (nbytes >= 2) out = next() >> (7 - bits) & 1; if (++bits == 8) { u8 b = sh; bits = 0; byte(b); } } clk = v; }
}
static int get(void *c) { if (!clk) viol++; return out; }
static void ms(void *c, int m) {}
static int stop(void *c) { return stopat >= 0 && ncalls++ >= stopat; }
static void frame(int n, const int *v, int bad)
{
	u8 *d = mem + 0x22d00, s = 0; memset(d, 0, 65);
	for (int i = 0; i < n; i++, v += 4) { u8 *p = d + i * 6; p[0] = v[0] << 3 | v[1]; p[1] = v[2] >> 4; p[2] = v[3] >> 4; p[3] = (v[2] & 15) << 4 | (v[3] & 15); p[4] = 20; }
	for (int i = 0; i < 64; i++) s += d[i]; d[64] = (u8)(0 - s + bad);
}
static int fails; static void ck(int ok, const char *t) { printf("%s %s\n", ok ? "ok  " : "ZLE ", t); fails += !ok; }
int main(int ac, char **av)
{
	FILE *f = fopen(av[1], "rb"); fw = malloc(1 << 20); fwn = fread(fw, 1, 1 << 20, f); struct nvt n = { 0, set, get, ms, stop, fw, fwn }; struct nvt_finger p[10]; int r;
	ck((r = nvt_probe(&n)) == 0, "rozpoznanie ukladu"); ck((r = nvt_start(&n)) == 0 && n.state == 0xa1, "wgranie pliku i start"); printf("     %ld zmian nozek, firmware %u B\n", edges, fwn);
	int a[] = {1,1,0,0, 2,2,1079,2407}; frame(2, a, 0); edges = 0; r = nvt_points(&n, p); ck(r == 2 && !p[0].x && !p[0].y && p[1].id == 2 && p[1].x == 1079 && p[1].y == 2407, "dwa palce w rogach"); printf("     %ld zmian nozek na odczyt\n", edges);
	int b[] = {1,3,500,900, 3,6,123,2001}; frame(2, b, 0); r = nvt_points(&n, p); ck(r == 1 && p[0].id == 3 && p[0].x == 123 && p[0].y == 2001, "jeden podniesiony, jeden w rekawiczce");
	int t[40]; for (int i = 0; i < 10; i++) { t[i*4] = i + 1; t[i*4+1] = 2; t[i*4+2] = i * 100 + 7; t[i*4+3] = i * 240 + 3; } frame(10, t, 0); r = nvt_points(&n, p); int g = r == 10; for (int i = 0; i < 10 && g; i++) g = p[i].x == i * 100 + 7 && p[i].y == i * 240 + 3; ck(g, "dziesiec palcow");
	int o[] = {1,1,1080,5, 11,1,5,5, 4,1,9,2408, 5,1,1,1, 5,2,3,3}; frame(5, o, 0); r = nvt_points(&n, p); ck(r == 1 && p[0].id == 5 && p[0].x == 1, "poza ekranem i powtorki odrzucone");
	frame(2, a, 1); ck(nvt_points(&n, p) == -1, "zla suma"); frame(0, a, 0); ck(nvt_points(&n, p) == 0, "brak palcow");
	memset(mem + 0x22d00, 0xfd, 65); ck(nvt_points(&n, p) == -2, "uklad zgubil program"); memset(mem + 0x22d00, 0x77, 65); ck(nvt_points(&n, p) == -1, "uklad w uspieniu");
	boots = 0; wantbad = 1; ck(nvt_start(&n) == 0 && boots == 2, "powtorka po nieudanym starcie"); boots = 0; wantbad = 9; ck(nvt_start(&n) == -12 && boots == 3, "trzy nieudane starty"); wantbad = 0;
	stopat = 5; ncalls = 0; ck(nvt_start(&n) == -21, "przerwanie w trakcie wgrywania"); stopat = -1; dead = 1; ck(nvt_probe(&n) == -2, "brak ukladu"); dead = 0;
	n.fw_size = 0x90; ck(nvt_start(&n) == -10, "za krotki plik"); n.fw_size = fwn / 2; ck(nvt_start(&n) < 0, "uciety plik"); n.fw_size = fwn;
	ck(viol == 0, "kolejnosc zmian na nozkach"); printf(fails ? "BLEDY %d\n" : "TEST_DOTYKU_OK\n", fails); return fails != 0;
}
