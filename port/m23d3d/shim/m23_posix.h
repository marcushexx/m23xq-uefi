#pragma once
// POSIX calls that Windows lacks; freedreno uses these only for debug dumps
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
static inline FILE *open_memstream (char **data, size_t *size) { *data = (char *)calloc (1, 1); *size = 0; return fopen ("NUL", "w+"); }
static inline ssize_t getline (char **l, size_t *n, FILE *f) { (void)l; (void)n; (void)f; return -1; }
