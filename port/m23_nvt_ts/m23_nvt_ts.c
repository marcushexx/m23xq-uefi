// SPDX-License-Identifier: GPL-2.0-only
/*
 * Novatek NT36672C in-cell touch controller on SPI, as fitted to the Samsung Galaxy M23 5G.
 * The chip has no flash: the host loads its firmware into SRAM on every start.
 * Protocol and register addresses follow Samsung's GPL nt36523_spi driver.
 */
#include <linux/delay.h>
#include <linux/firmware.h>
#include <linux/input.h>
#include <linux/input/mt.h>
#include <linux/input/touchscreen.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/spi/spi.h>
#include <linux/unaligned.h>

#define NVT_ENG_RST		0x7fff80
#define NVT_CHIP_ID		0x3f004
#define NVT_SWRST		0x3f0fe
#define NVT_G_ILM_CRC		0x3f100
#define NVT_G_DLM_CRC		0x3f104
#define NVT_BOOT_RDY		0x3f10d
#define NVT_ILM_LEN		0x3f118
#define NVT_ILM_DES		0x3f128
#define NVT_DLM_DES		0x3f12c
#define NVT_DLM_LEN		0x3f130
#define NVT_CRC_FLAG		0x3f133
#define NVT_CRC_EN		0x3f30e
#define NVT_SPI_RD_FAST		0x3f310
#define NVT_EVENT_BUF		0x22d00
#define NVT_EV_HOST_CMD		0x50
#define NVT_EV_RESET_STATE	0x60

#define NVT_CHUNK		4096
#define NVT_FINGERS		10
#define NVT_POINT_LEN		65	/* 10 fingers * 6 bytes, status, checksum last */

struct nvt_ts {
	struct spi_device *spi;
	struct input_dev *input;
	struct touchscreen_properties prop;
	const char *fw_name;
	unsigned int wdt_hits;
	u8 *tx, *rx;		/* NVT_CHUNK + 2, DMA safe; probe, then the IRQ thread */
};

static int nvt_page(struct nvt_ts *ts, u32 addr)
{
	ts->tx[0] = 0xff;
	ts->tx[1] = addr >> 15;
	ts->tx[2] = addr >> 7;
	return spi_write(ts->spi, ts->tx, 3);
}

static int nvt_write(struct nvt_ts *ts, u32 addr, const void *data, size_t len)
{
	int ret = nvt_page(ts, addr);

	if (ret)
		return ret;
	ts->tx[0] = (addr & 0x7f) | 0x80;
	memcpy(ts->tx + 1, data, len);
	return spi_write(ts->spi, ts->tx, len + 1);
}

static int nvt_write8(struct nvt_ts *ts, u32 addr, u8 val)
{
	return nvt_write(ts, addr, &val, 1);
}

/* Read from the current page; the result is at ts->rx + 2 (address and dummy byte first) */
static int nvt_read_cur(struct nvt_ts *ts, u8 offset, size_t len)
{
	struct spi_transfer t = { .tx_buf = ts->tx, .rx_buf = ts->rx, .len = len + 2 };

	memset(ts->tx, 0, t.len);
	ts->tx[0] = offset & 0x7f;
	return spi_sync_transfer(ts->spi, &t, 1);
}

static int nvt_read(struct nvt_ts *ts, u32 addr, size_t len)
{
	return nvt_page(ts, addr) ?: nvt_read_cur(ts, addr, len);
}

static int nvt_boot_reset(struct nvt_ts *ts)
{
	int ret = nvt_write8(ts, NVT_SWRST, 0x69);

	if (ret)
		return ret;
	msleep(50);
	return nvt_write8(ts, NVT_SPI_RD_FAST, 0);
}

static int nvt_load_section(struct nvt_ts *ts, const struct firmware *fw, u32 bin, u32 sram, u32 size)
{
	int ret;

	if (!size)
		return 0;
	size++;			/* the header stores length - 1 */
	if (bin > fw->size || size > fw->size - bin)
		return -EINVAL;

	while (size) {
		u32 n = min_t(u32, size, NVT_CHUNK);

		ret = nvt_write(ts, sram, fw->data + bin, n);
		if (ret)
			return ret;
		sram += n;
		bin += n;
		size -= n;
	}
	return 0;
}

static int nvt_set_crc(struct nvt_ts *ts, u32 des, u32 sram, u32 len_reg, u32 len, u32 crc_reg, u32 crc)
{
	u8 b[4];
	int ret;

	put_unaligned_le32(sram, b);
	ret = nvt_write(ts, des, b, 3);
	if (ret)
		return ret;
	put_unaligned_le32(len & 0x1ffff, b);
	ret = nvt_write(ts, len_reg, b, 3);
	if (ret)
		return ret;
	put_unaligned_le32(crc, b);
	return nvt_write(ts, crc_reg, b, 4);
}

static int nvt_load(struct nvt_ts *ts, const struct firmware *fw)
{
	const u8 *d = fw->data;
	u32 end, dlm, pos, i, ovl;
	int ret;

	if (fw->size < 0x100)
		return -EINVAL;
	end = get_unaligned_le32(d);
	dlm = get_unaligned_le32(d + 12);
	ovl = (d[0x28] & 0x10) ? d[0x28] & 0x0f : 0;
	if (end < 0x30 || end > fw->size - 16 || dlm > fw->size - 16 * 16)
		return -EINVAL;

	ret = nvt_boot_reset(ts);
	if (ret)
		return ret;

	/* instruction and data memory: bin, sram, size */
	for (i = 0; i < 2; i++) {
		ret = nvt_load_section(ts, fw, get_unaligned_le32(d + i * 12),
				       get_unaligned_le32(d + i * 12 + 4), get_unaligned_le32(d + i * 12 + 8));
		if (ret)
			return ret;
	}
	/* info sections, then overlays: sram, size, bin, crc */
	for (pos = 0x30; pos < end; pos += 16) {
		ret = nvt_load_section(ts, fw, get_unaligned_le32(d + pos + 8),
				       get_unaligned_le32(d + pos), get_unaligned_le32(d + pos + 4));
		if (ret)
			return ret;
	}
	for (i = 0, pos = dlm; i < ovl; i++, pos += 16) {
		ret = nvt_load_section(ts, fw, get_unaligned_le32(d + pos + 8),
				       get_unaligned_le32(d + pos), get_unaligned_le32(d + pos + 4));
		if (ret)
			return ret;
	}

	ret = nvt_set_crc(ts, NVT_ILM_DES, get_unaligned_le32(d + 4), NVT_ILM_LEN,
			  get_unaligned_le32(d + 8), NVT_G_ILM_CRC, get_unaligned_le32(d + 0x18));
	if (ret)
		return ret;
	ret = nvt_set_crc(ts, NVT_DLM_DES, get_unaligned_le32(d + 16), NVT_DLM_LEN,
			  get_unaligned_le32(d + 20), NVT_G_DLM_CRC, get_unaligned_le32(d + 0x1c));
	if (ret)
		return ret;

	ret = nvt_read(ts, NVT_CRC_EN, 1);
	if (ret)
		return ret;
	ret = nvt_write8(ts, NVT_CRC_EN, ts->rx[2] | 0x80);
	if (ret)
		return ret;
	ret = nvt_write8(ts, NVT_EVENT_BUF | NVT_EV_RESET_STATE, 0);
	if (ret)
		return ret;
	ret = nvt_write8(ts, NVT_EVENT_BUF | NVT_EV_HOST_CMD, 0xae);
	if (ret)
		return ret;
	ret = nvt_write8(ts, NVT_BOOT_RDY, 1);
	if (ret)
		return ret;
	usleep_range(5000, 6000);

	/* Leaves the page on the event buffer, where the IRQ thread reads */
	for (i = 0; i < 30; i++) {
		ret = nvt_read(ts, NVT_EVENT_BUF | NVT_EV_RESET_STATE, 5);
		if (ret)
			return ret;
		if (ts->rx[2] >= 0xa0 && ts->rx[2] <= 0xaf)
			return 0;
		usleep_range(10000, 11000);
	}
	dev_err(&ts->spi->dev, "firmware did not start, state %*ph\n", 5, ts->rx + 2);
	if (!nvt_read(ts, NVT_CRC_FLAG, 1))
		dev_err(&ts->spi->dev, "crc flags 0x%02x\n", ts->rx[2]);
	return -EIO;
}

static int nvt_start(struct nvt_ts *ts)
{
	const struct firmware *fw;
	int ret, i;

	ret = request_firmware(&fw, ts->fw_name, &ts->spi->dev);
	if (ret)
		return ret;
	for (i = 0; i < 3; i++) {
		ret = nvt_load(ts, fw);
		if (!ret)
			break;
	}
	release_firmware(fw);
	return ret;
}

static bool nvt_all(const u8 *d, u8 a, u8 b)
{
	int i;

	for (i = 0; i < 6; i++)
		if (d[i] != a && d[i] != b)
			return false;
	return true;
}

static irqreturn_t nvt_irq(int irq, void *data)
{
	struct nvt_ts *ts = data;
	const u8 *d = ts->rx + 2;
	u8 sum = 0;
	int i;

	if (nvt_read_cur(ts, 0, NVT_POINT_LEN))
		return IRQ_HANDLED;

	/* The controller's watchdog fired: its firmware is gone, load it again */
	if (nvt_all(d, 0xfd, 0xfe)) {
		if (++ts->wdt_hits > 10) {
			ts->wdt_hits = 0;
			dev_warn(&ts->spi->dev, "controller reset, reloading firmware\n");
			if (nvt_start(ts))
				dev_err(&ts->spi->dev, "reload failed\n");
		}
		return IRQ_HANDLED;
	}
	ts->wdt_hits = 0;
	if (nvt_all(d, 0x77, 0x77))
		return IRQ_HANDLED;

	for (i = 0; i < NVT_POINT_LEN; i++)
		sum += d[i];
	if (sum) {
		dev_dbg_ratelimited(&ts->spi->dev, "bad checksum\n");
		return IRQ_HANDLED;
	}

	for (i = 0; i < NVT_FINGERS; i++) {
		const u8 *p = d + i * 6;
		u8 id = p[0] >> 3, status = p[0] & 7;
		u32 x = p[1] << 4 | p[3] >> 4, y = p[2] << 4 | (p[3] & 0xf);

		if (!id || id > NVT_FINGERS)
			continue;
		if (status != 1 && status != 2 && status != 6)	/* down, moving, glove */
			continue;
		if (x > ts->prop.max_x || y > ts->prop.max_y)
			continue;
		input_mt_slot(ts->input, id - 1);
		input_mt_report_slot_state(ts->input, MT_TOOL_FINGER, true);
		touchscreen_report_pos(ts->input, &ts->prop, x, y, true);
		input_report_abs(ts->input, ABS_MT_TOUCH_MAJOR, max_t(u8, p[4], 1));
	}
	input_mt_sync_frame(ts->input);
	input_sync(ts->input);
	return IRQ_HANDLED;
}

static int nvt_probe(struct spi_device *spi)
{
	struct device *dev = &spi->dev;
	struct nvt_ts *ts;
	int ret, i;

	ts = devm_kzalloc(dev, sizeof(*ts), GFP_KERNEL);
	if (!ts)
		return -ENOMEM;
	ts->spi = spi;
	ts->tx = devm_kzalloc(dev, NVT_CHUNK + 2, GFP_KERNEL);
	ts->rx = devm_kzalloc(dev, NVT_CHUNK + 2, GFP_KERNEL);
	if (!ts->tx || !ts->rx)
		return -ENOMEM;

	ret = device_property_read_string(dev, "firmware-name", &ts->fw_name);
	if (ret)
		return dev_err_probe(dev, ret, "no firmware-name\n");

	spi->mode = SPI_MODE_0;
	spi->bits_per_word = 8;
	ret = spi_setup(spi);
	if (ret)
		return ret;

	ret = nvt_write8(ts, NVT_ENG_RST, 0x5a);
	if (ret)
		return dev_err_probe(dev, ret, "SPI write failed\n");
	msleep(11);

	for (i = 0; i < 5; i++) {
		ret = nvt_boot_reset(ts) ?: nvt_read(ts, NVT_CHIP_ID, 6);
		if (ret)
			return dev_err_probe(dev, ret, "SPI failed\n");
		if (ts->rx[2] == 0x0c && ts->rx[5] == 0x72 && ts->rx[6] == 0x66 && ts->rx[7] == 0x03)
			break;
		msleep(10);
	}
	dev_info(dev, "chip id %*ph\n", 6, ts->rx + 2);
	if (i == 5)
		return dev_err_probe(dev, -ENODEV, "not an NT36672C\n");

	ret = nvt_start(ts);
	if (ret)
		return dev_err_probe(dev, ret, "firmware load failed\n");

	ts->input = devm_input_allocate_device(dev);
	if (!ts->input)
		return -ENOMEM;
	ts->input->name = "Novatek NT36672C touchscreen";
	ts->input->id.bustype = BUS_SPI;
	input_set_abs_params(ts->input, ABS_MT_POSITION_X, 0, 1079, 0, 0);
	input_set_abs_params(ts->input, ABS_MT_POSITION_Y, 0, 2407, 0, 0);
	input_set_abs_params(ts->input, ABS_MT_TOUCH_MAJOR, 0, 255, 0, 0);
	touchscreen_parse_properties(ts->input, true, &ts->prop);
	ret = input_mt_init_slots(ts->input, NVT_FINGERS, INPUT_MT_DIRECT | INPUT_MT_DROP_UNUSED);
	if (ret)
		return ret;
	ret = input_register_device(ts->input);
	if (ret)
		return ret;

	ret = devm_request_threaded_irq(dev, spi->irq, NULL, nvt_irq, IRQF_ONESHOT, "m23_nvt_ts", ts);
	if (ret)
		return dev_err_probe(dev, ret, "no interrupt\n");
	dev_info(dev, "touchscreen ready\n");
	return 0;
}

static const struct of_device_id nvt_of_match[] = {
	{ .compatible = "novatek,nt36672c-m23xq" },
	{ }
};
MODULE_DEVICE_TABLE(of, nvt_of_match);

static const struct spi_device_id nvt_id[] = {
	{ "nt36672c-m23xq" },
	{ }
};
MODULE_DEVICE_TABLE(spi, nvt_id);

static struct spi_driver nvt_driver = {
	.driver = { .name = "m23_nvt_ts", .of_match_table = nvt_of_match },
	.id_table = nvt_id,
	.probe = nvt_probe,
};
module_spi_driver(nvt_driver);

MODULE_DESCRIPTION("Novatek NT36672C touchscreen (Samsung Galaxy M23 5G)");
MODULE_LICENSE("GPL");
