#pragma once
#include <sys/ioccom.h>
static inline int ioctl (int fd, unsigned long r, ...) { (void)fd; (void)r; return -1; }
