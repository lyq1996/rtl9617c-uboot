// SPDX-License-Identifier: GPL-2.0+
/*
 * TYFCA1 flash layout.
 *
 * The shared platform code contains no volume name or device tree string:
 * everything product specific is here.
 *
 * The offsets below are the vendor's own, byte for byte. TYFCA1's stock
 * U-Boot environment spells them out (mtd1-env):
 *
 *   mtdparts=ca_spinand_flash:2048K(boot),256K@0x280000(env),
 *             256K@0x2C0000(env2),256K@0x300000(static_conf),
 *             251648K@0x340000(ubi_device)
 *
 * That is identical to TYFZA1's table, and 0x340000 + 0xf5c0000 = 0x10000000
 * fills the whole 256 MiB part.
 *
 * The vendor keeps ten volumes in ubi_device (ubi_Config, ubi_DTB0/1,
 * ubi_k0/1, ubi_r0/1, ubi_framework1/2, ubi_apps) with an A/B kernel and
 * rootfs. This U-Boot replaces that scheme with one FIT volume plus an overlay
 * volume, which is what the OpenWrt image expects. TYFCA1 has no ubi_fpga
 * volume (checked against the stock ubi_device dump), so CONFIG_RTK_FACTORY_SIZE
 * is 64 KiB rather than TYFZA1's 8 MiB - see configs/tianyi-tyfca1-2p5g_defconfig.
 */
#include <config.h>
#include <linux/kernel.h>
#include <rtk_board.h>
#ifdef CONFIG_RTK_WEB_FAILSAFE
#include <failsafe/recovery.h>
#endif

static const struct rtk_boot_layout tyfca1_boot = {
	.ubi_part = "ubi_device",
	.firmware_volume = "fit",
	.overlay_volume = "rootfs_data",
};

const struct rtk_boot_layout *rtk_boot_layout(void)
{
	return &tyfca1_boot;
}

#ifdef CONFIG_RTK_WEB_FAILSAFE
static const struct rtk_ubi_volume tyfca1_volumes[] = {
	{ "factory", RTK_VOL_DATA, CONFIG_RTK_FACTORY_SIZE, false },
	{ "fit", RTK_VOL_FIRMWARE, 0, true },
};

const struct rtk_recovery_layout *rtk_recovery_layout(void)
{
	static const struct rtk_recovery_layout layout = {
		.boot_mtd = "boot",
		.nand_dev = "nand0",
		.boot = &tyfca1_boot,
		.ubi_mtd = 4,
		.flash_size = 0x10000000,

		.volumes = tyfca1_volumes,
		.nr_volumes = ARRAY_SIZE(tyfca1_volumes),
	};

	return &layout;
}
#endif
