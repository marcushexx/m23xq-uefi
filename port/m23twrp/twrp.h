// "Restart to recovery" signal, the same two places Samsung's msm-poweroff.c writes: IMEM and the PM6350 power-on block.
#pragma once
typedef unsigned int u32;
typedef struct { u32 (*rd)(u32 a); void (*wr)(u32 a, u32 v); void (*us)(u32 n); } io_t;
enum { T_FAIL, T_APID, T_SUBTYPE, T_BEFORE, T_AFTER, T_IMEM, T_MAX };
int twrp_signal (const io_t *io, u32 *r);
