#pragma once
struct sysinfo { unsigned long long totalram; unsigned mem_unit; };
static inline int sysinfo (struct sysinfo *s) { s->totalram = 128ull << 20; s->mem_unit = 1; return 0; }   // what the card has, not the phone
