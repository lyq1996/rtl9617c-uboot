// SPDX-License-Identifier: GPL-2.0-only
/*
 * Tianyi TYFCA1 (RTL9617C).
 *
 * Everything that can be shared - the boot policy, the environment, the lamps,
 * the packet memory hand-off - lives in board/realtek/common and
 * board/realtek/failsafe. What is left here is the board itself.
 *
 * The single GE jack hangs off the internal GPHYs (MDIO 1-4), so the NI needs
 * the same GPHY bring-up TYFZA1 uses. The panel's other jack is the external
 * 2.5G PHY on MDIO 7; U-Boot does not drive it, see
 * arch/arm/dts/rtl9617c-tianyi-tyfca1.dts.
 *
 * WIFI
 * ----
 * The board carries two PCIe WiFi 6 radios, an RTL8832C and an RTL8192X, and
 * the vendor DTB matches that: pcie0 (id 0) and pcie2 (id 2) are both "okay",
 * pcie1 (id 1) is the only disabled controller, and each of the two live ones
 * has its own per-device reset line in the gpio-reset node (pcie0_device on
 * bank 4 pin 9, pcie2_device on bank 4 pin 12). There is also a btn_wifi key
 * and a wifi-gpio on bank 3 pin 15, plus btn_wps with the LED_WPS_G lamp.
 *
 * The vendor's rtk_gpio_led table has no WLAN lamp, and that is not an
 * omission: the rtk_wifi6 driver drives the module LEDs itself through
 * /proc/net/rtk_wifi6/wlanN/led_config, so they never reach the SoC GPIO
 * table and there is nothing to add to the lamp array.
 *
 * None of this concerns U-Boot. The rtl9617c platform code in this tree has
 * no PCIe or WiFi support at all and never touches either bus, so the radios
 * stay as the reset left them until the OS probes them - but nothing here may
 * assume the bus is idle either.
 */
#include <config.h>
#include <init.h>
#include <stdio.h>
#include <asm/global_data.h>
#include <asm/io.h>
#include <asm/arch/registers.h>
#include <asm/arch/soc.h>
#include <rtk_board.h>
#ifdef CONFIG_RTK_WEB_FAILSAFE
#include <failsafe/failsafe.h>
#endif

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
	/* The GE jack uses an internal GPHY, exactly as on TYFZA1. */
	rtl9617c_gphy_init();

	return 0;
}

void board_preboot_os(void)
{
	rtk_board_preboot();
}

int board_late_init(void)
{
	rtk_board_late_env();
#ifdef CONFIG_RTK_WEB_FAILSAFE
	rtk_board_failsafe_spy();
#endif
	return 0;
}
