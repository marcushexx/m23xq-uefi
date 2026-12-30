#pragma once
#include <stddef.h>
#include <stdint.h>
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_SHARED 1
#define MAP_FAILED ((void *)-1)
#ifdef __cplusplus
extern "C" {
#endif
void *m23_mmap (void *a, size_t n, int prot, int flags, int fd, int64_t offset);
int m23_munmap (void *a, size_t n);
#ifdef __cplusplus
}
#endif
#define mmap m23_mmap
#define munmap m23_munmap
