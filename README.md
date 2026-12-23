# RTL9617C U-Boot（带 Web Failsafe）

[English](README_EN.md)

## 支持机型

- Tianyi TYFZA1 V1.0.4
- Tianyi TYFZA1 V1.0.5
- Tianyi TYFCA1 V1.0.4
- Tianyi TYFCA1 V1.0.5
- Youhua PT1500-H10-CT 2.5G
- Youhua PT1570-H10-CT 2.5G
- Youhua PT1570-H10-CU 2.5G
- Youhua PT1570-R10-CU 4GE

## 说明

### 旧版 BL2/BL31

不接受新增仍使用旧版或有缺陷 BL2/BL31 的发布记录或 stock 基线的 PR。目前已知有问题的 BL2/BL31 基线包括：

- BL31 v1.5（Built: May 12 2022，g15ac7ae75），例如 Youhua PT1570-R10-C 4GE
- BL31 v1.5（Built: Feb 22 2023，g6ebaf080d），例如 Tianyi TYFZA1 V1.0.3

仍在使用旧版 BL2/BL31 的设备，需要先强制刷入包含当前新版 BL2/BL31 的完整 boot 镜像完成升级。

警告：强制刷写可能导致设备变砖。刷写前请先备份设备并确认机型与镜像匹配；操作风险由操作者自行承担。

### TYFZA1 镜像说明

TYFZA1 4GE 和 2.5G 共用同一个 U-Boot 镜像。V1.0.4 和 V1.0.5 标签仅用于通过 migration 工具校验，U-Boot 实际 payload 相同。

### 2.5G 外置 PHY

目前不支持 2.5G 外置 PHY，原因如下：

1. 上游 U-Boot 未提供 RTL8221B 驱动。
2. 移植的驱动目前不稳定。

请使用 1GE 网口。

## 编译依赖

在 Ubuntu 上安装交叉编译器和发布工具依赖：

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

发布工具使用 `tools/release/tf-a/tools/` 下的 TF-A 程序，该目录中必须包含可执行的 `cert_create` 和 `fiptool`。

## 编译 U-Boot

设置交叉编译器并编译单个机型：

```sh
export CROSS_COMPILE=aarch64-linux-gnu-
make O=output/tianyi-tyfza1 tianyi-tyfza1_defconfig
make O=output/tianyi-tyfza1 -j"$(nproc)"
```

各机型对应的 defconfig 和设备树如下：

| 机型 | Defconfig | 设备树 |
| --- | --- | --- |
| Tianyi TYFZA1 V1.0.4 | `tianyi-tyfza1_defconfig` | `rtl9617c-tianyi-tyfza1` |
| Tianyi TYFZA1 V1.0.5 | `tianyi-tyfza1_defconfig` | `rtl9617c-tianyi-tyfza1` |
| Tianyi TYFCA1 V1.0.4 | `tianyi-tyfca1_defconfig` | `rtl9617c-tianyi-tyfca1` |
| Tianyi TYFCA1 V1.0.5 | `tianyi-tyfca1_defconfig` | `rtl9617c-tianyi-tyfca1` |
| Youhua PT1500-H10-CT 2.5G | `youhua-pt1500-h10-ct-2p5g_defconfig` | `rtl9617c-youhua-pt1500-h10-ct-2p5g` |
| Youhua PT1570-H10-CT 2.5G | `youhua-pt1570-h10-ct-2p5g_defconfig` | `rtl9617c-youhua-pt1570-h10-ct-2p5g` |
| Youhua PT1570-H10-CU 2.5G | `youhua-pt1570-h10-cu-2p5g_defconfig` | `rtl9617c-youhua-pt1570-h10-cu-2p5g` |
| Youhua PT1570-R10-CU 4GE | `youhua-pt1570-r10-cu-4ge_defconfig` | `rtl9617c-youhua-pt1570-r10-cu-4ge` |

## 构建发布镜像

编译并校验所有支持的机型：

```sh
./build.sh all
```

构建单个机型的完整发布镜像：

```sh
./build.sh tianyi-tyfza1-v1.0.5
```

已有前置输出时，可以单独执行某个阶段：

```sh
./build.sh tianyi-tyfza1-v1.0.5 bl33
./build.sh tianyi-tyfza1-v1.0.5 pack
./build.sh tianyi-tyfza1-v1.0.5 verify
```

生成的文件位于 `output/<board>/`：

- `u-boot-dtb.bin`：带设备树的 U-Boot 镜像。
- `bl33.bin`：压缩的自解压 BL33 镜像。
- `<board>.fip.bin`：重建后的 FIP slot 镜像。
- `<board>.boot.bin`：完整 boot 分区镜像。
- `<board>.manifest.json`：payload 和输出文件的摘要。

发布流程会保留原厂 BL2 和 BL31 payload，替换 BL33，重建 FIP 证书链，写入两个 FIP slot 并校验结果。分区布局和 FIP 偏移见 `tools/release/README.md`。

## 刷写方法

### 注意事项

刷写 U-Boot 前请先备份分区。强制刷写可能导致设备变砖，刷写前请确认机型和镜像匹配，风险由操作者自行承担。

### 通过 migration 工具刷写

https://github.com/lyq1996/rtl9617c-migration-tools

### 通过 BL2 XModem 刷写

先将包含 U-Boot 的 FIP 镜像写入 fip0 slot，然后通过 fip0 中的 U-Boot 刷写完整的 `<board>.boot.bin`。

0. 上电。
1. 启动过程中持续按 `?????`。
2. 输入 `M`。
3. 输入 `F`。
4. 通过 XModem 上传 `<board>.fip.bin`。
5. 等待设备自动重启。
6. 进入 U-Boot 后打开 Web failsafe，在 U-Boot 更新页面上传完整的 `<board>.boot.bin`。

**注意**

某些情况下设备会从 fip1 而不是 fip0 启动，需要重新上电以从 fip0 启动。
