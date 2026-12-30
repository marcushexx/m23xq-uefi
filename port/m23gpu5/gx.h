// Tests 5 and 6: as test 4, then the GPU fills a 256x256 picture and draws a triangle on it. Test 4: as test 3, then TrustZone checks the phone's own signed a615_zap file, the GPU leaves protected mode and writes to RAM.
// Boots the GPU's power controller (GMU) with the phone's own firmware and switches on the drawing half (GX) of the Adreno 619.
#pragma once
typedef unsigned int u32; typedef unsigned long long u64;
#define WIN_PAGES 110      // ... 45: shaders and vertices, 46-109: the picture
#define IMG_WORD (1024 * (3 + 46))
#define META_PAGE (3 + WIN_PAGES)
#define ZAP_PA   0x8B715400u     // gpu_region in the phone's device tree, inside "PIL Reserved" of our UEFI memory map
#define ZAP_ROOM 0x2000u
#define BUF_PAGES (META_PAGE + 2)       // 3 table pages, then the window at 0x60000000: 16 GMU, 20 SQE firmware, 8 ring, 1 written by the GPU; then 2 pages for the signature data (not visible to the GPU)
typedef struct {
    u32 (*rd)(u32 a); void (*wr)(u32 a, u32 v); void (*us)(u32 n);
    void (*step)(int n);              // called before each step: writes it to disk, so a hang shows where
    const u32 *fw; u32 fw_size;       // a619_gmu.bin
    const u32 *sqe; u32 sqe_size;     // a630_sqe.fw as in the file (first word is skipped)
    volatile u32 *buf; u64 buf_pa;    // BUF_PAGES zeroed, uncached, physically contiguous pages
    u64 (*smc)(u32 fn, u64 info, u64 a, u64 b, u64 c, u64 *r1);        // returns x0, r1 = x1
    const u32 *mdt; u32 mdt_size; const u32 *b02; u32 b02_size;        // a615_zap.mdt / .b02
    volatile u32 *zap;                // ZAP_PA, ZAP_ROOM bytes
} gx_t;
enum { X_FAIL, X_CX, X_GMUCLK, X_GFXLVL, X_VOTES, X_SMMU1, X_FWVER, X_INIT, X_OOB, X_PWR, X_GXPWR, X_RBBM, X_SCR0, X_SCR1, X_FSR, X_SLUMBER, X_RSC, X_LEFT, X_SQEVER, X_GPUOOB, X_RPTR, X_CPSCR0, X_CPSCR1, X_CYCLES, X_IRQ, X_CPINT, X_FAR, X_HALT, X_HFI, X_DCVS, X_GMUIRQ, X_IDLE, X_SCM, X_PASOK, X_PINIT, X_PMEM, X_PAUTH, X_SEC, X_MEM0, X_MEM1, X_MEM2, X_PMEM1, X_ZAPAT, X_FILL, X_TRI, X_TRIPX, X_BADPX, X_PIX0, X_PIX1, X_PIX2, X_BUSY, X_CPST, X_MAX };
int gx_run (const gx_t *g, u32 *r);
