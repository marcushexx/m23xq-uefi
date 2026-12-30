// The permanent driver: starts the GPU as test 4 did and keeps it on for programs. Test 4: as test 3, then TrustZone checks the phone's own signed a615_zap file, the GPU leaves protected mode and writes to RAM.
// Boots the GPU's power controller (GMU) with the phone's own firmware and switches on the drawing half (GX) of the Adreno 619.
#pragma once
typedef unsigned int u32; typedef unsigned long long u64;
#define WIN_PAGES 512      // the whole second-level table: 48 pages for us, the rest (from 0x30000) for programs
#define META_PAGE (3 + WIN_PAGES)
#define ZAP_PA   0x8B715400u     // gpu_region in the phone's device tree, inside "PIL Reserved" of our UEFI memory map
#define ZAP_ROOM 0x2000u
#define VID_TABS  64           // second-level tables for the big memory Windows hands out: 2 MB each, 128 MB
#define VID_PAGE  (META_PAGE + 2)
#define VID_VA    0x64000000u  // where the GPU sees that memory
#define HEAP_VA   0x70000000u  // the memory of the program whose commands run, always here, wherever Windows has put it
#define BUF_PAGES (VID_PAGE + VID_TABS)       // 3 table pages, then the window at 0x60000000: 16 GMU, 20 SQE firmware, 8 ring, 1 written by the GPU; then 2 pages for the signature data (not visible to the GPU)
typedef struct {
    u32 (*rd)(u32 a); void (*wr)(u32 a, u32 v); void (*us)(u32 n); void (*nap)(void);   // nap: about 1 ms, others may run
   
    int (*late)(int begin);           // begin: start the clock; afterwards: has the time for one submission run out?
    void (*step)(int n);              // called before each step: writes it to disk, so a hang shows where
    const u32 *fw; u32 fw_size;       // a619_gmu.bin
    const u32 *sqe; u32 sqe_size;     // a630_sqe.fw as in the file (first word is skipped)
    volatile u32 *buf; u64 buf_pa;    // BUF_PAGES zeroed, uncached, physically contiguous pages
    u64 (*smc)(u32 fn, u64 info, u64 a, u64 b, u64 c, u64 *r1);        // returns x0, r1 = x1
    const u32 *mdt; u32 mdt_size; const u32 *b02; u32 b02_size;        // a615_zap.mdt / .b02
    volatile u32 *zap;                // ZAP_PA, ZAP_ROOM bytes
    const u64 *vid; u32 vid_pages;    // page numbers of the big memory (any order), at most VID_TABS * 512
    void (*lvl)(u32 mhz);             // called before a speed is tried for the first time
} gx_t;
enum { X_FAIL, X_CX, X_GMUCLK, X_GFXLVL, X_VOTES, X_SMMU1, X_FWVER, X_INIT, X_OOB, X_PWR, X_GXPWR, X_RBBM, X_SCR0, X_SCR1, X_FSR, X_SLUMBER, X_RSC, X_LEFT, X_SQEVER, X_GPUOOB, X_RPTR, X_CPSCR0, X_CPSCR1, X_CYCLES, X_IRQ, X_CPINT, X_FAR, X_HALT, X_HFI, X_DCVS, X_GMUIRQ, X_IDLE, X_SCM, X_PASOK, X_PINIT, X_PMEM, X_PAUTH, X_SEC, X_MEM0, X_MEM1, X_MEM2, X_PMEM1, X_ZAPAT, X_FILL, X_TRI, X_TRIPX, X_BADPX, X_PIX0, X_PIX1, X_PIX2, X_BUSY, X_CPST, X_TOP, X_CUR, X_KHZ2, X_KHZ3, X_KHZ4, X_MAX };
int gx_start (const gx_t *g, u32 *r);                                 // 0 = on; otherwise it has already switched everything off again
int gx_submit (const gx_t *g, u32 *r, u32 offset, u32 words);         // runs a program's commands and waits: 1 done, 0 refused, -1 the GPU hung
// the same for commands that lie in a program's own memory: at = where that memory is now (VID_VA + n * 2 MB), l = n pairs { offset, words }
#define LIST_MAX 256
int gx_submit_list (const gx_t *g, u32 *r, u32 at, u32 size, const u32 *l, u32 n);
void gx_stop (const gx_t *g, u32 *r);
// Speeds 1..r[X_TOP] = 253, 355, 430, 565 MHz, each with the voltage from the phone's own table. Only between submissions. 1 done, 0 refused, -1 the GPU's controller hung
#define LEVELS 4
int gx_level (const gx_t *g, u32 *r, u32 k);
u32 gx_cap (int t, u32 cap, u32 top);          // the highest speed allowed at t (0.1 C; 10000 = sensors silent), given the one allowed so far
