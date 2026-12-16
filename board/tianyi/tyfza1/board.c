// SPDX-License-Identifier: GPL-2.0-only
/*
 * Tianyi TYFZA1 (RTL9617CVW).
 *
 * Everything that can be shared - the boot policy, the environment, the lamps,
 * the packet memory hand-off - lives in board/tianyi/tyfza1/common.
 * What is left
 * here is the board itself: the DRAM banks it wires.
 */
#include <config.h>
#include <env.h>
#include <init.h>
#include <stdio.h>
#include <asm/global_data.h>
#include <asm/io.h>
#include <asm/arch/registers.h>
#include <asm/arch/soc.h>
#include <rtk_board.h>
#ifdef CONFIG_RTK_WEB_FAILSAFE
#include <failsafe/desc.h>
#include <failsafe/failsafe.h>
#endif
#include "hwrev.h"

#include <rtl9617c_gphy.h>
#include <rtl9617c_ni.h>
#include <linux/errno.h>

DECLARE_GLOBAL_DATA_PTR;

int board_init(void)
{
	rtl9617c_early_init();
#ifdef CONFIG_RTK_WEB_FAILSAFE
	rtk_board_reset_latch();
#endif
	/*
	 * The merged image configures all four internal GPHYs; the 2.5G
	 * board leaves its external RTL8221B port to the OS.
	 */
	rtl9617c_gphy_init();

	return 0;
}

void board_preboot_os(void)
{
	rtk_board_preboot();
}

int board_late_init(void)
{
#ifdef CONFIG_RTK_WEB_FAILSAFE
	const struct rtk_board_desc *desc;
	unsigned int strap;
#endif

	rtk_board_late_env();
#ifdef CONFIG_RTK_WEB_FAILSAFE
	desc = rtk_board_desc();
	strap = tyfza1_hwrev_strap();

	/*
	 * Leave the revision in the environment so the recovery page and a
	 * serial log can both be checked against the label on the board.
	 * The strap is ordered GPIO113:111, most significant bit first.
	 */
	printf("Hardware: %s (strap %u%u%u), reset GPIO %d %s\n",
	       tyfza1_hwrev_name(tyfza1_hwrev()),
	       (strap >> 2) & 1, (strap >> 1) & 1, strap & 1,
	       desc->reset_pin,
	       desc->reset_active_low ? "active low" : "active high");
	env_set("hw_variant", tyfza1_hwrev_name(tyfza1_hwrev()));
	rtk_board_failsafe_spy();
#endif
	return 0;
}
