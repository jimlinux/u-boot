# VisionFive 2 Linux Firmware with AMP Memory Reserved

This branch builds the normal OpenSBI/U-Boot/Linux firmware payload while
reserving the JH7110 AMP memory range from Linux:

```text
0x6e400000-0x6fffffff
```

At boot, U-Boot adds a `jh7110_amp` reserved-memory node with `no-map` to the
Linux device tree. Linux must not allocate or map this 28 MiB region because
Zephyr on S7 and the Linux-side AMP tools use it for code, data, logs, crash
records, and the shared-memory shell.

This branch intentionally does not include the AMP SPL loader. Pair the
resulting firmware payload with the U-Boot `vf2-amp-s7-zephyr-u74-linux`
branch, which provides the SPL that starts Zephyr on S7.

## Prerequisites

The commands below use these source trees:

```text
U-Boot:  /home/linux/starfive/u-boot-linux-reserved
OpenSBI: /home/linux/starfive/full-sdk/VisionFive2/opensbi
FIT ITS: /home/linux/starfive/Tools/uboot_its
```

Ensure `riscv64-linux-gnu-gcc` is available in `PATH`.

## Build U-Boot

```sh
cd /home/linux/starfive/u-boot-linux-reserved
make distclean
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- \
    starfive_visionfive2_defconfig
make -j"$(nproc)" ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu-
```

The OpenSBI payload input is:

```text
/home/linux/starfive/u-boot-linux-reserved/u-boot.bin
```

## Build OpenSBI with U-Boot

```sh
cd /home/linux/starfive/full-sdk/VisionFive2/opensbi
make distclean
make -j"$(nproc)" PLATFORM=generic \
    CROSS_COMPILE=riscv64-linux-gnu- \
    FW_PAYLOAD_PATH=/home/linux/starfive/u-boot-linux-reserved/u-boot.bin
```

The combined OpenSBI/U-Boot binary is:

```text
/home/linux/starfive/full-sdk/VisionFive2/opensbi/build/platform/generic/firmware/fw_payload.bin
```

## Create the VisionFive 2 FIT image

The StarFive ITS references a file named `fw_payload.bin`. Stage both inputs
in a temporary directory and invoke the `mkimage` built with this U-Boot
branch:

```sh
mkdir -p /tmp/vf2-amp-fit
cp /home/linux/starfive/Tools/uboot_its/visionfive2-uboot-fit-image.its \
    /tmp/vf2-amp-fit/
cp /home/linux/starfive/full-sdk/VisionFive2/opensbi/build/platform/generic/firmware/fw_payload.bin \
    /tmp/vf2-amp-fit/
cd /tmp/vf2-amp-fit
/home/linux/starfive/u-boot-linux-reserved/tools/mkimage \
    -f visionfive2-uboot-fit-image.its \
    -A riscv -O u-boot -T firmware \
    visionfive2_fw_payload-amp-reserved.img
```

The output is:

```text
/tmp/vf2-amp-fit/visionfive2_fw_payload-amp-reserved.img
```

Program this image into the QSPI U-Boot slot with StarFive recovery menu item
`2: update fw_verif/uboot in flash`.

## Verify on Linux

After the complete AMP system boots, verify the reservation before running
any `/dev/mem` log or shell tools:

```sh
grep -i 6e400000 /proc/iomem
```

Expected output:

```text
6e400000-6fffffff : Reserved
```

The device tree can also be checked with:

```sh
ls /proc/device-tree/reserved-memory
```

A `jh7110_amp` node should be present. If the range is absent, do not run the
AMP configuration: Linux may allocate those pages and corrupt Zephyr, or
Zephyr may overwrite Linux memory.

## Relationship to the SPL image

The two QSPI objects have different jobs:

- `u-boot-spl.bin.normal.out` initializes DRAM and chooses/starts payloads.
- `visionfive2_fw_payload-amp-reserved.img` contains OpenSBI and full U-Boot;
  it starts Linux and patches the Linux device tree.

For AMP, flash the SPL from `vf2-amp-s7-zephyr-u74-linux` and flash the full
firmware payload from this branch.
