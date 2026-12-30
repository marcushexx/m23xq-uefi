#pragma once
#define M23BL_GET CTL_CODE (FILE_DEVICE_UNKNOWN, 0x900, METHOD_BUFFERED, FILE_ANY_ACCESS)       // out: percent
#define M23BL_SET CTL_CODE (FILE_DEVICE_UNKNOWN, 0x901, METHOD_BUFFERED, FILE_ANY_ACCESS)       // in: percent 1-100, keep it after a restart (0/1)
