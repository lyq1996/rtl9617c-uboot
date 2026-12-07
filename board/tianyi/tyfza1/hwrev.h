/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __TYFZA1_HWREV_H
#define __TYFZA1_HWREV_H

#include <linux/types.h>

/*
 * The hardware revision that matters to the bootloader: the downlink
 * platform.  The first boards use a PG2L100H FPGA, later boards replace it
 * with an ASIC.  4GE and 2.5G are the same board as far as this decision is
 * concerned; their difference is the external 2.5G PHY, which the OS probes.
 */
enum tyfza1_hwrev {
	TYFZA1_HWREV_FPGA,
	TYFZA1_HWREV_ASIC,
};

enum tyfza1_hwrev tyfza1_hwrev(void);
const char *tyfza1_hwrev_name(enum tyfza1_hwrev rev);
unsigned int tyfza1_hwrev_strap(void);

#endif /* __TYFZA1_HWREV_H */
