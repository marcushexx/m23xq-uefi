// Diagnostic code run by winload right before it enters ntoskrnl (22621.1 WinPE and 22621.2861 = 23H2). x0 = loader block, x1 = kernel entry.
// PRE: replaces the body of KeBugCheck2 with a trap that stores the bugcheck in ramoops and resets the phone. Nothing else in the
// kernel is touched (v10-v13 also traced functions, but their stubs overwrote driver verifier code that the kernel does call).
// POST: cache maintenance after all patches.
    .equ BUGCHECK2, 0x252850      // KeBugCheck2 in 22621.1
    .equ BUGCHECK2_B, 0x272000    // ... and in 22621.2861. Both images have the same size: told apart by the code found there.
    .equ IMAGESIZE, 0x103d000
    .equ REC_PA, 0xB1B80000       // stage record
    .equ TT_PA,  0xB1B8E000       // two spare translation tables: identity map used by the trap
    .equ BUG_PA, 0xB1B90000       // bugcheck record, three copies 0x400 apart
    .equ DEV_PA, 0xB1BA0000       // 22621.2861 only, three copies 0x2000 apart: 96 device records of 64 bytes, then at 0x1800 the name
                                  // the boot partition is looked up by, at 0x1840 where it leads (2 x 3 links), at 0x1a00 the loader's disks
    .equ ARCLIST, 0xd42680        // list of the loader's disks in 22621.2861
    .equ ZWOPENLINK, 0x201010
    .equ ZWQUERYLINK, 0x201240
    .equ ROOTNODE, 0xd121e0       // IopRootDeviceNode in 22621.2861
    .macro mv32 r, v
    movz \r, #((\v) & 0xffff)
    movk \r, #((\v) >> 16), lsl #16
    .endm
    .macro idmap
    msr  daifset, #15
    mv32 x16, TT_PA
    dsb  sy
    msr  ttbr0_el1, x16
    mrs  x17, tcr_el1
    bic  x17, x17, #0x80          // EPD0: allow TTBR0 walks
    msr  tcr_el1, x17
    isb
    tlbi vmalle1
    dsb  sy
    isb
    .endm
pre:
    ldr  x8, [x0, #16]            // first loaded module = ntoskrnl
    ldr  x2, [x8, #48]
    ldr  w8, [x8, #64]
    adr  x3, pre                  // the MMU may only go off if this code is identity mapped
    at   s1e1r, x3
    isb
    mrs  x9, par_el1
    eor  x9, x9, x3
    tbnz x9, #0, 9f
    ubfx x9, x9, #12, #36
    cbnz x9, 9f
    mrs  x7, daif
    msr  daifset, #15
    mov  x4, #32
1:  dc   civac, x3
    add  x3, x3, #64
    subs x4, x4, #1
    b.ne 1b
    dsb  sy
    mrs  x13, sctlr_el1
    bic  x9, x13, #1
    bic  x9, x9, #4
    msr  sctlr_el1, x9
    isb
    mv32 x4, REC_PA
    mov  x5, #2                   // stage 2: shell code runs, trap about to be installed
    str  x5, [x4, #0x10]
    stp  x2, x8, [x4, #0x48]
    str  x1, [x4, #0x60]
    mv32 x4, TT_PA                // L0[0] -> L1; L1[0..7] = 1 GB blocks, normal memory, not executable
    add  x5, x4, #0x1000
    orr  x6, x5, #3
    str  x6, [x4]
    mov  x6, #0x701
    movk x6, #0x0060, lsl #48
    mov  x9, #8
    mov  x10, #0x40000000
2:  str  x6, [x5], #8
    add  x6, x6, x10
    subs x9, x9, #1
    b.ne 2b
    dsb  sy
    msr  sctlr_el1, x13
    isb
    msr  daif, x7
9:  mv32 w6, IMAGESIZE
    cmp  w8, w6
    b.ne pre_end
    mv32 w3, 0xd503237f           // KeBugCheck2 starts with "pacibsp" and has "sub sp, sp, #0x590" at +0x18
    mv32 w4, 0xd11643ff
    mv32 x6, BUGCHECK2
    add  x5, x2, x6
    ldr  w7, [x5]
    ldr  w9, [x5, #0x18]
    cmp  w7, w3
    ccmp w9, w4, #0, eq
    b.eq 3f
    mv32 x6, BUGCHECK2_B
    add  x5, x2, x6
    ldr  w7, [x5]
    ldr  w9, [x5, #0x18]
    cmp  w7, w3
    ccmp w9, w4, #0, eq
    b.ne pre_end                  // unknown kernel: leave it alone
3:  mov  x2, x5
    adr  x3, trap
    mov  x6, #(trap_end - trap)
1:  ldr  w7, [x3], #4
    str  w7, [x2], #4
    subs x6, x6, #4
    b.ne 1b
    b    pre_end
trap:
    idmap
    mv32 x16, BUG_PA
    ldr  x17, [x16, #0x3f8]       // second bugcheck, caused by the look-ups below: the record is already saved
    cbnz x17, 8f
    mov  x17, sp
    stp  x0, x1, [x16, #0x10]
    stp  x2, x3, [x16, #0x20]
    stp  x4, x30, [x16, #0x30]
    mrs  x0, elr_el1
    mrs  x1, esr_el1
    stp  x0, x1, [x16, #0x40]
    mrs  x0, far_el1
    adr  x1, trap                 // minus BUGCHECK2(_B) = kernel base
    stp  x0, x1, [x16, #0x50]
    add  x2, x16, #0x60
    mov  x3, #32
2:  ldp  x0, x1, [x17], #16       // 64 stack words
    stp  x0, x1, [x2], #16
    subs x3, x3, #1
    b.ne 2b
    movz x0, #0x324d              // "M23BUGCK"
    movk x0, #0x4233, lsl #16
    movk x0, #0x4755, lsl #32
    movk x0, #0x4b43, lsl #48
    mvn  x1, x0
    stp  x0, x1, [x16]
    str  x0, [x16, #0x3f8]
    mov  x3, #64                  // copies 2 and 3
    mov  x2, x16
    add  x4, x16, #0x400
    add  x5, x16, #0x800
3:  ldp  x0, x1, [x2], #16
    stp  x0, x1, [x4], #16
    stp  x0, x1, [x5], #16
    subs x3, x3, #1
    b.ne 3b
    mov  x3, #48
4:  dc   civac, x16
    add  x16, x16, #64
    subs x3, x3, #1
    b.ne 4b
    dsb  sy
    // Device tree walk: name (26 chars), service (10 chars), state, then node+0x188..0x19f (status, flags, user flags, problem, problem status)
    adr  x15, trap
    tst  x15, #0xfff
    b.ne 8f                       // other kernel: offsets unknown
    mv32 x0, (ROOTNODE - BUGCHECK2_B)
    ldr  x9, [x15, x0]
    mv32 x14, DEV_PA
    mov  x16, x14
    mov  w13, #96
walk:
    at   s1e1r, x9
    isb
    mrs  x0, par_el1
    tbnz x0, #0, 7f
    ldr  x10, [x9, #0x30]
    ldrh w11, [x9, #0x28]
    mov  w12, #26
    bl   str8
    ldr  x10, [x9, #0x40]
    ldrh w11, [x9, #0x38]
    mov  w12, #10
    bl   str8
    ldr  w0, [x9, #0x12c]
    str  w0, [x14], #4
    ldp  x0, x1, [x9, #0x188]
    ldr  x2, [x9, #0x198]
    stp  x0, x1, [x14], #16
    str  x2, [x14], #8
    subs w13, w13, #1
    b.eq 7f
    ldr  x0, [x9, #8]             // child, else sibling, else the parent's sibling
    cbnz x0, 6f
5:  ldr  x0, [x9]
    cbnz x0, 6f
    ldr  x9, [x9, #0x10]
    cbz  x9, 7f
    at   s1e1r, x9
    isb
    mrs  x0, par_el1
    tbz  x0, #0, 5b
    b    7f
6:  mov  x9, x0
    b    walk
str8:                             // UTF-16 [x10], w11 bytes -> w12 bytes at [x14], zero padded
    at   s1e1r, x10
    isb
    mrs  x0, par_el1
    tst  x0, #1
    csel w11, wzr, w11, ne
1:  mov  w0, #0
    cbz  w11, 2f
    ldrh w0, [x10], #2
    sub  w11, w11, #2
2:  strb w0, [x14], #1
    subs w12, w12, #1
    b.ne 1b
    ret
7:  mov  x20, x15                 // the loader's disks: 64 bytes from entry+0x10 and the name
    mv32 x0, (ARCLIST - BUGCHECK2_B)
    add  x9, x20, x0
    mov  x0, #0x1a00
    add  x14, x16, x0
    mov  w13, #12
    ldr  x10, [x9]
1:  cmp  x10, x9
    b.eq 5f
    at   s1e1r, x10
    isb
    mrs  x0, par_el1
    tbnz x0, #0, 5f
    add  x11, x10, #0x10
    mov  w12, #4
2:  ldp  x0, x1, [x11], #16
    stp  x0, x1, [x14], #16
    subs w12, w12, #1
    b.ne 2b
    ldr  x11, [x10, #0x18]
    mov  w12, #64
    at   s1e1r, x11
    isb
    mrs  x0, par_el1
    tbnz x0, #0, 4f
3:  ldrb w0, [x11], #1
    cbz  w0, 4f
    strb w0, [x14], #1
    subs w12, w12, #1
    b.ne 3b
4:  add  x14, x14, w12, uxtw
    ldr  x10, [x10]
    subs w13, w13, #1
    b.ne 1b
5:  bl   save
    mv32 x0, BUG_PA               // INACCESSIBLE_BOOT_DEVICE: P1 = name of the boot partition
    ldp  x0, x19, [x0, #0x10]
    cmp  x0, #0x7b
    b.ne 8f
    at   s1e1r, x19
    isb
    mrs  x0, par_el1
    tbnz x0, #0, 8f
    mov  x0, #0x1800
    add  x14, x16, x0
    ldrh w11, [x19]
    ldr  x10, [x19, #8]
    mov  w12, #64
    bl   str8
    mov  x21, x14
    bl   save
    sub  x25, x20, #(BUGCHECK2_B >> 12), lsl #12
    sub  sp, sp, #0x200           // 0 handle, 0x10 name, 0x20 target, 0x30 object attributes, 0x60 buffer
    mov  w23, #0                  // round 0: the partition, round 1: its disk (name without "partition(34)")
1:  ldp  x0, x1, [x19]
    cbz  w23, 2f
    sub  x0, x0, #26
2:  stp  x0, x1, [sp, #0x10]
    mov  w22, #3
3:  mov  x0, #0x30
    stp  x0, xzr, [sp, #0x30]
    add  x0, sp, #0x10
    mov  x1, #0x240
    stp  x0, x1, [sp, #0x40]
    stp  xzr, xzr, [sp, #0x50]
    str  xzr, [sp]
    mov  x0, sp
    mov  w1, #1
    add  x2, sp, #0x30
    mv32 x8, ZWOPENLINK
    add  x8, x25, x8
    blr  x8
    mov  w24, w0
    str  xzr, [sp, #0x20]
    tbnz w24, #31, 4f
    mov  x0, #0x01a00000
    add  x1, sp, #0x60
    stp  x0, x1, [sp, #0x20]
    ldr  x0, [sp]
    add  x1, sp, #0x20
    mov  x2, #0
    mv32 x8, ZWQUERYLINK
    add  x8, x25, x8
    blr  x8
    mov  w24, w0
4:  idmap                         // the kernel may have switched TTBR0
    ldrh w11, [sp, #0x20]
    add  x10, sp, #0x60
    mov  w12, #60
    mov  x14, x21
    bl   str8
    str  w24, [x14], #4
    mov  x21, x14
    ldp  x0, x1, [sp, #0x20]
    stp  x0, x1, [sp, #0x10]
    sub  w22, w22, #1
    tbnz w24, #31, 5f
    cbnz w22, 3b
5:  add  x21, x21, x22, lsl #6     // skip the unused links of this round
    add  w23, w23, #1
    cmp  w23, #2
    b.ne 1b
    bl   save
    b    8f
save:                             // copies 2 and 3, out of the cache
    mv32 x16, DEV_PA
    add  x4, x16, #2, lsl #12
    add  x5, x16, #4, lsl #12
    mov  x2, x16
    mov  x3, #512
1:  ldp  x0, x1, [x2], #16
    stp  x0, x1, [x4], #16
    stp  x0, x1, [x5], #16
    subs x3, x3, #1
    b.ne 1b
    mov  x3, #384
    mov  x2, x16
2:  dc   civac, x2
    add  x2, x2, #64
    subs x3, x3, #1
    b.ne 2b
    dsb  sy
    ret
8:  mv32 w0, 0x84000009           // PSCI SYSTEM_RESET
    smc  #0
9:  b    9b
trap_end:
pre_end:
post:
    ldr  x8, [x0, #16]
    ldr  x2, [x8, #48]
    ldr  w5, [x8, #64]
    mv32 w6, IMAGESIZE
    cmp  w5, w6
    b.ne 6f
    mv32 x5, BUGCHECK2_B          // code sections: 0x200000 - 0xa8c000, in 22621.2861 0xacd000
    ldr  w7, [x2, x5]
    mv32 w6, 0xd5034fdf           // first instruction of the trap
    mv32 x5, 0xa8c000
    mv32 x8, 0xacd000
    cmp  w7, w6
    csel x5, x8, x5, eq
    add  x5, x2, x5
    add  x2, x2, #0x200, lsl #12
5:  dc   cvau, x2
    add  x2, x2, #64
    cmp  x2, x5
    b.lo 5b
6:  dsb  ish
    ic   ialluis
    dsb  ish
    isb
post_end:
