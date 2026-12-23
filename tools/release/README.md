# Boot Release Tools

These tools build the product boot image for the supported Realtek boards.
They are product tooling and are separate from the upstream U-Boot board
support.

## Build

Run the commands from the repository root:

    ./build.sh all
    ./build.sh <board>
    ./build.sh <board> bl33
    ./build.sh <board> pack
    ./build.sh <board> verify

The supported board names are:

    youhua-pt1500-h10-ct-2p5g
    youhua-pt1570-h10-ct-2p5g
    youhua-pt1570-r10-c-4ge
    tianyi-tyfza1-v1.0.3
    tianyi-tyfza1-v1.0.4
    tianyi-tyfza1-v1.0.5
    tianyi-tyfca1-v1.0.4
    tianyi-tyfca1-v1.0.5

Each board uses its ordinary U-Boot defconfig. There is no separate Web or
plain defconfig. `build_bl33.sh` builds `output/<board>/bl33.bin` from the
selected defconfig, compresses U-Boot with LZMA, and places it in a small
self-decompressing BL33 image.

## BL2, BL31 and BL33

The product boot partition contains a FIP in each of two slots. The release
process does not rebuild BL2 or BL31. It reads both images from the stock boot
partition and keeps them byte-for-byte unchanged.

The stages use the standard TF-A FIP roles:

| FIP role | Stage | Source and handling |
| --- | --- | --- |
| `tb_fw` | BL2 | Extracted from the stock FIP |
| `soc_fw` | BL31 | Extracted from the stock FIP |
| `nt_fw` | BL33 | Replaced with `output/<board>/bl33.bin` |

The assembly is performed as follows:

1. `build_bl33.sh` builds the U-Boot BL33 image.
2. `pack_boot.py` verifies the stock `mtd0` image and parses both FIP copies.
3. The stock BL2 and BL31 payloads are extracted without modification.
4. A new certificate chain is generated for the unchanged BL2/BL31 and the
   replacement BL33.
5. TF-A `fiptool` creates a new FIP containing BL2, BL31, BL33 and the
   generated certificates.
6. The new FIP is written to both slots and padded with `0xff` to the slot
   capacity.
7. The full boot image and the main-slot FIP slice are written to
   `output/<board>/`.

The FIP payload roles are identified by the UUIDs in the board JSON files.
`tb_fw`, `soc_fw` and `nt_fw` correspond to BL2, BL31 and BL33 respectively.
The certificate entries are retained in the same FIP and cover the trusted
world, secure-world and non-secure-world payloads.

## Boot Partition

All supported boards use a 2 MiB boot partition:

| Region | Start | Size | End | Description |
| --- | ---: | ---: | ---: | --- |
| boot | `0x000000` | `0x200000` | `0x1fffff` | Two FIP slots |
| unused | `0x200000` | `0x080000` | `0x27ffff` | Reserved gap |
| env | `0x280000` | `0x040000` | `0x2bffff` | Primary environment |
| env2 | `0x2c0000` | `0x040000` | `0x2fffff` | Redundant environment |
| static_conf | `0x300000` | `0x040000` | `0x33ffff` | Static configuration |
| ubi_device | `0x340000` | `0x0f5c0000` | `0xf8fffff` | UBI storage |
| unused | `0xf900000` | `0x0700000` | `0xffffff` | Unallocated flash |

The UBI partition starts at `0x340000` and ends at `0xf8fffff`. The remaining
`0x700000` bytes at the end of the 256 MiB flash are not assigned to a named
partition. The partition labels and offsets are defined in the board DTS
files and must match the board layout code.

## FIP Slots

Both slots have a capacity of `0xc0000` bytes:

| Slot | Start in boot partition | End | FIP slice |
| --- | ---: | ---: | --- |
| Slot 0 | `0x040000` | `0x0fffff` | Main slot and generated `.fip.bin` |
| Slot 1 | `0x100000` | `0x1bffff` | Redundant slot |

The remaining area from `0x1c0000` through `0x1fffff` is not part of either
FIP slot.

## FIP Payload Layout

Offsets below are offsets inside each FIP, not offsets from the beginning of
`mtd0`. The values come from the stock images and are preserved when the FIP
is rebuilt.

### PT1570-R10-C 4GE

| Payload | Offset | Size |
| --- | ---: | ---: |
| BL2 (`tb_fw`) | `0x01a0` | `0x01f618` |
| BL31 (`soc_fw`) | `0x1f7b8` | `0x008018` |
| BL33 (`nt_fw`) | `0x277d0` | `0x07489f` |

Certificate entries begin at `0x9c06f`. The BL33 size limit recorded by
the board definition is 477,343 bytes. This factory batch shares the
`youhua-pt1570-r10-cu-4ge_defconfig` U-Boot build with the R10-CU 4GE
board; only the stock BL2/BL31 and FIP entry positions differ.

### PT1500-H10 2.5G

| Payload | Offset | Size |
| --- | ---: | ---: |
| BL2 (`tb_fw`) | `0x01a0` | `0x020680` |
| BL31 (`soc_fw`) | `0x20820` | `0x01e4d8` |
| BL33 (`nt_fw`) | `0x3ecf8` | `0x0704b9` |

Certificate entries begin at `0xaf1b1`. The entry sizes are `0x60e`, `0x4da`,
`0x4ea`, `0x46f`, `0x3e9` and `0x3f9` in FIP order.

### TYFZA1 V1.0.3

| Payload | Offset | Size |
| --- | ---: | ---: |
| BL2 (`tb_fw`) | `0x01a0` | `0x01f678` |
| BL31 (`soc_fw`) | `0x1f818` | `0x01e4d8` |
| BL33 (`nt_fw`) | `0x3dcf0` | `0x071ca6` |

Certificate entries begin at `0xaf996`. The BL33 size limit recorded by
the board definition is 466,086 bytes.

### TYFZA1 V1.0.4 and V1.0.5

| Payload | V1.0.4 offset | V1.0.4 size | V1.0.5 offset | V1.0.5 size |
| --- | ---: | ---: | ---: | ---: |
| BL2 (`tb_fw`) | `0x01a0` | `0x020718` | `0x01a0` | `0x0206d0` |
| BL31 (`soc_fw`) | `0x0208b8` | `0x01e5a0` | `0x020870` | `0x01f4e0` |
| BL33 (`nt_fw`) | `0x03ee58` | `0x071fa6` | `0x03fd50` | `0x0741c6` |

Certificate entries begin at `0xb0dfe` (V1.0.4) and `0xb3f16` (V1.0.5).

The BL33 size limits recorded by the board definitions are 466,854 bytes
for V1.0.4 and 474,550 bytes for V1.0.5. The PT1500-H10 budget remains
459,961 bytes; the TYFCA1 budgets are in their own board configs.

### TYFCA1 V1.0.4 and V1.0.5

The two factory firmware batches of the same model share one U-Boot defconfig,
so the compiled BL33 payload is functionally identical. The `board_id` in each
release config carries the version suffix and is embedded in the BL33 stub as
`STUB_BOARD`, which makes the two output images distinguishable. Only the
stock BL2/BL31 and the FIP entry positions differ:

| Payload | V1.0.4 offset | V1.0.4 size | V1.0.5 offset | V1.0.5 size |
| --- | ---: | ---: | ---: | ---: |
| BL2 (`tb_fw`) | `0x01a0` | `0x020718` | `0x01a0` | `0x0206d0` |
| BL31 (`soc_fw`) | `0x0208b8` | `0x01e5a0` | `0x020870` | `0x01f4e0` |
| BL33 (`nt_fw`) | `0x03ee58` | `0x071ed6` | `0x03fd50` | `0x073db6` |

The BL33 byte budgets recorded by the two board configs are 466,646 and
474,550 bytes. Because the migration tool pins BL2/BL31 to the bytes already
on the device and never validates BL33, either release image can be flashed
on either batch; the version suffix only tells the operator which batch the
package was built from.

## Product Inputs

The board JSON files record the stock image digest, FIP geometry, entry UUIDs,
board identifier and BL33 size limit. The matching stock boot partition is
stored under `tools/release/stocks/<board>/`.

`tools/release/tf-a/` carries only the two TF-A tools the build runs,
`cert_create` and `fiptool`, with their sources and the make helpers they
need; the rest of TF-A is not vendored. Signing keys are generated under
`tools/release/keys/` and must not be committed.

The full boot image is used by the product flashing process. The exact
transport used to write the image is platform-specific and is outside the
U-Boot source tree.
