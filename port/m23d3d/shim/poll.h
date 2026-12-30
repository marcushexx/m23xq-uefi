#pragma once
#define POLLIN 1
#define POLLERR 8
#define POLLNVAL 32
struct pollfd { int fd; short events, revents; };
static inline int poll (struct pollfd *p, unsigned n, int t) { (void)p; (void)n; (void)t; return -1; }
