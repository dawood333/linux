// SPDX-License-Identifier: GPL-2.0
/* Willsemi WL2866D four-channel regulator driver - Xiaomi Ares port */
#include <linux/i2c.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/regmap.h>
#include <linux/regulator/driver.h>
#include <linux/regulator/of_regulator.h>
#include <linux/string.h>

#define WL2866D_ENABLE_REG 0x0e
#define WL2866D_VSET_BASE 0x03
#define WL2866D_DISCHARGE_REG 0x02
#define WL2866D_DISCHARGE_GLOBAL_ENABLE BIT(7)
#define WL2866D_DVDD_BASE_UV 600000
#define WL2866D_DVDD_STEP_UV 6000
#define WL2866D_DVDD_MAX_UV 1800000
#define WL2866D_AVDD_BASE_UV 1200000
#define WL2866D_AVDD_STEP_UV 12500
#define WL2866D_AVDD_MAX_UV 4300000
#define WL2866D_DVDD_NUM_VOLTAGES \
	((WL2866D_DVDD_MAX_UV - WL2866D_DVDD_BASE_UV) / \
	 WL2866D_DVDD_STEP_UV + 1)
#define WL2866D_AVDD_NUM_VOLTAGES \
	((WL2866D_AVDD_MAX_UV - WL2866D_AVDD_BASE_UV) / \
	 WL2866D_AVDD_STEP_UV + 1)

static const char * const wl2866d_channel_names[] = {
	"wl2866d-dvdd1",
	"wl2866d-dvdd2",
	"wl2866d-avdd1",
	"wl2866d-avdd2",
};

struct wl2866d_chip { struct device *dev; struct regmap *map; };
struct wl2866d_ldo {
	struct wl2866d_chip *chip;
	struct regulator_desc desc;
	unsigned int offset;
	bool dvdd;
	u32 init_uv;
};

static const struct regmap_config wl2866d_regmap_config = {
	.reg_bits = 8,
	.val_bits = 8,
	.max_register = 0x0f,
};


static int wl2866d_is_enabled(struct regulator_dev *rdev)
{
	struct wl2866d_ldo *ldo = rdev_get_drvdata(rdev);
	unsigned int val;
	int ret = regmap_read(ldo->chip->map, WL2866D_ENABLE_REG, &val);
	return ret ? ret : !!(val & BIT(ldo->offset));
}

static int wl2866d_enable(struct regulator_dev *rdev)
{
	struct wl2866d_ldo *ldo = rdev_get_drvdata(rdev);
	return regmap_update_bits(ldo->chip->map, WL2866D_ENABLE_REG,
				 BIT(ldo->offset), BIT(ldo->offset));
}

static int wl2866d_disable(struct regulator_dev *rdev)
{
	struct wl2866d_ldo *ldo = rdev_get_drvdata(rdev);
	return regmap_update_bits(ldo->chip->map, WL2866D_ENABLE_REG,
				 BIT(ldo->offset), 0);
}

static int wl2866d_get_voltage(struct regulator_dev *rdev)
{
	struct wl2866d_ldo *ldo = rdev_get_drvdata(rdev);
	unsigned int code, max_code;
	int ret = regmap_read(ldo->chip->map, WL2866D_VSET_BASE + ldo->offset, &code);
	if (ret)
		return ret;
	if (ldo->dvdd) {
		max_code = (WL2866D_DVDD_MAX_UV - WL2866D_DVDD_BASE_UV) /
			WL2866D_DVDD_STEP_UV;
		if (code > max_code)
			return -ERANGE;
		return WL2866D_DVDD_BASE_UV + code * WL2866D_DVDD_STEP_UV;
	}
	max_code = (WL2866D_AVDD_MAX_UV - WL2866D_AVDD_BASE_UV) /
		WL2866D_AVDD_STEP_UV;
	if (code > max_code)
		return -ERANGE;
	return WL2866D_AVDD_BASE_UV + code * WL2866D_AVDD_STEP_UV;
}

static int wl2866d_list_voltage(struct regulator_dev *rdev, unsigned int selector)
{
	struct wl2866d_ldo *ldo = rdev_get_drvdata(rdev);
	unsigned int base, step, max_code;

	if (ldo->dvdd) {
		base = WL2866D_DVDD_BASE_UV;
		step = WL2866D_DVDD_STEP_UV;
		max_code = WL2866D_DVDD_NUM_VOLTAGES - 1;
	} else {
		base = WL2866D_AVDD_BASE_UV;
		step = WL2866D_AVDD_STEP_UV;
		max_code = WL2866D_AVDD_NUM_VOLTAGES - 1;
	}

	if (selector > max_code)
		return -EINVAL;

	return base + selector * step;
}

static int wl2866d_set_voltage(struct regulator_dev *rdev, int min_uv, int max_uv,
			       unsigned int *selector)
{
	struct wl2866d_ldo *ldo = rdev_get_drvdata(rdev);
	unsigned int base = ldo->dvdd ? WL2866D_DVDD_BASE_UV : WL2866D_AVDD_BASE_UV;
	unsigned int step = ldo->dvdd ? WL2866D_DVDD_STEP_UV : WL2866D_AVDD_STEP_UV;
	unsigned int code, actual;
	unsigned int max_uv_supported = ldo->dvdd ? WL2866D_DVDD_MAX_UV :
		WL2866D_AVDD_MAX_UV;
	int ret;

	if (max_uv < min_uv || max_uv < base || min_uv > max_uv_supported)
		return -EINVAL;
	if (min_uv < base)
		min_uv = base;
	code = DIV_ROUND_UP(min_uv - base, step);
	actual = base + code * step;
	if (actual > max_uv || actual > max_uv_supported || code > U8_MAX)
		return -EINVAL;
	ret = regmap_write(ldo->chip->map, WL2866D_VSET_BASE + ldo->offset, code);
	if (!ret && selector)
		*selector = code;
	return ret;
}

/*
 * Register 0x02 uses bit 7 as the global discharge-function gate and
 * bits 0..3 as per-channel enables. Keep the gate set when disabling a
 * channel: this avoids a read/modify/write race between independent rails.
 */
static int wl2866d_set_active_discharge(struct regulator_dev *rdev,
					bool enable)
{
	struct wl2866d_ldo *ldo = rdev_get_drvdata(rdev);
	unsigned int mask = BIT(ldo->offset);
	unsigned int val = enable ? mask | WL2866D_DISCHARGE_GLOBAL_ENABLE : 0;

	if (enable)
		mask |= WL2866D_DISCHARGE_GLOBAL_ENABLE;

	return regmap_update_bits(ldo->chip->map, WL2866D_DISCHARGE_REG,
				  mask, val);
}

static const struct regulator_ops wl2866d_ops = {
	.list_voltage = wl2866d_list_voltage,
	.enable = wl2866d_enable, .disable = wl2866d_disable,
	.is_enabled = wl2866d_is_enabled, .get_voltage = wl2866d_get_voltage,
	.set_voltage = wl2866d_set_voltage,
	.set_active_discharge = wl2866d_set_active_discharge,
};

static int wl2866d_program_init_voltage(struct wl2866d_ldo *ldo)
{
	unsigned int base = ldo->dvdd ? WL2866D_DVDD_BASE_UV : WL2866D_AVDD_BASE_UV;
	unsigned int step = ldo->dvdd ? WL2866D_DVDD_STEP_UV : WL2866D_AVDD_STEP_UV;
	unsigned int max_uv_supported = ldo->dvdd ? WL2866D_DVDD_MAX_UV :
		WL2866D_AVDD_MAX_UV;
	unsigned int code;

	if (ldo->init_uv < base || ldo->init_uv > max_uv_supported)
		return -EINVAL;
	code = DIV_ROUND_UP(ldo->init_uv - base, step);
	if (base + code * step != ldo->init_uv || code > U8_MAX)
		return -EINVAL;
	return regmap_write(ldo->chip->map, WL2866D_VSET_BASE + ldo->offset, code);
}

/*
 * Validate the complete static channel description before touching hardware.
 * Registration can still fail at runtime, but malformed DT must not leave
 * earlier rails programmed or the discharge configuration changed.
 */
static int wl2866d_validate_child(struct device_node *node)
{
	const char *name;
	bool has_min, has_max, has_init_voltage;
	u32 offset, min_uv = 0, max_uv = 0, init_uv;
	u32 base, step, max_uv_supported;
	u16 offset16;
	int ret;

	ret = of_property_read_u32(node, "offset", &offset);
	if (ret) {
		ret = of_property_read_u16(node, "offset", &offset16);
		if (ret)
			return ret;
		offset = offset16;
	}
	if (offset > 3)
		return -EINVAL;

	ret = of_property_read_string(node, "regulator-name", &name);
	if (ret)
		return ret;
	if (strcmp(name, wl2866d_channel_names[offset]))
		return -EINVAL;

	base = offset < 2 ? WL2866D_DVDD_BASE_UV : WL2866D_AVDD_BASE_UV;
	step = offset < 2 ? WL2866D_DVDD_STEP_UV : WL2866D_AVDD_STEP_UV;
	max_uv_supported = offset < 2 ? WL2866D_DVDD_MAX_UV :
		WL2866D_AVDD_MAX_UV;

	has_min = !!of_find_property(node, "regulator-min-microvolt", NULL);
	has_max = !!of_find_property(node, "regulator-max-microvolt", NULL);
	has_init_voltage = !!of_find_property(node, "init-voltage", NULL);

	if (has_min) {
		ret = of_property_read_u32(node, "regulator-min-microvolt",
					   &min_uv);
		if (ret)
			return ret;
	}
	if (has_max) {
		ret = of_property_read_u32(node, "regulator-max-microvolt",
					   &max_uv);
		if (ret)
			return ret;
	}
	if (has_min && has_max && min_uv > max_uv)
		return -EINVAL;

	/*
	 * Ensure the DT constraint interval contains at least one voltage
	 * selector implemented by this channel. The endpoints need not
	 * themselves be aligned to the hardware step.
	 */
	{
		u32 lower = has_min ? min_uv : base;
		u32 upper = has_max ? max_uv : max_uv_supported;
		u32 selector, actual_uv;

		lower = max(lower, base);
		upper = min(upper, max_uv_supported);
		if (lower > upper)
			return -EINVAL;

		selector = DIV_ROUND_UP(lower - base, step);
		actual_uv = base + selector * step;
		if (actual_uv > upper)
			return -EINVAL;
	}

	if (!has_init_voltage)
		return 0;

	ret = of_property_read_u32(node, "init-voltage", &init_uv);
	if (ret)
		return ret;
	if (init_uv < base || init_uv > max_uv_supported ||
	    (init_uv - base) % step)
		return -EINVAL;
	if ((has_min && init_uv < min_uv) ||
	    (has_max && init_uv > max_uv))
		return -EINVAL;

	return 0;
}

static int wl2866d_add_ldo(struct wl2866d_chip *chip, struct device_node *node)
{
	struct wl2866d_ldo *ldo;
	struct regulator_config cfg = {};
	const char *name;
	bool has_min, has_max, has_init_voltage;
	u32 offset, min_uv, max_uv;
	int ret;

	ret = of_property_read_string(node, "regulator-name", &name);
	if (ret)
		return ret;
	ret = of_property_read_u32(node, "offset", &offset);
	if (ret) {
		u16 offset16;
		ret = of_property_read_u16(node, "offset", &offset16);
		if (ret)
			return ret;
		offset = offset16;
	}
	if (offset > 3)
		return -EINVAL;
	if (strcmp(name, wl2866d_channel_names[offset])) {
		dev_err(chip->dev, "regulator %s has invalid channel offset %u\n",
			name, offset);
		return -EINVAL;
	}

	ldo = devm_kzalloc(chip->dev, sizeof(*ldo), GFP_KERNEL);
	if (!ldo)
		return -ENOMEM;
	ldo->chip = chip;
	ldo->offset = offset;
	ldo->dvdd = offset < 2;
	has_init_voltage = !!of_find_property(node, "init-voltage", NULL);
	if (has_init_voltage) {
		ret = of_property_read_u32(node, "init-voltage", &ldo->init_uv);
		if (ret)
			return dev_err_probe(chip->dev, ret,
					    "invalid init-voltage for %s\n", name);
	}
	/* Validate the initial setting against DT regulator constraints. */
	has_min = !!of_find_property(node, "regulator-min-microvolt", NULL);
	has_max = !!of_find_property(node, "regulator-max-microvolt", NULL);
	if (has_min) {
		ret = of_property_read_u32(node, "regulator-min-microvolt", &min_uv);
		if (ret)
			return dev_err_probe(chip->dev, ret,
					    "invalid minimum voltage for %s\n", name);
	}
	if (has_max) {
		ret = of_property_read_u32(node, "regulator-max-microvolt", &max_uv);
		if (ret)
			return dev_err_probe(chip->dev, ret,
					    "invalid maximum voltage for %s\n", name);
	}
	if (has_min && has_max && min_uv > max_uv)
		return dev_err_probe(chip->dev, -EINVAL,
				    "inverted voltage constraints for %s\n", name);
	if (has_init_voltage && ((has_min && ldo->init_uv < min_uv) ||
				 (has_max && ldo->init_uv > max_uv)))
		return dev_err_probe(chip->dev, -EINVAL,
				    "initial voltage violates DT constraints for %s\n", name);

	/* Leave the programmed rail untouched unless DT explicitly requests it. */
	if (has_init_voltage) {
		ret = wl2866d_program_init_voltage(ldo);
		if (ret)
			return ret;
	}

	ldo->desc.name = name;
	/* Child node names repeat; use the full path for DT constraints. */
	ldo->desc.of_match = node->full_name;
	ldo->desc.of_match_full_name = true;
	ldo->desc.type = REGULATOR_VOLTAGE;
	ldo->desc.owner = THIS_MODULE;
	ldo->desc.ops = &wl2866d_ops;
	/* The chip exposes a discrete linear VSET code range per channel. */
	ldo->desc.n_voltages = ldo->dvdd ? WL2866D_DVDD_NUM_VOLTAGES :
		WL2866D_AVDD_NUM_VOLTAGES;

	cfg.dev = chip->dev;
	cfg.driver_data = ldo;
	cfg.of_node = node;
	return PTR_ERR_OR_ZERO(devm_regulator_register(chip->dev, &ldo->desc, &cfg));
}

/*
 * Restore the registers touched during probe if a later regulator
 * registration fails. devm cleanup releases software resources only.
 */
static void wl2866d_restore_probe_state(struct wl2866d_chip *chip,
				       const unsigned int saved[6])
{
	int i, ret;

	/* Restore voltage settings before returning outputs to their old state. */
	for (i = 4; i >= 1; i--) {
		ret = regmap_write(chip->map, WL2866D_VSET_BASE + i - 1,
				   saved[i]);
		if (ret)
			dev_err(chip->dev, "failed to restore VSET%u: %d\n",
				i - 1, ret);
	}
	ret = regmap_write(chip->map, WL2866D_DISCHARGE_REG, saved[0]);
	if (ret)
		dev_err(chip->dev, "failed to restore discharge register: %d\n",
			ret);

	/* Regulator-core boot-on/always-on constraints may change ENABLE_REG. */
	ret = regmap_write(chip->map, WL2866D_ENABLE_REG, saved[5]);
	if (ret)
		dev_err(chip->dev, "failed to restore enable register: %d\n",
			ret);
}

static int wl2866d_probe(struct i2c_client *client)
{
	struct wl2866d_chip *chip;
	struct device_node *node;
	unsigned int pid, saved[6];
	int ret, i;

	chip = devm_kzalloc(&client->dev, sizeof(*chip), GFP_KERNEL);
	if (!chip)
		return -ENOMEM;
	chip->dev = &client->dev;
	chip->map = devm_regmap_init_i2c(client, &wl2866d_regmap_config);
	if (IS_ERR(chip->map))
		return PTR_ERR(chip->map);

	ret = regmap_read(chip->map, 0x00, &pid);
	if (ret)
		return dev_err_probe(chip->dev, ret, "chip revision read failed\n");
	dev_info(chip->dev, "chip revision register 0x00 read: 0x%02x\n", pid);
	/*
	 * Preflight every channel before changing discharge or VSET registers.
	 * The four outputs must be described exactly once in the board DT.
	 */
	{
		unsigned int seen = 0;

		for_each_available_child_of_node(client->dev.of_node, node) {
			u32 offset;
			u16 offset16;

			ret = of_property_read_u32(node, "offset", &offset);
			if (ret) {
				ret = of_property_read_u16(node, "offset",
							   &offset16);
				if (ret) {
					of_node_put(node);
					return dev_err_probe(chip->dev, ret,
							     "invalid regulator offset\n");
				}
				offset = offset16;
			}
			if (offset > 3 || (seen & BIT(offset))) {
				of_node_put(node);
				return dev_err_probe(chip->dev, -EINVAL,
						     "duplicate or invalid regulator channel\n");
			}
			ret = wl2866d_validate_child(node);
			if (ret) {
				of_node_put(node);
				return dev_err_probe(chip->dev, ret,
						     "invalid regulator child description\n");
			}
			seen |= BIT(offset);
		}
		if (seen != GENMASK(3, 0))
			return dev_err_probe(chip->dev, -EINVAL,
					     "DT must describe all four regulator channels\n");
	}

	/*
	 * Snapshot every register probe may change. If a later registration
	 * fails, restore the original hardware state before devm unwinds.
	 */
	for (i = 0; i < ARRAY_SIZE(saved); i++) {
		unsigned int reg = i == 0 ? WL2866D_DISCHARGE_REG :
			(i <= 4 ? WL2866D_VSET_BASE + i - 1 :
			 WL2866D_ENABLE_REG);

		ret = regmap_read(chip->map, reg, &saved[i]);
		if (ret)
			return dev_err_probe(chip->dev, ret,
					     "failed to snapshot probe register %d\n", i);
	}

	/*
	 * Do not force output discharge on all four rails at probe. Register
	 * 0x02 requires bit 7 plus per-channel bits 0..3; enabling 0x8f here
	 * would discharge every output on every probe, regardless of board
	 * sequencing requirements. Leave the board's existing setting intact.
	 */

	for_each_available_child_of_node(client->dev.of_node, node) {
		ret = wl2866d_add_ldo(chip, node);
		if (ret) {
			of_node_put(node);
			wl2866d_restore_probe_state(chip, saved);
			return dev_err_probe(chip->dev, ret,
					     "regulator child registration failed; probe state restored\n");
		}
	}
	i2c_set_clientdata(client, chip);
	return 0;
}

static const struct of_device_id wl2866d_match[] = {
	{ .compatible = "willsemi,wl2866d1" },
	{ .compatible = "willsemi,wl2866d2" },
	{}
};
MODULE_DEVICE_TABLE(of, wl2866d_match);

static struct i2c_driver wl2866d_driver = {
	.driver = { .name = "wl2866d", .of_match_table = wl2866d_match },
	.probe = wl2866d_probe,
};
module_i2c_driver(wl2866d_driver);

MODULE_DESCRIPTION("Willsemi WL2866D regulator driver");
MODULE_LICENSE("GPL");
