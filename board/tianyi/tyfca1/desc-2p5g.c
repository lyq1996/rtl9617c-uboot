// SPDX-License-Identifier: GPL-2.0+
/*
 * Tianyi TYFCA1 (RTL9617C) board description.
 *
 * GPIO NUMBERING
 * --------------
 * The vendor kernel DTB (mtd4 -> ubi_DTB0, decompiled) describes the GPIO
 * controller as cortina,ca77xx-gpio with five banks. Each bank declares
 * gpio-ranges = <&pinctrl 0 BASE 32>, so the flat number a pin has in this
 * U-Boot is 32 * bank + pin:
 *
 *   bank@0  phandle 0x27  gpio-ranges base 0x00  -> global   0..31
 *   bank@1  phandle --    gpio-ranges base 0x20  -> global  32..63
 *   bank@2  phandle --    gpio-ranges base 0x40  -> global  64..95
 *   bank@3  phandle 0x29  gpio-ranges base 0x60  -> global  96..127
 *   bank@4  phandle 0x41  gpio-ranges base 0x80  -> global 128..159
 *
 * That is the same flat numbering U-Boot uses (arch/arm/dts/rtl9617c.dtsi
 * declares one gpio0 with ngpios = <160>, and gpio.c maps pin / 32 onto
 * PER_GPIO0..4). Cross-check: the stock U-Boot environment carries
 * pwr_led_gpio=6,GPIO_ACTIVE_HIGH, and the vendor DTB puts LED_PWR_G on
 * <0x27 0x06> = bank 0 pin 6 = global 6. The two agree, so the arithmetic is
 * confirmed rather than assumed.
 *
 * LAMP TABLE (vendor DTB, rtk_gpio_led node, sorted by the node's reg index)
 * ---------------------------------------------------------------------------
 *   reg  vendor label  led-gpio        bank  pin  global  polarity
 *    0   LED_PPP_G     <0x29 0x00 0>      3    0      96  high
 *    1   LED_LOS       <0x27 0x0b 0>      0   11      11  high
 *    3   LED_PON       <0x29 0x0c 0>      3   12     108  high
 *    4   LED_PWR_G     <0x27 0x06 0>      0    6       6  high
 *    5   LED_FXS       <0x27 0x0c 0>      0   12      12  high
 *    6   LED_EPHY0     <0x29 0x06 0>      3    6     102  high
 *    7   LED_EPHY1     <0x29 0x07 0>      3    7     103  high
 *    8   LED_EPHY2     <0x29 0x01 0>      3    1      97  high
 *    9   LED_EPHY3     <0x29 0x04 0>      3    4     100  high
 *   12   LED_WPS_G     <0x29 0x02 0>      3    2      98  high
 *
 * reg is the vendor's own lamp index (the node property, not the node name).
 * It is contiguous from 0 to 9 except for reg 2, and jumps from 9 to 12: the
 * vendor DTB simply has no gpio-led2, gpio-led10 or gpio-led11 node, so those
 * three indices are lamps this model does not populate. Read the gaps as
 * "not fitted", not as "forgotten here".
 *
 * The third cell is 0x00 on every lamp, i.e. all ten are active high. None of
 * them is inverted, which is worth stating because every other board on this
 * platform has at least one active-low lamp.
 *
 * WHY ONLY SEVEN LAMPS ARE LISTED
 * -------------------------------
 * failsafe/led.c drives the lamp array as ONE rtl9617c_gpio_group, and
 * rtl9617c_gpio_group_select() rejects a set that spans more than one bank
 * (a group is written with a single register access, see arch/arm/mach-realtek/
 * rtl9617c/gpio.c). TYFCA1's lamps straddle bank 0 and bank 3, so the array
 * below carries the seven bank-3 lamps in panel order and the three bank-0
 * lamps stay out of the sweep:
 *
 *   LED_PWR_G (6)   - not a runner lamp anyway: struct rtk_board_variant.pwr is
 *                     claimed and beaten on its own, one pin at a time, so the
 *                     bank constraint does not apply to it. It IS wired up.
 *   LED_LOS   (11)  - excluded. Only matters while the PON block is running,
 *                     and U-Boot hands every lamp back before the OS starts.
 *   LED_FXS   (12)  - excluded. No voice hardware is driven in U-Boot.
 *
 * Supporting a split lamp set would mean teaching led.c to keep one group per
 * bank. That is a platform change, not a board one, so it is deliberately not
 * done here: this port adds files and registers a target, it does not touch
 * shared code.
 *
 * PANEL ORDER
 * -----------
 * The array below is ordered by the vendor's reg index, i.e. 0, 3, 6, 7, 8, 9,
 * 12 once the three bank-0 lamps are dropped. That is the only ordered evidence
 * this board offers: the vendor enumerated the lamps itself, and on a reference
 * design those indices follow the panel. It is still not a measurement - no
 * TYFCA1 unit has been probed with a logic analyser - so treat it as the
 * vendor's ordering, not as a verified left-to-right panel walk.
 *
 * What the order actually controls is only the sweep direction: led.c builds a
 * one-bit-per-lamp mask from this array and writes it to the bank in a single
 * access, so index i becomes bit i of the group. Nothing else depends on it,
 * and nothing in the recovery flow requires a particular lamp to be first.
 * Re-order this array freely; it changes how the boot progress animation runs
 * and nothing more.
 *
 * RESET KEY
 * ---------
 * The vendor DTB puts the key on <0x41 0x08 0x01>: bank 4, pin 8, active low,
 * i.e. global 136 - NOT pin 8 like every other board in this tree. Verified
 * twice in the same DTB (rtk_gpio/board-reset-gpio and gpio-keys/btn_reset),
 * and there is no second reset definition anywhere in it.
 *
 *   !!! BRING-UP CHECK !!!
 *   rtk_board_reset_latch() samples this pin in board_init() and, if it reads
 *   "pressed" three times in a row, board_late_init() goes straight to the web
 *   recovery page instead of booting. If a first power-on always lands in
 *   recovery, this pin is wrong (most likely it is really bank 0 pin 8, which
 *   is what all six existing boards use).
 *
 *   THE PIN IS WRITTEN IN TWO PLACES AND THEY MUST AGREE:
 *     1. here              .reset_pin = 136   (this file, below)
 *     2. arch/arm/dts/rtl9617c-tianyi-tyfca1.dtsi
 *                          gpios = <&gpio0 136 GPIO_ACTIVE_LOW>  (btn_reset)
 *   Change both or neither. A mismatch does not fail the build - it shows up
 *   as the recovery page opening on a key that was never pressed, or the reset
 *   key doing nothing at all.
 *
 * The WPS / WiFi / LED keys (bank 3 pins 16 / 15 / 13 = global 112 / 111 / 109,
 * all active low) are left to the OS; U-Boot only needs Reset.
 */
#include <config.h>
#include <linux/kernel.h>
#include <failsafe/desc.h>

static const struct rtk_led tyfca1_2p5g_lamps[] = {
	{ .pin = 96 },			/* reg  0  LED_PPP_G  上网  (bank 3 pin  0) */
	{ .pin = 108 },			/* reg  3  LED_PON    注册  (bank 3 pin 12) */
	{ .pin = 102 },			/* reg  6  LED_EPHY0  LAN0  (bank 3 pin  6) */
	{ .pin = 103 },			/* reg  7  LED_EPHY1  LAN1  (bank 3 pin  7) */
	{ .pin = 97 },			/* reg  8  LED_EPHY2  LAN2  (bank 3 pin  1) */
	{ .pin = 100 },			/* reg  9  LED_EPHY3  LAN3  (bank 3 pin  4) */
	{ .pin = 98 },			/* reg 12  LED_WPS_G  WPS   (bank 3 pin  2) */
};

static const struct rtk_board_variant tyfca1_2p5g_variant = {
	.lamp = tyfca1_2p5g_lamps,
	.nr_lamps = ARRAY_SIZE(tyfca1_2p5g_lamps),
	.pwr = { .pin = 6 },		/* LED_PWR_G, bank 0 pin 6 */
	.ports = "2.5GE + 1×GE",
};

static const struct rtk_board_desc tyfca1_2p5g_desc = {
	.name = "Tianyi TYFCA1",
	.version = "2026.12",
	.variant = &tyfca1_2p5g_variant,
	.reset_pin = 136,		/* bank 4 pin 8 - see RESET KEY above */
	.reset_active_low = true,
};

const struct rtk_board_desc *rtk_board_desc(void)
{
	return &tyfca1_2p5g_desc;
}
