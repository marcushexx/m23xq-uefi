// SPDX-License-Identifier: GPL-2.0-only
/*
 * Battery level and charging state of the Samsung Galaxy M23 5G: Silicon Mitus SM5714 on I2C.
 * Register meanings are from Samsung's sm5714_fuelgauge.c and sm5714_charger.c. Read only: the gauge and the charger keep
 * running as the bootloader configured them; the only register written is the gauge's read-address pointer.
 */
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/power_supply.h>
#include <linux/workqueue.h>

#define CHG_STATUS1		0x0d	/* bit 0: USB power present */
#define CHG_STATUS2		0x0e	/* bit 2: no battery, bit 3: charging, bit 5: full */

#define FG_ADDR			0x71
#define FG_SYSTEM_STATUS	0x10	/* bit 12: gauge has been set up */
#define FG_AUX_STAT		0x22	/* bit 10: current is in units 2.5 times as large */
#define FG_SRAM_RADDR		0x8c
#define FG_SRAM_RDATA		0x8d
#define SRAM_SOC		0x00	/* percent * 256 */
#define SRAM_VBAT		0x03
#define SRAM_CURRENT		0x05

#define POLL			(15 * HZ)

struct m23_bat {
	struct i2c_client *chg, *fg;
	struct mutex lock;	/* read address + read data belong together */
	struct power_supply *bat, *usb;
	struct delayed_work poll;
	int last_status, last_soc;
};

static int fg_sram(struct m23_bat *b, u8 addr)
{
	int ret;

	mutex_lock(&b->lock);
	ret = i2c_smbus_write_word_data(b->fg, FG_SRAM_RADDR, addr);
	if (!ret)
		ret = i2c_smbus_read_word_data(b->fg, FG_SRAM_RDATA);
	mutex_unlock(&b->lock);
	return ret;
}

static int m23_status(struct m23_bat *b)
{
	int s1 = i2c_smbus_read_byte_data(b->chg, CHG_STATUS1);
	int s2 = i2c_smbus_read_byte_data(b->chg, CHG_STATUS2);

	if (s1 < 0 || s2 < 0)
		return POWER_SUPPLY_STATUS_UNKNOWN;
	if (!(s1 & BIT(0)))
		return POWER_SUPPLY_STATUS_DISCHARGING;
	if (s2 & BIT(5))
		return POWER_SUPPLY_STATUS_FULL;
	return s2 & BIT(3) ? POWER_SUPPLY_STATUS_CHARGING : POWER_SUPPLY_STATUS_NOT_CHARGING;
}

static int m23_capacity(struct m23_bat *b)
{
	int soc = fg_sram(b, SRAM_SOC);

	return soc < 0 ? soc : clamp(soc >> 8, 0, 100);
}

static int bat_get(struct power_supply *psy, enum power_supply_property psp, union power_supply_propval *val)
{
	struct m23_bat *b = power_supply_get_drvdata(psy);
	int v, aux;

	switch (psp) {
	case POWER_SUPPLY_PROP_STATUS:
		val->intval = m23_status(b);
		return 0;
	case POWER_SUPPLY_PROP_PRESENT:
		v = i2c_smbus_read_byte_data(b->chg, CHG_STATUS2);
		if (v < 0)
			return v;
		val->intval = !(v & BIT(2));
		return 0;
	case POWER_SUPPLY_PROP_CAPACITY:
		v = m23_capacity(b);
		if (v < 0)
			return v;
		val->intval = v;
		return 0;
	case POWER_SUPPLY_PROP_VOLTAGE_NOW:
		v = fg_sram(b, SRAM_VBAT);
		if (v < 0)
			return v;
		/* 1/109 mV * 10 per step around 2.7 V */
		aux = (v & 0x7fff) * 10 / 109;
		val->intval = (v & 0x8000 ? 2700 - aux : 2700 + aux) * 1000;
		return 0;
	case POWER_SUPPLY_PROP_CURRENT_NOW:
		v = fg_sram(b, SRAM_CURRENT);
		if (v < 0)
			return v;
		aux = i2c_smbus_read_word_data(b->fg, FG_AUX_STAT);
		if (aux < 0)
			return aux;
		val->intval = (v & 0x7fff) * 1000 / 2044 * 1000;
		if (aux & BIT(10))
			val->intval = val->intval / 10 * 25;
		if (v & 0x8000)
			val->intval = -val->intval;
		return 0;
	case POWER_SUPPLY_PROP_TECHNOLOGY:
		val->intval = POWER_SUPPLY_TECHNOLOGY_LION;
		return 0;
	case POWER_SUPPLY_PROP_SCOPE:
		val->intval = POWER_SUPPLY_SCOPE_SYSTEM;
		return 0;
	case POWER_SUPPLY_PROP_CHARGE_FULL_DESIGN:
		val->intval = 5000000;
		return 0;
	default:
		return -EINVAL;
	}
}

static int usb_get(struct power_supply *psy, enum power_supply_property psp, union power_supply_propval *val)
{
	struct m23_bat *b = power_supply_get_drvdata(psy);
	int v = i2c_smbus_read_byte_data(b->chg, CHG_STATUS1);

	if (v < 0)
		return v;
	val->intval = v & BIT(0);
	return 0;
}

static const enum power_supply_property bat_props[] = {
	POWER_SUPPLY_PROP_STATUS, POWER_SUPPLY_PROP_PRESENT, POWER_SUPPLY_PROP_CAPACITY,
	POWER_SUPPLY_PROP_VOLTAGE_NOW, POWER_SUPPLY_PROP_CURRENT_NOW, POWER_SUPPLY_PROP_TECHNOLOGY,
	POWER_SUPPLY_PROP_SCOPE, POWER_SUPPLY_PROP_CHARGE_FULL_DESIGN,
};

static const enum power_supply_property usb_props[] = { POWER_SUPPLY_PROP_ONLINE };

static const struct power_supply_desc bat_desc = {
	.name = "battery",
	.type = POWER_SUPPLY_TYPE_BATTERY,
	.properties = bat_props,
	.num_properties = ARRAY_SIZE(bat_props),
	.get_property = bat_get,
};

static const struct power_supply_desc usb_desc = {
	.name = "usb",
	.type = POWER_SUPPLY_TYPE_USB,
	.properties = usb_props,
	.num_properties = ARRAY_SIZE(usb_props),
	.get_property = usb_get,
};

/* No interrupt is used: tell user space when the level or state has changed */
static void m23_poll(struct work_struct *work)
{
	struct m23_bat *b = container_of(work, struct m23_bat, poll.work);
	int status = m23_status(b), soc = m23_capacity(b);

	if (status != b->last_status || soc != b->last_soc) {
		b->last_status = status;
		b->last_soc = soc;
		power_supply_changed(b->bat);
		power_supply_changed(b->usb);
	}
	schedule_delayed_work(&b->poll, POLL);
}

static void m23_stop(void *data)
{
	struct m23_bat *b = data;

	cancel_delayed_work_sync(&b->poll);
}

static int m23_bat_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct power_supply_config cfg = {};
	struct m23_bat *b;
	int id, sys;

	b = devm_kzalloc(dev, sizeof(*b), GFP_KERNEL);
	if (!b)
		return -ENOMEM;
	b->chg = client;
	mutex_init(&b->lock);
	b->fg = devm_i2c_new_dummy_device(dev, client->adapter, FG_ADDR);
	if (IS_ERR(b->fg))
		return PTR_ERR(b->fg);

	id = i2c_smbus_read_word_data(b->fg, 0);
	sys = i2c_smbus_read_word_data(b->fg, FG_SYSTEM_STATUS);
	if (id < 0 || sys < 0)
		return dev_err_probe(dev, id < 0 ? id : sys, "battery gauge does not answer\n");
	dev_info(dev, "gauge id %04x, status %04x%s\n", id, sys, sys & BIT(12) ? "" : " (not set up, level may be wrong)");

	cfg.drv_data = b;
	cfg.fwnode = dev_fwnode(dev);
	b->bat = devm_power_supply_register(dev, &bat_desc, &cfg);
	if (IS_ERR(b->bat))
		return PTR_ERR(b->bat);
	b->usb = devm_power_supply_register(dev, &usb_desc, &cfg);
	if (IS_ERR(b->usb))
		return PTR_ERR(b->usb);

	INIT_DELAYED_WORK(&b->poll, m23_poll);
	schedule_delayed_work(&b->poll, POLL);
	return devm_add_action_or_reset(dev, m23_stop, b);
}

static const struct of_device_id m23_bat_of_match[] = {
	{ .compatible = "samsung,m23xq-sm5714" },
	{ }
};
MODULE_DEVICE_TABLE(of, m23_bat_of_match);

static struct i2c_driver m23_bat_driver = {
	.driver = {
		.name = "m23_battery",
		.of_match_table = m23_bat_of_match,
	},
	.probe = m23_bat_probe,
};
module_i2c_driver(m23_bat_driver);

MODULE_DESCRIPTION("Samsung Galaxy M23 5G battery state (SM5714), read only");
MODULE_LICENSE("GPL");
