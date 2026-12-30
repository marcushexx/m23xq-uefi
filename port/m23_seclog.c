// SPDX-License-Identifier: GPL-2.0
/*
 * Debug console that writes into Samsung's sec_log ring buffer, which survives a warm reset;
 * TWRP shows it in /proc/last_kmsg. Enable with "m23_seclog" on the kernel command line.
 * The region must be reserved with no-map (sec-debug@b1000000 in the M23 device tree).
 */
#include <linux/cacheflush.h>
#include <linux/console.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/of.h>

#define SECLOG_BASE	0xb1200000UL
#define SECLOG_SIZE	0x200000UL
#define SECLOG_MAGIC	0x4d474f4cU
#define SECLOG_HDR	16U
#define SECLOG_DATA	((u32)(SECLOG_SIZE - SECLOG_HDR))

static void *seclog_map;	/* whole buffer, once memremap() works */
static bool seclog_on;

/* Before that: map one page at a time and push it out of the cache. */
static void __ref seclog_early_copy(u32 off, void *buf, u32 len, bool write)
{
	u32 in = off & ~PAGE_MASK;
	u8 *p = early_memremap(SECLOG_BASE + (off & PAGE_MASK), PAGE_SIZE);

	if (!p)
		return;
	if (write)
		memcpy(p + in, buf, len);
	else
		memcpy(buf, p + in, len);
	dcache_clean_inval_poc((unsigned long)p + in, (unsigned long)p + in + len);
	early_memunmap(p, PAGE_SIZE);
}

static void seclog_copy(u32 off, void *buf, u32 len, bool write)
{
	if (!seclog_map)
		seclog_early_copy(off, buf, len, write);
	else if (write)
		memcpy(seclog_map + off, buf, len);
	else
		memcpy(buf, seclog_map + off, len);
}

static void seclog_write(struct console *con, const char *s, unsigned int n)
{
	u32 hdr[3];	/* boot count, magic, running index */

	seclog_copy(0, hdr, sizeof(hdr), false);
	if (hdr[1] != SECLOG_MAGIC)
		return;
	while (n) {
		u32 off = SECLOG_HDR + hdr[2] % SECLOG_DATA;
		u32 len = min3(n, (u32)(PAGE_SIZE - (off & ~PAGE_MASK)), (u32)SECLOG_SIZE - off);

		seclog_copy(off, (void *)s, len, true);
		s += len;
		n -= len;
		hdr[2] += len;
	}
	wmb();	/* text before index */
	seclog_copy(8, &hdr[2], sizeof(hdr[2]), true);
	wmb();
}

static struct console seclog_console = {
	.name	= "seclog",
	.write	= seclog_write,
	.flags	= CON_PRINTBUFFER | CON_ENABLED | CON_ANYTIME,
	.index	= -1,
};

static int __init seclog_setup(char *str)
{
	if (!seclog_on) {
		seclog_on = true;
		register_console(&seclog_console);
	}
	return 0;
}
early_param("m23_seclog", seclog_setup);

static int __init seclog_remap(void)
{
	if (seclog_on && of_machine_is_compatible("samsung,m23xq")) {
		console_lock();
		seclog_map = memremap(SECLOG_BASE, SECLOG_SIZE, MEMREMAP_WC);
		console_unlock();
		pr_info("m23_seclog: %s\n", seclog_map ? "mapped" : "memremap failed");
		if (!seclog_map)
			unregister_console(&seclog_console);
	}
	return 0;
}
early_initcall(seclog_remap);
