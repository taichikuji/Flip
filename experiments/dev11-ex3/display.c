// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Powkiddy V90 RGB565 framebuffer. TCON/DEBE setup and ST7789S command
 * sequence adapted from MiyooCFW st7789sfb.c (Steward Fu).
 */
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/dma-mapping.h>
#include <linux/fb.h>
#include <linux/gpio/consumer.h>
#include <linux/interrupt.h>
#include <linux/iopoll.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/reset.h>
#include "registers.h"

#define WIDTH 320
#define HEIGHT 240
#define LINE_BYTES (WIDTH * 2)
#define VRAM_BYTES PAGE_ALIGN(LINE_BYTES * HEIGHT)

struct flip_display {
	void __iomem *tcon;
	void __iomem *be;
	dma_addr_t phys;
	u32 palette[16];
};

static int panel_write(struct flip_display *lcd, bool data, u16 value)
{
	void __iomem *ctrl = lcd->tcon + TCON0_CPU_IF_REG;
	u32 val;
	int ret;

	writel(readl(ctrl) | BIT(0), ctrl);
	ret = readl_poll_timeout_atomic(ctrl, val, !(val & GENMASK(23, 22)), 1, 200);
	if (ret)
		return ret;
	val = (val & ~BIT(25)) | (data ? BIT(25) : 0);
	writel(val, ctrl);
	ret = readl_poll_timeout_atomic(ctrl, val, !(val & GENMASK(23, 22)), 1, 200);
	if (ret)
		return ret;
	/* CPU interface scatters the 16-bit value onto the LCD's data pins. */
	writel(((value & 0xfc00) << 8) | ((value & 0x0300) << 6) |
	       ((value & 0x00e0) << 5) | ((value & 0x001f) << 3),
	       lcd->tcon + TCON0_CPU_WR_REG);
	return 0;
}

static int panel_init(struct flip_display *lcd, struct gpio_desc *reset)
{
	static const struct {
		u8 cmd, len, data[5], delay_ms;
	} seq[] = {
		{0x11, 0, {}, 250},
		{0x36, 1, {0xb0}},
		/* COLMOD: reset defaults to 18 bpp, but DEBE sends RGB565. */
		{0x3a, 1, {0x05}},
		{0x2a, 4, {0, 0, 1, 0x3f}},
		{0x2b, 4, {0, 0, 0, 0xef}},
		{0xb2, 5, {9, 10, 0, 0x33, 0x33}},
		/* INVON restores the panel polarity without changing RGB565 data. */
		{0x21, 0},
		{0xc6, 1, {3}, 50},
		{0x29, 0, {}, 50},
		{0x2c, 0, {}, 100},
	};
	unsigned int i, j;
	int ret;

	gpiod_set_value_cansleep(reset, 1);
	msleep(150);
	gpiod_set_value_cansleep(reset, 0);
	msleep(150);
	for (i = 0; i < ARRAY_SIZE(seq); i++) {
		ret = panel_write(lcd, false, seq[i].cmd);
		if (ret)
			return ret;
		for (j = 0; j < seq[i].len; j++) {
			ret = panel_write(lcd, true, seq[i].data[j]);
			if (ret)
				return ret;
		}
		if (seq[i].delay_ms)
			msleep(seq[i].delay_ms);
	}
	return 0;
}

static irqreturn_t flip_vblank(int irq, void *arg)
{
	struct flip_display *lcd = arg;
	u32 status = readl(lcd->tcon + TCON_INT_REG0);

	if (!(status & BIT(15)))
		return IRQ_NONE;
	if (!panel_write(lcd, false, 0x2c))
		writel(BIT(1) | BIT(0), lcd->be + DEBE_REGBUFF_CTRL_REG);
	writel(status & ~BIT(15), lcd->tcon + TCON_INT_REG0);
	return IRQ_HANDLED;
}

static void flip_display_stop(void *arg)
{
	struct flip_display *lcd = arg;

	writel(0, lcd->tcon + TCON_INT_REG0);
	writel(0, lcd->tcon + TCON_CTRL_REG);
	writel(0, lcd->be + DEBE_MODE_CTRL_REG);
}

static int flip_fb_mmap(struct fb_info *info, struct vm_area_struct *vma)
{
	struct flip_display *lcd = info->par;

	return dma_mmap_coherent(info->device, vma, info->screen_buffer,
				 lcd->phys, VRAM_BYTES);
}

static int flip_setcolreg(unsigned int reg, unsigned int red, unsigned int green,
			  unsigned int blue, unsigned int transp, struct fb_info *info)
{
	struct flip_display *lcd = info->par;

	if (reg >= ARRAY_SIZE(lcd->palette))
		return -EINVAL;
	lcd->palette[reg] = ((red >> 11) << 11) | ((green >> 10) << 5) | (blue >> 11);
	return 0;
}

static const struct fb_ops flip_fb_ops = {
	.owner = THIS_MODULE,
	__FB_DEFAULT_DMAMEM_OPS_RDWR,
	__FB_DEFAULT_DMAMEM_OPS_DRAW,
	.fb_mmap = flip_fb_mmap,
	.fb_setcolreg = flip_setcolreg,
};

static void flip_fb_release(void *arg)
{
	framebuffer_release(arg);
}

static void flip_fb_unregister(void *arg)
{
	unregister_framebuffer(arg);
}

static int flip_display_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct clk_bulk_data *clks;
	struct gpio_desc *reset;
	struct flip_display *lcd;
	struct reset_control *rst;
	struct fb_info *info;
	struct clk *tcon_clk;
	u32 size = ((HEIGHT - 1) << 16) | (WIDTH - 1);
	int ret, irq;

	tcon_clk = devm_clk_get(dev, "tcon");
	if (IS_ERR(tcon_clk))
		return PTR_ERR(tcon_clk);
	/* The original driver used PLL video 54 MHz, TCON divide-by-six. */
	ret = clk_set_rate(tcon_clk, 54000000);
	if (ret)
		return dev_err_probe(dev, ret, "setting TCON clock\n");
	ret = devm_clk_bulk_get_all_enabled(dev, &clks);
	if (ret < 0)
		return ret;
	rst = devm_reset_control_array_get_exclusive(dev);
	if (IS_ERR(rst))
		return PTR_ERR(rst);
	ret = reset_control_deassert(rst);
	if (ret)
		return ret;

	reset = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(reset))
		return PTR_ERR(reset);
	info = framebuffer_alloc(sizeof(*lcd), dev);
	if (!info)
		return -ENOMEM;
	ret = devm_add_action_or_reset(dev, flip_fb_release, info);
	if (ret)
		return ret;
	lcd = info->par;
	lcd->tcon = devm_platform_ioremap_resource(pdev, 0);
	if (IS_ERR(lcd->tcon))
		return PTR_ERR(lcd->tcon);
	lcd->be = devm_platform_ioremap_resource(pdev, 1);
	if (IS_ERR(lcd->be))
		return PTR_ERR(lcd->be);
	ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(32));
	if (ret)
		return ret;
	info->screen_buffer = dmam_alloc_coherent(dev, VRAM_BYTES, &lcd->phys, GFP_KERNEL);
	if (!info->screen_buffer)
		return -ENOMEM;
	memset(info->screen_buffer, 0, VRAM_BYTES);
	ret = devm_add_action_or_reset(dev, flip_display_stop, lcd);
	if (ret)
		return ret;

	writel(0, lcd->tcon + TCON_CTRL_REG);
	writel(0, lcd->tcon + TCON_INT_REG0);
	writel(0, lcd->be + DEBE_MODE_CTRL_REG);
	writel(size, lcd->be + DEBE_DISP_SIZE_REG);
	writel(size, lcd->be + DEBE_LAY0_SIZE_REG);
	writel(WIDTH << 4, lcd->be + DEBE_LAY0_LINEWIDTH_REG);
	writel((u32)lcd->phys << 3, lcd->be + DEBE_LAY0_FB_ADDR_REG);
	writel((u32)lcd->phys >> 29, lcd->be + DEBE_LAY0_FB_HI_ADDR_REG);
	writel(5 << 8, lcd->be + DEBE_LAY0_ATT_CTRL_REG1);
	writel(BIT(8) | BIT(1) | BIT(0), lcd->be + DEBE_MODE_CTRL_REG);
	writel(BIT(1) | BIT(0), lcd->be + DEBE_REGBUFF_CTRL_REG);

	/* The original link uses an 8080-style parallel bus, not SPI. */
	writel(BIT(31) | (17 << 4) | BIT(24), lcd->tcon + TCON0_CTRL_REG);
	writel((0xf << 28) | 6, lcd->tcon + TCON_CLK_CTRL_REG);
	writel((4 << 29) | BIT(26), lcd->tcon + TCON0_CPU_IF_REG);
	writel(BIT(28), lcd->tcon + TCON0_IO_CTRL_REG0);
	writel(((WIDTH - 1) << 16) | (HEIGHT - 1), lcd->tcon + TCON0_BASIC_TIMING_REG0);
	writel(((WIDTH + 16) << 16) | 8, lcd->tcon + TCON0_BASIC_TIMING_REG1);
	writel(((HEIGHT + 17) * 2 << 16) | 8, lcd->tcon + TCON0_BASIC_TIMING_REG2);
	writel((1 << 16) | 1, lcd->tcon + TCON0_BASIC_TIMING_REG3);
	writel(0, lcd->tcon + TCON0_HV_TIMING_REG);
	writel(0, lcd->tcon + TCON0_IO_CTRL_REG1);
	writel(~0U, lcd->tcon + TCON1_IO_CTRL_REG1);
	writel(BIT(31), lcd->tcon + TCON_CTRL_REG);

	ret = panel_init(lcd, reset);
	if (ret)
		return dev_err_probe(dev, ret, "ST7789S panel did not respond\n");
	irq = platform_get_irq(pdev, 0);
	if (irq < 0)
		return irq;
	ret = devm_request_irq(dev, irq, flip_vblank, 0, dev_name(dev), lcd);
	if (ret)
		return ret;

	info->fix = (struct fb_fix_screeninfo) {
		.id = "Flip V90", .smem_start = lcd->phys, .smem_len = VRAM_BYTES,
		.type = FB_TYPE_PACKED_PIXELS, .visual = FB_VISUAL_TRUECOLOR,
		.line_length = LINE_BYTES,
	};
	info->var = (struct fb_var_screeninfo) {
		.xres = WIDTH, .yres = HEIGHT, .xres_virtual = WIDTH, .yres_virtual = HEIGHT,
		.bits_per_pixel = 16, .red = {11, 5, 0}, .green = {5, 6, 0}, .blue = {0, 5, 0},
		.height = -1, .width = -1,
	};
	info->screen_size = VRAM_BYTES;
	info->pseudo_palette = lcd->palette;
	info->fbops = &flip_fb_ops;
	info->flags = FBINFO_VIRTFB;
	ret = register_framebuffer(info);
	if (ret)
		return ret;
	ret = devm_add_action_or_reset(dev, flip_fb_unregister, info);
	if (ret)
		return ret;

	writel(readl(lcd->tcon + TCON0_CPU_IF_REG) | BIT(28), lcd->tcon + TCON0_CPU_IF_REG);
	writel(BIT(31), lcd->tcon + TCON_INT_REG0);
	return 0;
}

static const struct of_device_id flip_display_ids[] = {
	{ .compatible = "flip,v90-display" }, {}
};

static struct platform_driver flip_display_driver = {
	.probe = flip_display_probe,
	.driver = { .name = "flip-v90-display", .of_match_table = flip_display_ids },
};
builtin_platform_driver(flip_display_driver);
