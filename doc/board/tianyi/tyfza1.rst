.. SPDX-License-Identifier: GPL-2.0+

Tianyi TYFZA1
=============

The Tianyi TYFZA1 is based on the Realtek RTL9617C SoC.  One U-Boot image
serves both the 4GE and the 2.5G board.  The downlink platform (FPGA or
ASIC) is detected at runtime from the GPIO113:111 straps; the V1.0.3 /
V1.0.4 / V1.0.5 split is only the stock FIP baseline used by the release packer.

Build target
------------

.. code-block:: bash

   make tianyi-tyfza1_defconfig

The default device tree is:

.. code-block:: none

   rtl9617c-tyfza1

Board files
-----------

The board implementation is under ``board/tianyi/tyfza1/``.  The board
Kconfig sets the Tianyi vendor and TYFZA1 model metadata.  The common SoC
nodes are provided by ``arch/arm/dts/rtl9617c.dtsi`` and the TYFZA1 board
nodes by ``arch/arm/dts/rtl9617c-tyfza1.dtsi``.

The final DTS configures all four internal GPHYs; the 2.5G board leaves its
external RTL8221B port to the OS.  ``hwrev.c`` reads the GPIO113:111
straps and ``desc.c`` selects the matching FPGA or ASIC lamp, power-lamp
and reset description at runtime.  The reset key is GPIO0_8 active low on
both platforms.
