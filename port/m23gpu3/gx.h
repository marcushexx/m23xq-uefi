// Test 3: as test 2, then the command processor (SQE) runs its first two commands. No memory writes by the GPU, no TrustZone calls.
// Boots the GPU's power controller (GMU) with the phone's own firmware and switches on the drawing half (GX) of the Adreno 619.
#pragma once
typedef unsigned int u32; typedef unsigned long long u64;
#define BUF_PAGES 48       // 3 table pages, then the window at 0x60000000: 16 GMU, 20 SQE firmware, 8 ring, 1 spare
typedef struct {
    u32 (*rd)(u32 a); void (*wr)(u32 a, u32 v); void (*us)(u32 n);
    void (*step)(int n);              // called before each step: writes it to disk, so a hang shows where
    const u32 *fw; u32 fw_size;       // a619_gmu.bin
    const u32 *sqe; u32 sqe_size;     // a630_sqe.fw as in the file (first word is skipped)
    volatile u32 *buf; u64 buf_pa;    // BUF_PAGES zeroed, uncached, physically contiguous pages
} gx_t;
enum { X_FAIL, X_CX, X_GMUCLK, X_GFXLVL, X_VOTES, X_SMMU1, X_FWVER, X_INIT, X_OOB, X_PWR, X_GXPWR, X_RBBM, X_SCR0, X_SCR1, X_FSR, X_SLUMBER, X_RSC, X_LEFT, X_SQEVER, X_GPUOOB, X_RPTR, X_CPSCR0, X_CPSCR1, X_CYCLES, X_IRQ, X_CPINT, X_FAR, X_HALT, X_HFI, X_DCVS, X_GMUIRQ, X_IDLE, X_MAX };
int gx_run (const gx_t *g, u32 *r);
