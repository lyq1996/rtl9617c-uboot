# RTL9617C U-Boot With Web Failsafe

[中文](README.md)

## Supported Boards

- Tianyi TYFZA1 V1.0.4
- Tianyi TYFZA1 V1.0.5
- Tianyi TYFCA1 V1.0.4
- Tianyi TYFCA1 V1.0.5
- Youhua PT1500-H10-CT 2.5G
- Youhua PT1570-H10-CT 2.5G
- Youhua PT1570-H10-CU 2.5G
- Youhua PT1570-R10-CU 4GE

## Notes

### Legacy BL2/BL31

PRs adding release records or stock baselines that still use an old or buggy
BL2/BL31 version are not accepted. Known problematic BL2/BL31 baselines include:

- BL31 v1.5 (Built: May 12 2022, g15ac7ae75), e.g. Youhua PT1570-R10-C 4GE
- BL31 v1.5 (Built: Feb 22 2023, g6ebaf080d), e.g. Tianyi TYFZA1 V1.0.3

Devices running an old BL2/BL31 must first be upgraded by force-flashing a
complete boot image that includes the current BL2/BL31.

Warning: force-flashing can brick the device. Back up the device and verify the
board/image match before flashing; proceed at your own risk.

### TYFZA1 Images

TYFZA1 4GE and 2.5G use one U-Boot image. The V1.0.4 and V1.0.5 labels are used
to pass migration tool validation; the U-Boot payload is identical.

### 2.5G External PHY

The 2.5G external PHY is currently unsupported because:

1. Upstream U-Boot does not provide an RTL8221B driver.
2. The ported driver is currently unstable.

Please use a 1GE port instead.

## Build Dependencies

On Ubuntu, install the cross compiler and release-tool dependencies:

```sh
sudo apt-get update
sudo apt-get install -y \
    build-essential \
    gcc-aarch64-linux-gnu \
    binutils-aarch64-linux-gnu \
    python3-cryptography \
    python3-pip \
    xz-utils \
    gzip \
    openssl \
    uuid-dev \
    libssl-dev
```

The release tools use the TF-A programs under `tools/release/tf-a/tools/`.
They must contain executable `cert_create` and `fiptool` programs.

## Build U-Boot

Set the cross compiler and build one board:

```sh
export CROSS_COMPILE=aarch64-linux-gnu-
make O=output/tianyi-tyfza1 tianyi-tyfza1_defconfig
make O=output/tianyi-tyfza1 -j"$(nproc)"
```

Use these defconfig and device-tree combinations:

| Board | Defconfig | Device tree |
| --- | --- | --- |
| Tianyi TYFZA1 V1.0.4 | `tianyi-tyfza1_defconfig` | `rtl9617c-tianyi-tyfza1` |
| Tianyi TYFZA1 V1.0.5 | `tianyi-tyfza1_defconfig` | `rtl9617c-tianyi-tyfza1` |
| Tianyi TYFCA1 V1.0.4 | `tianyi-tyfca1_defconfig` | `rtl9617c-tianyi-tyfca1` |
| Tianyi TYFCA1 V1.0.5 | `tianyi-tyfca1_defconfig` | `rtl9617c-tianyi-tyfca1` |
| Youhua PT1500-H10-CT 2.5G | `youhua-pt1500-h10-ct-2p5g_defconfig` | `rtl9617c-youhua-pt1500-h10-ct-2p5g` |
| Youhua PT1570-H10-CT 2.5G | `youhua-pt1570-h10-ct-2p5g_defconfig` | `rtl9617c-youhua-pt1570-h10-ct-2p5g` |
| Youhua PT1570-H10-CU 2.5G | `youhua-pt1570-h10-cu-2p5g_defconfig` | `rtl9617c-youhua-pt1570-h10-cu-2p5g` |
| Youhua PT1570-R10-CU 4GE | `youhua-pt1570-r10-cu-4ge_defconfig` | `rtl9617c-youhua-pt1570-r10-cu-4ge` |

## Build Release Images

Build and verify all supported boards:

```sh
./build.sh all
```

Build one board through the complete release flow:

```sh
./build.sh tianyi-tyfza1-v1.0.5
```

Run individual stages when the earlier output already exists:

```sh
./build.sh tianyi-tyfza1-v1.0.5 bl33
./build.sh tianyi-tyfza1-v1.0.5 pack
./build.sh tianyi-tyfza1-v1.0.5 verify
```

The generated files are placed under `output/<board>/`:

- `u-boot-dtb.bin`: U-Boot image with the device tree.
- `bl33.bin`: compressed self-decompressing BL33 image.
- `<board>.fip.bin`: rebuilt FIP slot image.
- `<board>.boot.bin`: complete boot partition image.
- `<board>.manifest.json`: payload and output digests.

The release process keeps the stock BL2 and BL31 payloads, replaces BL33,
rebuilds the FIP certificate chain, writes both FIP slots and verifies the
result. See `tools/release/README.md` for the partition map and FIP offsets.

## How to Flash

### Notice

Back up your partitions before flashing U-Boot. Force-flashing can brick the
device; verify the board/image match before flashing and proceed at your own
risk.

### Flash from migration tool

https://github.com/lyq1996/rtl9617c-migration-tools

### Flash from BL2 XModem

Write the FIP image that contains U-Boot to slot fip0, then flash the whole
`<board>.boot.bin` via U-Boot in fip0.

0. Power on.
1. Continue pressing `?????` during boot.
2. Enter `M`.
3. Enter `F`.
4. Upload `<board>.fip.bin` via XModem.
5. Wait for the automatic reboot.
6. Open Web failsafe in U-Boot and upload the full `<board>.boot.bin` on the
   U-Boot update page.

**Notes**

In some cases the device boots from fip1 instead of fip0; perform a power cycle
to boot from fip0.
