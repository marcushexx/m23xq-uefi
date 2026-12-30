/* SPDX-License-Identifier: GPL-2.0-only */
#include "nvt.h"
#define ENG_RST 0x7fff80
#define CHIP_ID 0x3f004
#define SWRST 0x3f0fe
#define G_ILM_CRC 0x3f100
#define G_DLM_CRC 0x3f104
#define BOOT_RDY 0x3f10d
#define ILM_LEN 0x3f118
#define ILM_DES 0x3f128
#define DLM_DES 0x3f12c
#define DLM_LEN 0x3f130
#define CRC_FLAG 0x3f133
#define CRC_EN 0x3f30e
#define SPI_RD_FAST 0x3f310
#define EVENT_BUF 0x22d00

/* mode 0, most significant bit first */
static u8 xfer(struct nvt *n, u8 out)
{
	u8 in = 0;
	int i, b;

	for (i = 7; i >= 0; i--) {
		b = out >> i & 1;
		if (b != n->mosi) {
			n->set(n->ctx, PIN_MOSI, b);
			n->mosi = b;
		}
		n->set(n->ctx, PIN_CLK, 1);
		in = (u8)(in << 1 | n->get(n->ctx));
		n->set(n->ctx, PIN_CLK, 0);
	}
	return in;
}

/* write only: skips reading MISO */
static void put(struct nvt *n, u8 out)
{
	int i, b;

	for (i = 7; i >= 0; i--) {
		b = out >> i & 1;
		if (b != n->mosi) {
			n->set(n->ctx, PIN_MOSI, b);
			n->mosi = b;
		}
		n->set(n->ctx, PIN_CLK, 1);
		n->set(n->ctx, PIN_CLK, 0);
	}
}

static void cs(struct nvt *n, int on) { n->set(n->ctx, PIN_CS, !on); }

static void page(struct nvt *n, u32 addr)
{
	cs(n, 1); put(n, 0xff); put(n, (u8)(addr >> 15)); put(n, (u8)(addr >> 7)); cs(n, 0);
}

static void wr(struct nvt *n, u32 addr, const u8 *d, u32 len)
{
	page(n, addr);
	cs(n, 1); put(n, (u8)((addr & 0x7f) | 0x80));
	while (len--) put(n, *d++);
	cs(n, 0);
}

static void wr8(struct nvt *n, u32 addr, u8 v) { wr(n, addr, &v, 1); }

static void rd_cur(struct nvt *n, u8 off, u32 len)
{
	u32 i;

	cs(n, 1); put(n, off & 0x7f); put(n, 0);
	for (i = 0; i < len; i++) n->rx[i] = xfer(n, 0);
	cs(n, 0);
}

static void rd(struct nvt *n, u32 addr, u32 len) { page(n, addr); rd_cur(n, (u8)(addr & 0x7f), len); }

static u32 le(const u8 *p) { return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }

static void boot_reset(struct nvt *n) { wr8(n, SWRST, 0x69); n->ms(n->ctx, 50); wr8(n, SPI_RD_FAST, 0); }

static int section(struct nvt *n, u32 bin, u32 sram, u32 size)
{
	if (!size) return 0;
	size++;			/* the header stores length - 1 */
	if (!size || bin > n->fw_size || size > n->fw_size - bin) return -20;
	while (size) {
		u32 k = size < 1024 ? size : 1024;

		if (n->stop(n->ctx)) return -21;
		wr(n, sram, n->fw + bin, k);
		sram += k; bin += k; size -= k;
	}
	return 0;
}

static void set_crc(struct nvt *n, u32 des, u32 sram, u32 len_reg, u32 len, u32 crc_reg, const u8 *crc)
{
	u8 b[3];

	b[0] = (u8)sram; b[1] = (u8)(sram >> 8); b[2] = (u8)(sram >> 16); wr(n, des, b, 3);
	len &= 0x1ffff;
	b[0] = (u8)len; b[1] = (u8)(len >> 8); b[2] = (u8)(len >> 16); wr(n, len_reg, b, 3);
	wr(n, crc_reg, crc, 4);
}

static int load(struct nvt *n)
{
	const u8 *d = n->fw;
	u32 end, dlm, pos, i, ovl;
	int r;

	if (n->fw_size < 0x100) return -10;
	end = le(d); dlm = le(d + 12); ovl = (d[0x28] & 0x10) ? d[0x28] & 0x0f : 0;
	if (end < 0x30 || end > n->fw_size - 16 || dlm > n->fw_size - 256) return -11;
	boot_reset(n);
	for (i = 0; i < 2; i++)
		if ((r = section(n, le(d + i * 12), le(d + i * 12 + 4), le(d + i * 12 + 8)))) return r;
	for (pos = 0x30; pos < end; pos += 16)
		if ((r = section(n, le(d + pos + 8), le(d + pos), le(d + pos + 4)))) return r;
	for (i = 0, pos = dlm; i < ovl; i++, pos += 16)
		if ((r = section(n, le(d + pos + 8), le(d + pos), le(d + pos + 4)))) return r;
	set_crc(n, ILM_DES, le(d + 4), ILM_LEN, le(d + 8), G_ILM_CRC, d + 0x18);
	set_crc(n, DLM_DES, le(d + 16), DLM_LEN, le(d + 20), G_DLM_CRC, d + 0x1c);
	rd(n, CRC_EN, 1);
	wr8(n, CRC_EN, n->rx[0] | 0x80);
	wr8(n, EVENT_BUF | 0x60, 0);
	wr8(n, EVENT_BUF | 0x50, 0xae);
	wr8(n, BOOT_RDY, 1);
	n->ms(n->ctx, 6);
	/* Leaves the page on the event buffer, where nvt_points reads */
	for (i = 0; i < 30; i++) {
		if (n->stop(n->ctx)) return -21;
		rd(n, EVENT_BUF | 0x60, 5);
		n->state = n->rx[0];
		if (n->state >= 0xa0 && n->state <= 0xaf) return 0;
		n->ms(n->ctx, 10);
	}
	rd(n, CRC_FLAG, 1);
	n->crc = n->rx[0];
	return -12;
}

int nvt_start(struct nvt *n)
{
	int i, r = -1;

	for (i = 0; i < 3 && r && r != -21; i++) r = load(n);
	return r;
}

int nvt_probe(struct nvt *n)
{
	int i, k;

	n->mosi = 0;
	n->set(n->ctx, PIN_CS, 1); n->set(n->ctx, PIN_CLK, 0); n->set(n->ctx, PIN_MOSI, 0);
	wr8(n, ENG_RST, 0x5a);
	n->ms(n->ctx, 11);
	for (i = 0; i < 5; i++) {
		if (n->stop(n->ctx)) return -21;
		boot_reset(n);
		rd(n, CHIP_ID, 6);
		for (k = 0; k < 6; k++) n->id[k] = n->rx[k];
		if (n->id[0] == 0x0c && n->id[3] == 0x72 && n->id[4] == 0x66 && n->id[5] == 0x03) return 0;
		n->ms(n->ctx, 10);
	}
	return -2;
}

static int all(const u8 *d, u8 a, u8 b)
{
	int i;

	for (i = 0; i < 6; i++) if (d[i] != a && d[i] != b) return 0;
	return 1;
}

int nvt_points(struct nvt *n, struct nvt_finger f[10])
{
	const u8 *d = n->rx;
	u8 sum = 0;
	int i, k, c = 0;

	rd_cur(n, 0, NVT_POINT_LEN);
	if (all(d, 0xfd, 0xfe)) return -2;
	if (all(d, 0x77, 0x77)) return -1;
	for (i = 0; i < NVT_POINT_LEN; i++) sum += d[i];
	if (sum) return -1;
	for (i = 0; i < 10; i++) {
		const u8 *p = d + i * 6;
		u8 id = p[0] >> 3, st = p[0] & 7;
		u32 x = (u32)p[1] << 4 | p[3] >> 4, y = (u32)p[2] << 4 | (p[3] & 0xf);

		if (!id || id > 10 || (st != 1 && st != 2 && st != 6) || x > 1079 || y > 2407) continue;
		for (k = 0; k < c && f[k].id != id; k++) ;
		if (k < c) continue;
		f[c].id = id; f[c].x = x; f[c].y = y; c++;
	}
	return c;
}
