// CPU speed of the SM7225 through its OSM hardware: software writes the number of a table row, the hardware sets clock and voltage (same as Linux qcom-cpufreq-hw).
#pragma once
typedef unsigned int u32;
#define ROWS 40
typedef struct { u32 base; int n, first, top, cur, idle; u32 khz[ROWS], mv[ROWS]; } dom_t;      // n rows; first = row found at start; top = highest row proven here
typedef struct { u32 (*rd) (u32); void (*wr) (u32, u32); u32 (*measure) (int d); void (*wait) (void); void (*say) (const char *, int d, u32); dom_t d[2]; int hot; } cpu_t;
enum { E_OK, E_OFF, E_TABLE, E_TEMP, E_FAST };
int  cpu_read (cpu_t *c);                       // reads only
int  cpu_temp (cpu_t *c);                       // hottest CPU sensor in 0.1 C, or 10000 when the sensors cannot be trusted
int  cpu_raise (cpu_t *c);                      // one row at a time, measured after each
void cpu_tick (cpu_t *c, const u32 busy[2]);    // busy = percent of the busiest core in each cluster
void cpu_restore (cpu_t *c);
