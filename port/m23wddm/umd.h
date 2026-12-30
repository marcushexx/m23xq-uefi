// Shared with programs that talk to the driver through D3DKMT*
#pragma once
#define M23_MAGIC 0x4732334Du    // "M23G"
typedef struct { unsigned magic, version, live, done, vid, at; } m23_info_t;    // KMTQAITYPE_UMDRIVERPRIVATE
typedef struct { unsigned magic, size; } m23_alloc_t;                  // private data of an allocation
#define M23_HEAP_VA 0x70000000u         // the GPU sees the program's allocation here while its command list runs
#define M23_LIST 0x4C32334Du            // "M23L": a command buffer that is a list of commands inside one allocation, which must be 2 MB or bigger
#define M23_LIST_MAX 256
typedef struct { unsigned magic, at, size, n; struct { unsigned offset, words; } ib[1]; } m23_list_t;   // at: 0, with a patch location of its own (offset 4, allocation offset 0)
