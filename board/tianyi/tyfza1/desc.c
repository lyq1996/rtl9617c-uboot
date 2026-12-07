// SPDX-License-Identifier: GPL-2.0+
/*
 * Tianyi TYFZA1 board description.
 *
 * One image serves both the 4GE and the 2.5G board; the only runtime
 * board variant is the downlink platform, detected from the GPIO113:111
 * straps in hwrev.c.  The lamp tables follow that platform:
 *
 *   FPGA  LAN1..4 = gpio 11, 12, 3, 4   (11/12 active high, 3/4 active low)
 *         power  = gpio 70 active low
 *   ASIC  LAN1..4 = gpio 4, 3, 1, 0     (all active low)
 *         power  = gpio 11 active high
 *
 * Both layouts keep the reset key on gpio 8 active low.  That is what the
 * v1.0.4 "taurus" DTB and both v1.0.5 DTBs (fdt@0 and fdt@1) describe,
 * and the existing 4GE port uses the same pin.  The reset fields stay per
 * variant so a future revision can override them without touching the
 * common recovery code.
 */
#include <config.h>
#include <linux/kernel.h>
#include <failsafe/desc.h>

#include "hwrev.h"

static const struct rtk_led tyfza1_fpga_lamps[] = {
	{ .pin = 11 },
	{ .pin = 12 },
	{ .pin = 3, .active_low = true },
	{ .pin = 4, .active_low = true },
};

static const struct rtk_board_variant tyfza1_fpga_variant = {
	.lamp = tyfza1_fpga_lamps,
	.nr_lamps = ARRAY_SIZE(tyfza1_fpga_lamps),
	.pwr = { .pin = 70, .active_low = true },
	.ports = "4×LAN (FPGA)",
};

static const struct rtk_board_desc tyfza1_fpga_desc = {
	.name = "Tianyi TYFZA1",
	.version = "2026.07",
	.variant = &tyfza1_fpga_variant,
	.reset_pin = 8,
	.reset_active_low = true,
};

static const struct rtk_led tyfza1_asic_lamps[] = {
	{ .pin = 4, .active_low = true },
	{ .pin = 3, .active_low = true },
	{ .pin = 1, .active_low = true },
	{ .pin = 0, .active_low = true },
};

static const struct rtk_board_variant tyfza1_asic_variant = {
	.lamp = tyfza1_asic_lamps,
	.nr_lamps = ARRAY_SIZE(tyfza1_asic_lamps),
	.pwr = { .pin = 11 },
	.ports = "4×LAN (ASIC)",
};

static const struct rtk_board_desc tyfza1_asic_desc = {
	.name = "Tianyi TYFZA1",
	.version = "2026.07",
	.variant = &tyfza1_asic_variant,
	.reset_pin = 8,
	.reset_active_low = true,
};

const struct rtk_board_desc *rtk_board_desc(void)
{
	if (tyfza1_hwrev() == TYFZA1_HWREV_ASIC)
		return &tyfza1_asic_desc;

	/* Every non-ASIC strap keeps the FPGA layout. */
	return &tyfza1_fpga_desc;
}
