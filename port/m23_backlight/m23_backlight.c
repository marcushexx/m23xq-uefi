// SPDX-License-Identifier: GPL-2.0-only
/*
 * Backlight of the Samsung Galaxy M23 5G: Kinetic KTZ8864B on I2C.
 * Register values are the ones Samsung's panel code writes (NT36672C_TL066FVMC02). The chip also makes the
 * panel's bias voltages; those registers are left as the bootloader set them, only the LED part is switched.
 */
#include <linux/backlight.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/regmap.h>

#define KTZ_BRT_LSB	0x04	/* bits 2:0 */
#define KTZ_BRT_MSB	0x05	/* bits 10:3 */
#define KTZ_BL_EN	0x08
#define KTZ_BL_ON	0x13	/* backlight on, two LED strings */
#define KTZ_REG_MAX	0x15
#define KTZ_MAX		1555	/* stock value (0x03, 0xC2): never brighter than Samsung allows */

struct m23_bl {
	struct regmap *map;
};

static int m23_bl_update(struct backlight_device *bd)
{
	struct m23_bl *bl = bl_get_data(bd);
	int level = backlight_get_brightness(bd);
	int ret;

	if (!level)
		return regmap_write(bl->map, KTZ_BL_EN, 0);

	ret = regmap_write(bl->map, KTZ_BRT_LSB, level & 7);
	if (!ret)
		ret = regmap_write(bl->map, KTZ_BRT_MSB, level >> 3);
	if (!ret)
		ret = regmap_write(bl->map, KTZ_BL_EN, KTZ_BL_ON);
	return ret;
}

static const struct backlight_ops m23_bl_ops = {
	.update_status = m23_bl_update,
};

static const struct regmap_config m23_bl_regmap = {
	.reg_bits = 8,
	.val_bits = 8,
	.max_register = KTZ_REG_MAX,
};

static int m23_bl_probe(struct i2c_client *client)
{
	struct backlight_properties props = {
		.type = BACKLIGHT_RAW,
		.scale = BACKLIGHT_SCALE_LINEAR,
		.max_brightness = KTZ_MAX,
		.brightness = KTZ_MAX,
	};
	struct device *dev = &client->dev;
	struct backlight_device *bd;
	struct m23_bl *bl;
	unsigned int v, r;
	u8 regs[KTZ_REG_MAX + 1] = {};
	int ret;

	bl = devm_kzalloc(dev, sizeof(*bl), GFP_KERNEL);
	if (!bl)
		return -ENOMEM;
	bl->map = devm_regmap_init_i2c(client, &m23_bl_regmap);
	if (IS_ERR(bl->map))
		return PTR_ERR(bl->map);

	for (r = 1; r <= KTZ_REG_MAX; r++) {
		ret = regmap_read(bl->map, r, &v);
		if (ret)
			return dev_err_probe(dev, ret, "cannot read register %#x\n", r);
		regs[r] = v;
	}
	dev_info(dev, "registers 01-15: %*ph\n", KTZ_REG_MAX, regs + 1);

	/* Keep the picture as it is: start from the brightness found in the chip */
	v = regs[KTZ_BRT_MSB] << 3 | (regs[KTZ_BRT_LSB] & 7);
	if (v && v < KTZ_MAX)
		props.brightness = v;

	bd = devm_backlight_device_register(dev, "m23-backlight", dev, bl, &m23_bl_ops, &props);
	return PTR_ERR_OR_ZERO(bd);
}

static const struct of_device_id m23_bl_of_match[] = {
	{ .compatible = "samsung,m23xq-ktz8864b" },
	{ }
};
MODULE_DEVICE_TABLE(of, m23_bl_of_match);

static const struct i2c_device_id m23_bl_id[] = {
	{ .name = "m23xq-ktz8864b" },
	{ }
};
MODULE_DEVICE_TABLE(i2c, m23_bl_id);

static struct i2c_driver m23_bl_driver = {
	.driver = {
		.name = "m23_backlight",
		.of_match_table = m23_bl_of_match,
	},
	.probe = m23_bl_probe,
	.id_table = m23_bl_id,
};
module_i2c_driver(m23_bl_driver);

MODULE_DESCRIPTION("Samsung Galaxy M23 5G backlight (KTZ8864B)");
MODULE_LICENSE("GPL");
