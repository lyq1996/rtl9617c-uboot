// SPDX-License-Identifier: GPL-2.0-only
/*
 * Boot and recovery entry, shared by every board on this platform.
 *
 * The environment a board starts from is compiled in and identical everywhere:
 * one boot command and, when the web failsafe is built in, one recovery
 * command. Nothing in the boot path depends on a value left in NAND by a
 * previous firmware, so a board with erased or unreadable environment still
 * boots.
 */
#include <asm/global_data.h>
#include <config.h>
#include <command.h>
#include <env.h>
#include <event.h>
#include <fdt_support.h>
#include <image.h>
#include <mtd.h>
#include <rtk_board.h>
#ifdef CONFIG_RTK_WEB_FAILSAFE
#include <failsafe/failsafe.h>
#include <failsafe/led.h>
#endif
#include <ubi_uboot.h>
#include <asm/arch/soc.h>
#include <linux/err.h>
#include <linux/libfdt.h>
#include <linux/string.h>
#include <stdint.h>

DECLARE_GLOBAL_DATA_PTR;

static int rtk_board_env_init(void)
{
	bool repair;

	env_set("mtdids", NULL);

	repair = gd->env_valid == ENV_INVALID ||
		 ((gd->flags & GD_FLG_ENV_READY) && !env_get("bootcmd"));
	if (repair) {
		env_set_default(NULL, 0);
		if (env_save())
			printf("Environment save failed; using built-in defaults.\n");
	}

	return 0;
}

void rtk_board_late_env(void)
{
	rtk_board_env_init();
}

void rtk_board_preboot(void)
{
#ifdef CONFIG_RTK_WEB_FAILSAFE
	/* Hand the status lamps back before the OS takes over. */
	rtk_board_leds(RTK_LEDS_OFF);
#endif
	rtl9617c_ni_stop_all();
	rtl9617c_xram_restore();
}

static u64 fdt_read_cells(const fdt32_t *cells, int ncells)
{
	u64 val = fdt32_to_cpu(cells[0]);

	if (ncells == 2)
		val = (val << 32) | fdt32_to_cpu(cells[1]);

	return val;
}

static void fdt_write_cells(fdt32_t *cells, int ncells, u64 val)
{
	if (ncells == 2) {
		cells[0] = cpu_to_fdt32((u32)(val >> 32));
		cells[1] = cpu_to_fdt32((u32)val);
	} else {
		cells[0] = cpu_to_fdt32((u32)val);
	}
}

/*
 * Keep Linux's ubi_device partition size synchronized with U-Boot's actual
 * probed SPI-NAND layout (for example when a board is upgraded from a 256 MiB
 * chip to a 512 MiB Winbond W25N04KVZEIR). On stock 256 MiB flashes the size
 * already matches and the FDT is left untouched.
 */
int ft_board_setup(void *blob, struct bd_info *bd)
{
	const struct rtk_boot_layout *l = rtk_boot_layout();
	struct mtd_info *mtd;
	int parts, node;

	if (!l || !l->ubi_part)
		return 0;

	mtd_probe_devices();
	mtd = get_mtd_device_nm(l->ubi_part);
	if (IS_ERR(mtd))
		return 0;
	if (!mtd_is_partition(mtd))
		goto out;

	for (parts = fdt_node_offset_by_compatible(blob, -1, "fixed-partitions");
	     parts >= 0;
	     parts = fdt_node_offset_by_compatible(blob, parts, "fixed-partitions")) {
		int ac = fdt_address_cells(blob, parts);
		int sc = fdt_size_cells(blob, parts);

		if (ac < 1 || ac > 2 || sc < 1 || sc > 2)
			continue;

		fdt_for_each_subnode(node, blob, parts) {
			const char *label = fdt_getprop(blob, node, "label", NULL);
			const fdt32_t *reg;
			fdt32_t new_reg[4];
			u64 off, sz;
			int len, ret;

			if (!label || strcmp(label, l->ubi_part))
				continue;

			reg = fdt_getprop(blob, node, "reg", &len);
			if (!reg || len != (ac + sc) * (int)sizeof(fdt32_t))
				continue;

			off = fdt_read_cells(reg, ac);
			if (off != mtd->offset)
				continue;

			sz = fdt_read_cells(reg + ac, sc);
			if (sz == mtd->size)
				goto out;

			if (sc == 1 && mtd->size > UINT32_MAX) {
				printf("FDT: %s size 0x%llx exceeds 32-bit #size-cells\n",
				       l->ubi_part, (unsigned long long)mtd->size);
				goto out;
			}

			fdt_write_cells(new_reg, ac, off);
			fdt_write_cells(new_reg + ac, sc, mtd->size);
			ret = fdt_setprop_inplace(blob, node, "reg", new_reg, len);
			if (ret)
				printf("FDT: failed to resize %s (%d)\n",
				       l->ubi_part, ret);
			else
				printf("FDT: %s resized 0x%llx -> 0x%llx\n",
				       l->ubi_part, (unsigned long long)sz,
				       (unsigned long long)mtd->size);
			goto out;
		}
	}

out:
	put_mtd_device(mtd);
	return 0;
}

static int rtk_boot_system(void)
{
	const struct rtk_boot_layout *l = rtk_boot_layout();
	ulong address = env_get_ulong("unzip_src", 16, CONFIG_SYS_LOAD_ADDR);

	if (ubi_part((char *)l->ubi_part, NULL))
		return CMD_RET_FAILURE;
	if (ubi_volume_read((char *)l->firmware_volume, (char *)address, 0, 0)) {
		printf("No system image in %s.\n", l->firmware_volume);
		return CMD_RET_FAILURE;
	}
	if (fit_check_format((const void *)address, IMAGE_SIZE_INVAL)) {
		printf("Invalid system image in %s.\n", l->firmware_volume);
		return CMD_RET_FAILURE;
	}
	if (l->overlay_volume && !ubi_volume_exists(l->overlay_volume)) {
		ulong max = env_get_ulong("rootfs_data_max", 0, 0);

		if ((!max || ubi_volume_create(l->overlay_volume, max, true)) &&
		    ubi_volume_create(l->overlay_volume, 0, true))
			printf("No overlay volume; the system stays read-only.\n");
	}

	env_set_hex("unzip_src", address);

	return run_commandf("bootm 0x%lx", address);
}

static int do_rtk_boot(struct cmd_tbl *cmdtp, int flag, int argc,
		       char *const argv[])
{
	int ret;

	ret = rtk_boot_system();
	if (ret) {
		printf("System boot failed (%d);\n",
		       ret);
#ifdef CONFIG_RTK_WEB_FAILSAFE
		printf("Starting the recovery service\n");
		ret = rtk_start_failsafe();
#endif
	}

	return ret;
}

U_BOOT_CMD(rtk_boot, 1, 0, do_rtk_boot,
	   "boot the system from the firmware volume", "");
