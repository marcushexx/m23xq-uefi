/* SPDX-License-Identifier: GPL-2.0-only
 * Novatek NT36672C touch controller (Samsung Galaxy M23 5G) over bit-banged SPI. No OS calls: used by the driver and by test.c.
 * Protocol as in our Linux driver port/m23_nvt_ts, which follows Samsung's GPL nt36523_spi. The chip has no flash. */
#pragma once
typedef unsigned char u8; typedef unsigned int u32;
enum { PIN_MISO, PIN_MOSI, PIN_CLK, PIN_CS };
struct nvt {
	void *ctx;
	void (*set)(void *ctx, int pin, int level);	/* the write must have reached the pin on return */
	int (*get)(void *ctx);				/* MISO */
	void (*ms)(void *ctx, int ms);
	int (*stop)(void *ctx);				/* nonzero: give up, the device is going away */
	const u8 *fw; u32 fw_size;
	u8 rx[72];
	u8 id[6], state, crc;				/* for diagnostics */
	int mosi;
};
#define NVT_POINT_LEN 65
struct nvt_finger { u8 id; u32 x, y; };
int nvt_probe(struct nvt *n);				/* 0, or a negative step number */
int nvt_start(struct nvt *n);
/* >= 0: number of fingers; -1: nothing valid; -2: the chip lost its firmware */
int nvt_points(struct nvt *n, struct nvt_finger f[10]);
