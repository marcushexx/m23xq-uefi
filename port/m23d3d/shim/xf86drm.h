// Stand-in for libdrm on Windows: the calls Mesa's freedreno makes, answered by m23drm.c on top of the M23 WDDM driver.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <sys/types.h>
#include "drm-uapi/drm.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct _drmVersion { int version_major, version_minor, version_patchlevel; char *name; } drmVersion, *drmVersionPtr;
#define DRM_NODE_RENDER 2
#define DRM_CLOEXEC 0
#ifndef DRM_RDWR
#define DRM_RDWR 0
#endif
drmVersionPtr drmGetVersion (int fd);
void drmFreeVersion (drmVersionPtr v);
int drmIoctl (int fd, unsigned long request, void *arg);
int drmCommandWriteRead (int fd, unsigned long index, void *data, unsigned long size);
int drmCommandWrite (int fd, unsigned long index, void *data, unsigned long size);
int drmGetCap (int fd, uint64_t cap, uint64_t *value);
int drmOpenWithType (const char *name, const char *busid, int type);
// sharing between processes and sync objects do not exist here: every call reports failure
int drmPrimeFDToHandle (int fd, int prime, uint32_t *handle);
int drmPrimeHandleToFD (int fd, uint32_t handle, uint32_t flags, int *prime);
int drmSyncobjDestroy (int fd, uint32_t handle);
int drmSyncobjFDToHandle (int fd, int obj, uint32_t *handle);
int drmSyncobjExportSyncFile (int fd, uint32_t handle, int *sync);
int drmSyncobjImportSyncFile (int fd, uint32_t handle, int sync);
int drmSyncobjReset (int fd, const uint32_t *handles, uint32_t n);
#ifdef __cplusplus
}
#endif
