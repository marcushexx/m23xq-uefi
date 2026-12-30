#pragma once
// only the GPU command dumps of freedreno_rd_output.c use it, and they stay off
typedef void *gzFile;
static inline gzFile gzopen (const char *n, const char *m) { (void)n; (void)m; return 0; }
static inline int gzwrite (gzFile f, const void *b, unsigned n) { (void)f; (void)b; (void)n; return 0; }
static inline int gzflush (gzFile f, int x) { (void)f; (void)x; return 0; }
static inline int gzclose (gzFile f) { (void)f; return 0; }
static inline const char *gzerror (gzFile f, int *e) { (void)f; *e = 0; return ""; }
#define Z_FINISH 4
