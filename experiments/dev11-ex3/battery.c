// SPDX-License-Identifier: GPL-2.0-or-later
/* V90 LRADC voltage calibration from the MiyooCFW battery driver. */
#include <linux/io.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>

static int flip_battery_read(struct power_supply *psy, enum power_supply_property prop,
			     union power_supply_propval *val)
{
	void __iomem *adc = power_supply_get_drvdata(psy);

	if (prop == POWER_SUPPLY_PROP_STATUS)
		val->intval = POWER_SUPPLY_STATUS_UNKNOWN;
	else if (prop == POWER_SUPPLY_PROP_VOLTAGE_NOW)
		/* Preserve the millivolt ABI used by Flip's battery bars. */
		val->intval = readl(adc + 0x0c) * 90;
	else
		return -EINVAL;
	return 0;
}

static const enum power_supply_property flip_battery_properties[] = {
	POWER_SUPPLY_PROP_VOLTAGE_NOW, POWER_SUPPLY_PROP_STATUS,
};
static const struct power_supply_desc flip_battery_supply = {
	.name = "miyoo-battery", .type = POWER_SUPPLY_TYPE_BATTERY,
	.properties = flip_battery_properties, .num_properties = ARRAY_SIZE(flip_battery_properties),
	.get_property = flip_battery_read,
};
static int flip_battery_probe(struct platform_device *pdev)
{
	struct power_supply_config cfg = {};
	void __iomem *adc = devm_platform_ioremap_resource(pdev, 0);
	struct power_supply *psy;

	if (IS_ERR(adc))
		return PTR_ERR(adc);
	writel(readl(adc) | BIT(0), adc);
	cfg.drv_data = adc;
	psy = devm_power_supply_register(&pdev->dev, &flip_battery_supply, &cfg);
	return PTR_ERR_OR_ZERO(psy);
}
static const struct of_device_id flip_battery_ids[] = {
	{ .compatible = "flip,v90-battery" }, {}
};
static struct platform_driver flip_battery_driver = {
	.probe = flip_battery_probe,
	.driver = { .name = "flip-v90-battery", .of_match_table = flip_battery_ids },
};
builtin_platform_driver(flip_battery_driver);
