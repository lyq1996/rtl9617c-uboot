// SPDX-License-Identifier: GPL-2.0+
#include <config.h>
#include <cpu_func.h>
#include <stdio.h>
#include <time.h>
#include <asm/io.h>
#include <asm/unaligned.h>
#include <asm/arch/registers.h>
#include <linux/arm-smccc.h>
#include <linux/bitops.h>
#include <linux/delay.h>
#include <linux/kernel.h>
#include <linux/mii.h>
#include <linux/string.h>
#include <linux/types.h>
#include <rtl9617c_gphy.h>

#include "rtl9617c_gphy_patches.h"

#define RTL9617C_GPHY_BASE		0xf4600000UL
#define RTL9617C_GPHY_PORTS		4
#define RTL9617C_PAGE_SELECT		0x1f
#define RTL9617C_SRAM_ADDR		0x1b
#define RTL9617C_SRAM_DATA		0x1c
#define RTL9617C_WRAP_CTRL12		0xf4700030
#define RTL9617C_WRAP_CTRL13		0xf4700034
#define RTL9617C_WRAP_PATCH_DONE	BIT(12)
#define RTL9617C_WRAP_OCP_TIMEOUT	(0xffU << 24)
#define RTL9617C_OCP_SRAM_ADDR		0xa436
#define RTL9617C_OCP_SRAM_DATA		0xa438
#define RTL9617C_VPATCH_POLL_MS		1000
#define RTL9617C_OTP_SMC		0x82000a0cUL
#define RTL9617C_OTP_SIZE		1024
#define RTL9617C_OTP_BASE_OFF		0x300
#define RTL9617C_OTP_PARAM_OFF		(RTL9617C_OTP_BASE_OFF + 0x80)
#define RTL9617C_OTP_PATCH_OFF		(RTL9617C_OTP_BASE_OFF + 0x84)
#define RTL9617C_OTP_CALIB_OFF		(RTL9617C_OTP_BASE_OFF + 0x94)

#define RTL9617C_EFUSE_PARAM_SW_PATCH	BIT(0)
#define RTL9617C_EFUSE_PARAM_RC_L	BIT(16)
#define RTL9617C_EFUSE_PARAM_RC_S	BIT(17)
#define RTL9617C_EFUSE_PARAM_R		BIT(18)
#define RTL9617C_EFUSE_PARAM_AMP		BIT(19)
#define RTL9617C_EFUSE_PARAM_500M	BIT(20)

struct rtl9617c_gphy_efuse_port {
	u16 rc_s;
	u16 amp;
	u16 rc_l;
	u16 r;
};

struct rtl9617c_gphy_efuse {
	bool valid;
	u32 param;
	struct rtl9617c_gphy_efuse_port ports[RTL9617C_GPHY_PORTS];
	u16 r_cal_msb;
};

static u8 gphy_otp[RTL9617C_OTP_SIZE] __aligned(64);
static struct rtl9617c_gphy_efuse gphy_efuse;

static u16 gphy_read(u8 addr, u8 reg)
{
	return readl(RTL9617C_GPHY_BASE + ((unsigned long)addr << 7) +
		     ((unsigned long)reg << 2)) & 0xffff;
}

static void gphy_write(u8 addr, u8 reg, u16 val)
{
	writel(val, RTL9617C_GPHY_BASE + ((unsigned long)addr << 7) +
		    ((unsigned long)reg << 2));
	udelay(1000);
}

static void gphy_bus_modify(u8 addr, u8 reg, u16 mask, u16 set)
{
	u16 val = gphy_read(addr, reg);

	gphy_write(addr, reg, (val & ~mask) | set);
}

static u16 gphy_bus_read_paged(u8 addr, u16 page, u8 reg)
{
	u16 val;

	gphy_write(addr, RTL9617C_PAGE_SELECT, page);
	val = gphy_read(addr, reg);
	gphy_write(addr, RTL9617C_PAGE_SELECT, 0);

	return val;
}

static void gphy_bus_write_paged(u8 addr, u16 page, u8 reg, u16 val)
{
	gphy_write(addr, RTL9617C_PAGE_SELECT, page);
	gphy_write(addr, reg, val);
	gphy_write(addr, RTL9617C_PAGE_SELECT, 0);
}

static void gphy_bus_modify_paged(u8 addr, u16 page, u8 reg, u16 mask, u16 set)
{
	u16 val;

	gphy_write(addr, RTL9617C_PAGE_SELECT, page);
	val = gphy_read(addr, reg);
	gphy_write(addr, reg, (val & ~mask) | set);
	gphy_write(addr, RTL9617C_PAGE_SELECT, 0);
}

static void gphy_bus_write_sram(u8 addr, u16 sram_addr, u16 val)
{
	gphy_write(addr, RTL9617C_PAGE_SELECT, 0x0a43);
	gphy_write(addr, RTL9617C_SRAM_ADDR, sram_addr);
	gphy_write(addr, RTL9617C_SRAM_DATA, val);
	gphy_write(addr, RTL9617C_PAGE_SELECT, 0);
}

static void gphy_load_otp(void)
{
	struct arm_smccc_res res;
	u32 param;
	unsigned int i;

	memset(&gphy_efuse, 0, sizeof(gphy_efuse));
	flush_dcache_range((unsigned long)gphy_otp,
			   (unsigned long)gphy_otp + sizeof(gphy_otp));
	arm_smccc_smc(RTL9617C_OTP_SMC, 0, 0,
		      (unsigned long)virt_to_phys(gphy_otp), 0, 0, 0, 0, &res);
	invalidate_dcache_range((unsigned long)gphy_otp,
				(unsigned long)gphy_otp + sizeof(gphy_otp));
	if (res.a0) {
		printf("GPHY: OTP read failed (0x%lx)\n", res.a0);
		return;
	}

	param = get_unaligned_le32(gphy_otp + RTL9617C_OTP_PARAM_OFF);
	gphy_efuse.param = param;
	gphy_efuse.valid = true;
	gphy_efuse.r_cal_msb = get_unaligned_le16(gphy_otp +
						  RTL9617C_OTP_PATCH_OFF + 14);
	for (i = 0; i < RTL9617C_GPHY_PORTS; i++) {
		const u8 *p = gphy_otp + RTL9617C_OTP_CALIB_OFF + i * 8;

		gphy_efuse.ports[i].rc_s = get_unaligned_le16(p);
		gphy_efuse.ports[i].amp = get_unaligned_le16(p + 2);
		gphy_efuse.ports[i].rc_l = get_unaligned_le16(p + 4);
		gphy_efuse.ports[i].r = get_unaligned_le16(p + 6);
	}

	printf("GPHY: OTP calibration enabled (param=0x%08x)\n", param);
}

static void gphy_apply_efuse(u8 addr, int slot)
{
	const struct rtl9617c_gphy_efuse *ef = &gphy_efuse;
	const struct rtl9617c_gphy_efuse_port *pe;
	u32 param = ef->param;

	if (!ef->valid || (param & RTL9617C_EFUSE_PARAM_SW_PATCH) ||
	    slot < 0 || slot >= RTL9617C_GPHY_PORTS)
		return;

	pe = &ef->ports[slot];

	if (param & RTL9617C_EFUSE_PARAM_RC_L) {
		gphy_bus_write_paged(addr, 0x0bcd, 22, pe->rc_l);
		gphy_bus_write_paged(addr, 0x0bcd, 23, pe->rc_l);
		gphy_bus_write_sram(addr, 0x8330, pe->rc_l);
	}

	if (param & RTL9617C_EFUSE_PARAM_RC_S)
		gphy_bus_write_sram(addr, 0x8332, pe->rc_s);

	if (param & RTL9617C_EFUSE_PARAM_R) {
		u16 r = pe->r;
		u16 msb = ef->r_cal_msb >> (slot * 4);
		u16 r0 = (r & 0xfU) | (((msb >> 0) & 0x1U) << 4);
		u16 r1 = ((r >> 4) & 0xfU) | (((msb >> 1) & 0x1U) << 4);
		u16 r2 = ((r >> 8) & 0xfU) | (((msb >> 2) & 0x1U) << 4);
		u16 r3 = ((r >> 12) & 0xfU) | (((msb >> 3) & 0x1U) << 4);
		u16 v0 = (r1 << 8) | r0;
		u16 v1 = (r3 << 8) | r2;

		gphy_bus_write_paged(addr, 0x0bcf, 21, v0);
		gphy_bus_write_paged(addr, 0x0bcf, 20, v1);
		gphy_bus_write_paged(addr, 0x0bcf, 19, v0);
		gphy_bus_write_paged(addr, 0x0bcf, 18, v1);
	}

	if (param & RTL9617C_EFUSE_PARAM_AMP)
		gphy_bus_write_paged(addr, 0x0bca, 22, pe->amp);

	gphy_bus_modify_paged(addr, 0x0a4a, 17, BIT(8),
			      (param & RTL9617C_EFUSE_PARAM_500M) ? 0 : BIT(8));
}

static unsigned int gphy_apply_voltage_patch(const u8 addrs[RTL9617C_GPHY_PORTS])
{
	unsigned int patched = 0;
	unsigned int i, j;

	for (i = 0; i < RTL9617C_GPHY_PORTS; i++) {
		u8 addr = addrs[i];
		unsigned long start;
		bool ready = false;
		u16 val = 0;

		gphy_bus_modify_paged(addr, 0x0b82, 16, 0, BIT(4));
		start = get_timer(0);
		do {
			val = gphy_bus_read_paged(addr, 0x0b80, 16);
			if (val & BIT(6)) {
				ready = true;
				break;
			}
			udelay(1000);
		} while (get_timer(start) < RTL9617C_VPATCH_POLL_MS);

		if (!ready) {
			printf("GPHY addr %u: voltage patch start timeout (0xb800=0x%04x)\n",
			       addr, val);
			gphy_bus_modify_paged(addr, 0x0b82, 16, BIT(4), 0);
			continue;
		}

		gphy_write(addr, RTL9617C_PAGE_SELECT, 0x0a43);
		gphy_write(addr, RTL9617C_SRAM_ADDR, 0x802b);
		gphy_write(addr, RTL9617C_SRAM_DATA, 0x6701);
		gphy_write(addr, RTL9617C_SRAM_ADDR, 0xb820);
		gphy_write(addr, RTL9617C_SRAM_DATA, 0x0090);

		for (j = 0; j < ARRAY_SIZE(rtl9617c_gphy_vpatch_rev_b); j++) {
			u16 ocp = rtl9617c_gphy_vpatch_rev_b[j].ocp;
			u16 v = rtl9617c_gphy_vpatch_rev_b[j].val;

			if (ocp == RTL9617C_OCP_SRAM_ADDR)
				gphy_write(addr, RTL9617C_SRAM_ADDR, v);
			else if (ocp == RTL9617C_OCP_SRAM_DATA)
				gphy_write(addr, RTL9617C_SRAM_DATA, v);
		}
		gphy_write(addr, RTL9617C_PAGE_SELECT, 0);

		gphy_bus_modify_paged(addr, 0x0a43, 17, BIT(6), 0);
		gphy_bus_modify_paged(addr, 0x0b82, 16, BIT(4) | BIT(7), 0);

		ready = false;
		start = get_timer(0);
		do {
			val = gphy_bus_read_paged(addr, 0x0b80, 16);
			if (!(val & BIT(6))) {
				ready = true;
				break;
			}
			udelay(1000);
		} while (get_timer(start) < RTL9617C_VPATCH_POLL_MS);

		if (!ready) {
			printf("GPHY addr %u: voltage patch end timeout (0xb800=0x%04x)\n",
			       addr, val);
			continue;
		}

		patched++;
	}

	return patched;
}

static bool gphy_is_rev_a(void)
{
	u32 id = readl(GLOBAL_JTAG_ID);

	return ((id >> 28) & 0xf) == 0;
}

void rtl9617c_gphy_init(void)
{
	const struct rtl9617c_gphy_patch_entry *tbl;
	u8 addrs[RTL9617C_GPHY_PORTS] = { 1, 2, 3, 4 };
	unsigned int vpatched = 0;
	unsigned int len, i;
	u32 wrap12, wrap13;
	bool rev_a;

	gphy_load_otp();

	wrap12 = readl(RTL9617C_WRAP_CTRL12);
	writel(wrap12 | RTL9617C_WRAP_OCP_TIMEOUT, RTL9617C_WRAP_CTRL12);

	wrap13 = readl(RTL9617C_WRAP_CTRL13);
	if (wrap13 & RTL9617C_WRAP_PATCH_DONE) {
		for (i = 0; i < RTL9617C_GPHY_PORTS; i++) {
			gphy_bus_write_paged(addrs[i], 0x0a40, 16, 0x1940);
			gphy_bus_write_paged(addrs[i], 0x0c41, 20, 0x0001);
			if (i < RTL9617C_GPHY_PORTS - 1)
				udelay(1000);
			else
				mdelay(10);
		}
	}

	for (i = 0; i < RTL9617C_GPHY_PORTS; i++)
		gphy_apply_efuse(addrs[i], i);

	rev_a = gphy_is_rev_a();
	tbl = rev_a ? rtl9617c_gphy_patch_rev_a : rtl9617c_gphy_patch_rev_b;
	len = rev_a ? ARRAY_SIZE(rtl9617c_gphy_patch_rev_a) :
		      ARRAY_SIZE(rtl9617c_gphy_patch_rev_b);

	for (i = 0; i < len; i++) {
		unsigned int idx = tbl[i].port;

		if (idx < 1)
			idx = 1;
		if (idx > RTL9617C_GPHY_PORTS)
			idx = RTL9617C_GPHY_PORTS;
		gphy_bus_write_paged(addrs[idx - 1], tbl[i].page, tbl[i].reg,
				     tbl[i].val);
	}

	writel(wrap13 | RTL9617C_WRAP_PATCH_DONE, RTL9617C_WRAP_CTRL13);

	for (i = 0; i < RTL9617C_GPHY_PORTS; i++)
		gphy_bus_modify(addrs[i], MII_BMCR, BMCR_PDOWN, 0);

	if (!rev_a)
		vpatched = gphy_apply_voltage_patch(addrs);

	for (i = 0; i < RTL9617C_GPHY_PORTS; i++)
		gphy_bus_modify(addrs[i], MII_BMCR, 0, BMCR_PDOWN);

	for (i = 0; i < RTL9617C_GPHY_PORTS; i++) {
		gphy_bus_modify(addrs[i], MII_BMCR, BMCR_PDOWN, 0);
		udelay(1000);
		gphy_bus_modify_paged(addrs[i], 0x0a43, 24, BIT(7), 0);
		gphy_write(addrs[i], RTL9617C_PAGE_SELECT, 0);
	}

	printf("GPHY: patched (%s, %u entries, vpatch %u/4)\n",
	       rev_a ? "revA" : "revB", len, vpatched);
}
