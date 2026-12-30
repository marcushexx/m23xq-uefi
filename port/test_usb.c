// Runs M23Usb.c against a simulated I2C bus with an SM5714. build: gcc -DM23_TEST -o t test_usb.c
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
typedef uint64_t UINT64; typedef uint32_t UINT32; typedef uint8_t UINT8, BOOLEAN; typedef uint16_t UINT16; typedef uintptr_t UINTN; typedef intptr_t INTN;
typedef struct { UINT32 a; UINT16 b, c; UINT8 d[8]; } EFI_GUID;
#define VOID void
#define STATIC static
#define TRUE 1
#define FALSE 0
static uint32_t ctl[2] = {0x1084, 0x1084}, lat[2]; static uint32_t gctl, dctl, soft, dead_toggle; static int toggled; static long us;
#include <assert.h>
static uint16_t fg[256], sram[256]; static int mack, nb, nofg;
static uint8_t chg[256], pd[256], sw[256]; static int plug, ext, absent;
#define LOW(i) ((ctl[i] & 0x200) && !(lat[i] & 2))
static int sl_sda = 1, psda = 1, pscl = 1, st = 0, bit, byte_, dev, reg, rd, first, writes;
static void upd(void) {
  int scl = !LOW(1), m = !LOW(0), sda = m && sl_sda;
  if (pscl && scl && psda && !sda) { st = 1; bit = byte_ = 0; sl_sda = 1; }              // start
  else if (pscl && scl && !psda && sda) { st = 0; sl_sda = 1; }                          // stop
  else if (!pscl && scl) { if (st == 4 && bit == 8) mack = !m; if (st == 1 || st == 2 || st == 3) { if (bit < 8) byte_ = byte_ << 1 | sda; } bit++; }
  else if (pscl && !scl && st) {
    if (st == 4) { if (bit == 9 && mack && dev == 0x71) { bit = 0; rd = fg[reg] >> (nb++ & 1 ? 8 : 0) & 255; sl_sda = rd >> 7 & 1; } else if (bit == 9) st = 0, sl_sda = 1; else sl_sda = bit < 8 ? rd >> (7 - bit) & 1 : 1; }
    else if (bit == 8) {                                                                  // ack slot
      int ok = 1;
      if (st == 1) { dev = byte_ >> 1; ok = !absent && (dev == 0x49 || dev == 0x33 || dev == 0x25 || (dev == 0x71 && !nofg)); if (dev != 0x71 || !(byte_ & 1)) nb = 0; }
      else if (st == 2) reg = byte_;
      else if (dev == 0x71) { fg[reg] = nb++ & 1 ? (fg[reg] & 255) | byte_ << 8 : (fg[reg] & 0xff00) | byte_; if (reg == 0x8c) fg[0x8d] = sram[fg[reg] & 255]; else { printf("  ZLY ZAPIS FG\n"); exit(1); } }
      else { (dev == 0x49 ? chg : dev == 0x33 ? pd : sw)[reg] = byte_; writes++; if (dev == 0x33 && reg == 0x2b && byte_ == 0x80) pd[0x28] = plug; }
      if (dev == 0x49) chg[0x0d] = 8 | ext;
      if (ok) sl_sda = 0; else st = 0;
    } else if (bit == 9) {
      sl_sda = 1; bit = 0;
      if (st == 1 && (byte_ & 1)) { if (dev == 0x71) { nb = 1; rd = fg[reg] & 255; } else rd = (dev == 0x49 ? chg : dev == 0x33 ? pd : sw)[reg]; st = 4; sl_sda = rd >> 7 & 1; } else st = st == 1 ? 2 : 3;
      byte_ = 0;
    }
  }
  pscl = scl; psda = !LOW(0) && sl_sda;
}
static uint64_t guard[24];
#define GUARD guard
#define NOTES ((uint32_t *)guard + 16)
#define FLUSH(p)
#define FLUSHALL(p)
typedef uint64_t EFI_PHYSICAL_ADDRESS;
#define AllocateMaxAddress 1
#define EfiBootServicesData 4
typedef void *EFI_EVENT; typedef struct { int (*AllocatePages)(int, int, UINTN, EFI_PHYSICAL_ADDRESS *); int (*FreePages)(EFI_PHYSICAL_ADDRESS, UINTN); void (*CreateEvent)(int, int, void (*)(EFI_EVENT, void *), void *, EFI_EVENT *); } BS;
#define EFIAPI
#define EVT_SIGNAL_EXIT_BOOT_SERVICES 1
#define TPL_CALLBACK 8
static void (*exitcb)(EFI_EVENT, void *); static void ce(int a, int b, void (*f)(EFI_EVENT, void *), void *c, EFI_EVENT *e) { exitcb = f; }
#include <malloc.h>
static int leak; static int ap(int a, int b, UINTN n, EFI_PHYSICAL_ADDRESS *p) { *p = (uintptr_t)memalign(4096, n * 4096); leak++; return 0; }
static int fp(EFI_PHYSICAL_ADDRESS p, UINTN n) { free((void *)(uintptr_t)p); leak--; return 0; }
static BS bs_ = {ap, fp, ce}, *gBS = &bs_; static uint32_t smr[32], s2cr[32], cbar[64], sctlr[64], refuse;   // SMMU: 64 KB pages, 64 banks
static void pin(uintptr_t a) { if (a != 0x0F11B000 && a != 0x0F11B004 && a != 0x0F11C000 && a != 0x0F11C004) { printf("  ZLY ADRES %lx\n", a); exit(1); } }
// port model for HOST (): answers only with a PHY started by exactly Samsung's host sequence, and (stuck) only after a controller reset
static const int SEQ[][2] = {{0x210,0x23},{0x4,0x3},{0x18c,0x7c},{0x2c,0x80},{0x184,0xa},{0xb4,0x19},{0x194,0x40},{0x198,0x15},{0x214,0x21},{0x220,0x8},{0x224,0x58},{0x240,0x46},{0x244,0x2b},{0x248,0xca},{0x24c,0x0},{0x250,0x3},{0x23c,0x30},{0x210,0x22}};
static struct { int on, stuck, nophy, bcr, phybcr, n, bad, tries, fresh; uint32_t r[0x1000]; uint32_t gctl, q, p2, dctl; } H;
static int up(void) { return H.n == 18 && !H.nophy && !H.stuck && (H.q & 0x109) == 9 && (H.gctl & 0x3800) == 0x1000 && !(H.p2 >> 31) && !(H.dctl >> 31); }
static uint32_t hrd(uintptr_t a) {
  if (a >> 20 == 0xa6 && H.bcr) { puts("  DOSTEP W RESECIE"); H.bad++; }
  if (a == 0x0A60C110) return H.gctl; if (a == 0x0A6F8808) return H.q; if (a == 0x0A60C200) return H.p2; if (a == 0x0A60C704) return H.dctl; if (a == 0x0A60C70C) return H.dctl >> 31 ? 0 : 1 << 22;
  if (a == 0x0A600020) return 0; if (a == 0x0A600024) return up(); if (a == 0x0011A000) return H.bcr; if (a == 0x0011D000) return H.phybcr;
  if (a == 0x088E31A0) return H.n == 18 && !H.nophy; if (a == 0x088E3240) return 0x35;
  if (a == 0x0011A018 || a == 0x0011A014 || a == 0x0A6F8810 || a == 0x0A6F8830 || a == 0x0A60C2C0 || a == 0x0A60C100 || a == 0x0A60C11C || a == 0x0A60C12C || a == 0x0A60C630) return H.fresh ? 0 : 0x100;
  printf("  ZLY ODCZYT %lx\n", a); exit(1); }
static void hwr(uintptr_t a, uint32_t v) {
  if (a >> 20 == 0xa6 && H.bcr) { puts("  ZAPIS W RESECIE"); H.bad++; }
  if (a == 0x0A60C110) { if (v & 0x800 && !(H.gctl & 0x800)) H.tries++; H.gctl = v; } else if (a == 0x0A6F8808) H.q = v; else if (a == 0x0A60C200) H.p2 = v; else if (a == 0x0A60C704) H.dctl = v;
  else if (a == 0x0011A000) { if (H.bcr && !(v & 1)) { H.stuck = 0; H.gctl = 0x3000; H.q = 4; H.p2 = 0x40; } H.bcr = v & 1; }
  else if (a == 0x0011D000) { if (v & 1) H.n = 0; H.phybcr = v & 1; }
  else if (a >> 12 == 0x088E3) { int o = a & 0xfff, w = H.n < 18 ? (SEQ[H.n][0] == 0x240 ? 0x36 : SEQ[H.n][1]) : -1; if (H.phybcr || !(H.gctl & 0x800) || H.n > 17 || o != SEQ[H.n][0] || (int)v != w) { printf("  ZLA SEKWENCJA PHY %x=%x\n", o, v); H.bad++; } H.n++; }
  else if (a != 0x0011A018 && a != 0x0011A014 && a != 0x0A6F8810 && a != 0x0A6F8830 && a != 0x0A60C2C0 && a != 0x0A60C100 && a != 0x0A60C11C && a != 0x0A60C12C && a != 0x0A60C630) { printf("  ZLY ZAPIS %lx\n", a); exit(1); } }
static uint32_t rdr(uintptr_t a) {
  if (H.on) return hrd(a);
  if (a == 0x0A60C110) return gctl;
  pin(a); int i = (a & 0xf000) == 0xc000; if (a & 4) return i ? !LOW(1) : (!LOW(0) && sl_sda); return ctl[i];
}
static void wrr(uintptr_t a, uint32_t v) {
  if (H.on) { hwr(a, v); return; }
  pin(a); int i = (a & 0xf000) == 0xc000; if (a & 4) lat[i] = v; else ctl[i] = v; upd(); }
#define RD rdr
#define WR wrr
#define US(n) (us += (n))
#define EFI_D_ERROR 0
#define DEBUG(x) dbg x
static void dbg(int l, const char *f, ...) { __builtin_va_list a; __builtin_va_start(a, f); char g[300], *q = g; for (; *f; f++) { *q++ = *f; if (*f == '%' && f[1] == 'a') { *q++ = 's'; f++; } } *q = 0; vprintf(g, a); __builtin_va_end(a); }
static void EfiEventGroupSignal(EFI_GUID *g) { toggled++; if (!dead_toggle) gctl = (gctl & ~0x3000u) | 0x1000; }
#include "M23Usb.c"
#include "/tmp/pwr5.h"
static int run(const char *n, int want, int p, int seen, int e, int mode, int gone) {
  memset(chg, 0, 256); memset(pd, 0, 256); chg[0x4e] = 0x57; chg[0x4f] = 0x14; chg[0x14] = mode; chg[0x23] = 0x01; chg[0x0d] = 8 | e;
  pd[0x28] = seen ? p : 0; plug = p; ext = e; absent = gone; gctl = 0x30C12004; dctl = 0x80F00000; soft = 0; toggled = 0; us = 0; writes = 0; st = 0; sl_sda = 1; ctl[0] = ctl[1] = 0x1084;
  printf("[%s]\n", n); M23UsbHostSetup();
  int on = (chg[0x14] & 15) == 7, ok = !on && (NOTES[1] >> 24) == want && !toggled && gctl == 0x30C12004 && ctl[0] == 0x1084 && ctl[1] == 0x1084 && chg[0x23] == 0x01;
  if ((gone && writes) || guard[0]) ok = 0;
  printf("  %s, zapisow %d, czas %ld ms\n", ok ? "OK" : "BLAD", writes, us / 1000); return !ok;
}
int main(void) {
  int r = 0;
  r += run("klawiatura wykryta od razu", 1, 0x22, 1, 0, 0x05, 0);
  r += run("klawiatura wykryta po wlaczeniu wykrywania", 1, 2, 0, 0, 0x05, 0);
  r += run("kabel do komputera", 0, 1, 1, 1, 0x05, 0);
  r += run("wtyczka zasilajaca bez napiecia", 0, 1, 1, 0, 0x05, 0);
  r += run("zasilany hub (napiecie juz jest)", 0, 2, 1, 1, 0x05, 0);
  r += run("nic nie podlaczone", 0, 0, 0, 0, 0x05, 0);
  r += run("5 V zostalo po poprzednim starcie, komputer", 0, 1, 1, 1, 0x07, 0);
  r += run("uklad nie odpowiada", 0, 2, 1, 0, 0x05, 1);
  guard[0] = 0xC35A96E1D20F7B84ULL ^ 0x100400; r += run("poprzednia proba zresetowala telefon", 0, 0, 1, 0, 0x05, 0);
  r += run("nastepny start po pominieciu", 1, 2, 1, 0, 0x05, 0);
  guard[0] = 0x4253555F33324D21ULL; r += run("zawieszenie po starszej wersji", 1, 2, 1, 0, 0x05, 0);
  uint32_t *q = NOTES; int ok = q[0] == 0x4D323355 && q[1] == 0x01050208 && q[2] == 2 && q[5] == 0x101; printf("  raport: %s\n", ok ? "OK" : "BLAD"); r += !ok;
  // PWR5 from DSDT.asl, translated by asl2c.py: keyboard / computer cable / external power / nothing / chip silent
  { static const struct { int p, e, gone, want; } T[] = {{2, 0, 0, 1}, {0x42, 0, 0, 1}, {1, 0, 0, 0}, {2, 1, 0, 0}, {0, 0, 0, 0}, {2, 0, 1, 0}};
    for (int k = 0; k < 6; k++) {
      memset(chg, 0, 256); memset(pd, 0, 256); chg[0x4e] = 0x57; chg[0x14] = 0x35; chg[0x23] = 0x11; chg[0x0d] = 8 | T[k].e; pd[0x28] = plug = T[k].p; ext = T[k].e; absent = T[k].gone;
      memset(sw, 0, 256); sw[5] = k & 1 ? 0x04 : 0x24; sw[6] = 0x40;
      writes = 0; st = 0; sl_sda = 1; ctl[0] = ctl[1] = 0x1084; upd(); us = 0;
      uint64_t c = PWR5(); int ok = T[k].want ? c == 1 && writes == 5 && sw[6] == 0xC9 && (sw[5] | 0x20) == 0x26 && sw[5] & 0x20 && MNEW == 0x2600C9 && chg[0x23] == 0x55 && chg[0x14] == 0x37 : c != 1 && !writes && sw[6] == 0x40;
      ok = ok && ctl[0] == 0x1084 && ctl[1] == 0x1084; printf("[ACPI 5 V %x/%d/%d] kod %lx, zapisow %d: %s\n", T[k].p, T[k].e, T[k].gone, c, writes, ok ? "OK" : "BLAD"); r += !ok;
    } }
  { // battery: normal, charging, large current unit, gauge not set up, gauge silent
    memset(chg, 0, 256); chg[0x4e] = 0x57; chg[0x0e] = 8; chg[0x13] = 0x12; chg[0x14] = 0x35; chg[0x15] = 0x44; chg[0x18] = 0x55; ext = 1; absent = 0; writes = 0; st = 0; sl_sda = 1; ctl[0] = ctl[1] = 0x1084; upd();
    sram[0] = 73 * 256 + 100; sram[3] = 12535; sram[5] = 0x8000 | 1022; fg[0x22] = 0;
    int ok = BATR() == 73 * 256 + 100 && BVLT == 3850 && BCUR == 500 && BNEG == 1 && CST1 == 9 && CST2 == 8 && CREG == 0x12354455;
    fg[0x22] = 0x400; sram[5] = 2044; sram[0] = 101 * 256; ok = ok && BATR() == 0x6400 && BCUR == 2500 && !BNEG;
    sram[0] = 0; ok = ok && BATR() == 0x6400; sram[3] = 7000; ok = ok && BATR() == 0 && BVLT == 3342; sram[3] = 12535; sram[0] = 50 * 256; ok = ok && BATR() == 50 * 256;
    nofg = 1; ok = ok && BATR() == 50 * 256 && BVLT == 3850; nofg = 0; absent = 1; ok = ok && BATR() == 50 * 256 && CST1 == 9; absent = 0; ext = 0; us = 0; BATR(); long ts = us; us = 0; BATS();
    ok = ok && !writes && CST1 == 8 && ctl[0] == 0x1084 && ctl[1] == 0x1084 && !I2CM_h; printf("[ACPI bateria] odczyt %ld us, sam stan %ld us: %s\n", ts, us, ok ? "OK" : "BLAD"); r += !ok; }
  { // PWOF and ROLE: off and on again; an accessory that was not there at the start
    memset(chg, 0, 256); memset(pd, 0, 256); memset(sw, 0, 256); chg[0x4e] = 0x57; chg[0x14] = 0x35; chg[0x23] = 0x11; pd[0x28] = plug = 2; ext = absent = 0; sw[6] = 0x40; BSAV = 0;
    writes = 0; st = 0; sl_sda = 1; ctl[0] = ctl[1] = 0x1084; upd();
    int ok = PWOF() == 0 && !writes && PWR5() == 1 && chg[0x14] == 0x37 && PWOF() == 1 && chg[0x14] == 0x35 && chg[0x23] == 0x11 && PWR5() == 1 && chg[0x14] == 0x37 && chg[0x23] == 0x55 && PWOF() == 1;
    printf("[ACPI 5 V wyl./wl.] %s\n", ok ? "OK" : "BLAD"); r += !ok;
    pd[0x28] = 0; plug = 2; writes = 0; ok = PWR5() == 4 && !writes && ROLE() == 0 && writes == 2 && pd[0x29] == 0x41 && ROLE() == 2 && writes == 2 && PWR5() == 1;
    pd[0x28] = 1; writes = 0; ok = ok && ROLE() == 1 && !writes; absent = 1; ok = ok && ROLE() == 0x100 && !writes && ctl[0] == 0x1084 && ctl[1] == 0x1084; absent = 0;
    printf("[ACPI wykrywanie od nowa] %s\n", ok ? "OK" : "BLAD"); r += !ok; }
  for (int k = 0; k < 3; k++) {              // normal / stuck until the controller is reset / PHY never locks
    memset(&H, 0, sizeof H); H.on = 1; H.stuck = k == 1; H.nophy = k == 2; H.gctl = 0x102000; H.q = 4; H.p2 = 0x2540; H.dctl = 0x80F00000; NHST = PHYR = 0;
    HOST(); int n = H.tries; HOST(); int want = k == 2 ? 3 : k + 1, ok = n == want && NHST == (k == 2 ? 6 : want) && !H.bad && !H.bcr && !H.phybcr && (H.gctl & 0x3800) == 0x1000 && (H.gctl >> 19) == 2 && (k == 2 || (HOK() && H.tries == n));
    printf("[ACPI host %d] prob %d, PLL %lx: %s\n", k, n, PHYR, ok ? "OK" : "BLAD"); r += !ok; H.on = 0; }
  puts(r ? "TEST_BLAD" : "TEST_OK"); return r;
}
