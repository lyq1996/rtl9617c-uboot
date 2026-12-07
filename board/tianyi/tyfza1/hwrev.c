// SPDX-License-Identifier: GPL-2.0-only
/*
 * TYFZA1 hardware revision straps.
 *
 * The v1.0.5 vendor boot environment reads GPIO113:111 and selects one of
 * two kernel DTBs:
 *
 *	gpio_val 0 -> conf-0, the "taurus" DTBs (FPGA downlink)
 *	gpio_val 1 -> conf-1, the "taurus-asic" DTBs (ASIC downlink)
 *
 * The environment builds gpio_val with active-low logic: a pin that reads
 * low adds its weight (GPIO113 = 4, GPIO112 = 2, GPIO111 = 1).  The ASIC
 * pattern is therefore the raw strap 110, i.e. only GPIO111 low.  The FPGA
 * pattern is everything else; the vendor environment only matches the ASIC
 * value explicitly and falls back to conf-0 for all other straps.
 *
 * 4GE and 2.5G are not encoded here: the same board revision is used for
 * both, and the external RTL8221B PHY is what tells the OS which one it is.
 * The form factor is fixed at build time for the U-Boot GPHY setup anyway.
 */
#include <config.h>
#include <linux/kernel.h>
#include <asm/arch/soc.h>

#include "hwrev.h"

#define TYFZA1_STRAP_FIRST_PIN	111	/* GPIO3_15 */
#define TYFZA1_STRAP_PINS	3
#define TYFZA1_STRAP_ASIC	0x6	/* GPIO113:111 = 110 */

static enum tyfza1_hwrev hwrev = TYFZA1_HWREV_FPGA;
static unsigned int strap;
static bool hwrev_valid;

static unsigned int tyfza1_read_strap(void)
{
	unsigned int i, value = 0;

	/*
	 * The pads are ordinary GPIO inputs once the mux and direction bits
	 * are set.  Nothing else on the board drives them, so sampling once
	 * is enough; the result is cached for the rest of the boot.
	 */
	for (i = 0; i < TYFZA1_STRAP_PINS; i++)
		rtl9617c_gpio_input(TYFZA1_STRAP_FIRST_PIN + i);

	for (i = 0; i < TYFZA1_STRAP_PINS; i++) {
		if (rtl9617c_gpio_get(TYFZA1_STRAP_FIRST_PIN + i))
			value |= BIT(i);
	}

	return value;
}

enum tyfza1_hwrev tyfza1_hwrev(void)
{
	if (hwrev_valid)
		return hwrev;

	strap = tyfza1_read_strap();
	/*
	 * Match the vendor environment: only the one ASIC pattern selects
	 * the ASIC DTBs.  Every other strap keeps the FPGA layout, which is
	 * also the safe choice for the reset key (GPIO 8 on both variants).
	 */
	hwrev = strap == TYFZA1_STRAP_ASIC ? TYFZA1_HWREV_ASIC :
					     TYFZA1_HWREV_FPGA;
	hwrev_valid = true;

	return hwrev;
}

unsigned int tyfza1_hwrev_strap(void)
{
	tyfza1_hwrev();

	return strap;
}

const char *tyfza1_hwrev_name(enum tyfza1_hwrev rev)
{
	return rev == TYFZA1_HWREV_ASIC ? "ASIC" : "FPGA";
}
