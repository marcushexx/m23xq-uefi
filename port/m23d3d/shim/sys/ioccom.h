#pragma once
#define _IOC(d,t,n,s) (((unsigned)(d) << 30) | ((unsigned)(s) << 16) | ((t) << 8) | (n))
#define _IO(t,n) _IOC (0, t, n, 0)
#define _IOW(t,n,s) _IOC (1, t, n, sizeof (s))
#define _IOR(t,n,s) _IOC (2, t, n, sizeof (s))
#define _IOWR(t,n,s) _IOC (3, t, n, sizeof (s))
#define _IOC_NR(r) ((r) & 0xFF)
