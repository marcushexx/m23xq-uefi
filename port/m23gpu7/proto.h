// Shared by the driver and programs. \\.\M23GPU, administrators only, one program at a time.
// ReadFile/WriteFile with an offset reach the program's part of the GPU window (offsets M23_USER..M23_END, multiples of 4).
#pragma once
typedef unsigned int u32;
#define M23_IOVA 0x60000000u
#define M23_USER 0x30000u
#define M23_END  0x200000u
#define M23_SUBMIT 0x0022E000u          // CTL_CODE (FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_READ_ACCESS | FILE_WRITE_ACCESS)
typedef struct { unsigned offset, words; } m23_submit_t;              // commands inside the program's part
typedef struct { unsigned ok, us, number, state; } m23_done_t;        // finished?, time, running number, GPU state when it hung
