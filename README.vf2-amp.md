# VisionFive 2 S7 Zephyr and U74 Linux AMP

This branch runs two operating systems on the JH7110:

- Zephyr runs in M-mode on the S7 hart (hart 0).
- The normal OpenSBI/U-Boot/Linux flow runs on U74 harts 1 through 4.

SPL initializes DRAM, loads Zephyr for S7, then loads the normal firmware
payload from QSPI and starts it on U74 hart 1. The Linux device tree reserves
`0x6e400000-0x6fffffff` for Zephyr and shared-memory communication.

## Zephyr load order

SPL tries these sources in order:

1. SD card partition 3, file `/zephyr.bin`.
2. UART0 XMODEM, if the SD file cannot be loaded.

On the standard VisionFive 2 Debian partition layout, partition 3 is mounted
as `/boot`, so the same file is seen from Linux as `/boot/zephyr.bin`.
The SPL FAT loader sees the root of that partition and therefore uses
`/zephyr.bin`, not `/boot/zephyr.bin`.

After Zephyr is loaded, SPL reads the regular firmware payload from QSPI.
This QSPI payload starts OpenSBI, U-Boot, and Linux on the U74 cores.

## Build SPL

```sh
cd /home/linux/starfive/u-boot
make distclean
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- \
    starfive_visionfive2_defconfig
make -j"$(nproc)" ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu-

cd /home/linux/starfive/Tools/spl_tool
make
./spl_tool -c \
    -f /home/linux/starfive/u-boot/spl/u-boot-spl.bin
```

The QSPI/BootROM-ready SPL is:

```text
/home/linux/starfive/u-boot/spl/u-boot-spl.bin.normal.out
```

Program it into QSPI with the StarFive recovery tool menu item
`0: update 2ndboot/SPL in flash`. Keep a Linux-capable firmware payload in
the QSPI U-Boot slot; the `vf2-linux-amp-reserved` branch documents how to
build `visionfive2_fw_payload-amp-reserved.img`.

## Build Zephyr

Use the Zephyr `vf2-s7-amp` branch and its AMP heartbeat sample:

```sh
cd /home/linux/zephyrproject
goenv
west build -p always -b visionfive2/jh7110 \
    zephyr/samples/boards/starfive/visionfive2_amp_heartbeat
```

The raw image is:

```text
/home/linux/zephyrproject/build/zephyr/zephyr.bin
```

Zephyr is linked in the reserved AMP DRAM region and entered on S7 hart 0.
Do not use a normal VisionFive 2 U74 image with this SPL path.

## Run from SD

Copy the raw image to the root of SD partition 3. From the running Debian
system this partition is normally mounted at `/boot`:

```sh
sudo cp /path/to/zephyr.bin /boot/zephyr.bin
sync
```

Boot with the board switches in QSPI mode (`GPIO_1=0`, `GPIO_0=0`). SPL
should print `Trying to boot from MMC2`, then continue with
`Trying to boot from SPI`. In StarFive U-Boot naming, `MMC2` is the SD-card
controller used by this SPL configuration.

## Run from UART fallback

Temporarily rename or remove `/boot/zephyr.bin`, reset the board, and wait for:

```text
SPL UART: waiting for raw payload by XMODEM
```

Send the raw `zephyr.bin` over UART0 using XMODEM. SPL then continues loading
the Linux firmware from QSPI. UART0 is handed to Linux; the Zephyr AMP sample
uses shared memory for logs and its shell so one TTL-to-USB cable is enough.

## Optional payload CRC

`CONFIG_STARFIVE_VISIONFIVE2_SPL_PAYLOAD_CRC` is disabled by default. In the
default configuration both SD and UART accept the same raw `zephyr.bin`.

If the option is enabled, both paths require a legacy U-Boot image named
`zephyr.img`. One way to create it is:

```sh
/home/linux/starfive/u-boot/tools/mkimage \
    -A riscv -O u-boot -T firmware -C none \
    -a 0x6e800000 -e 0x6e800000 \
    -n "VisionFive 2 S7 Zephyr" \
    -d zephyr.bin zephyr.img
```

Copy `zephyr.img` to SD partition 3 or transmit that same file over XMODEM.
Do not mix raw and CRC-wrapped files between the two paths.

## Linux shared-memory check

After Linux boots, confirm that the complete AMP region is reserved:

```sh
grep -i 6e400000 /proc/iomem
```

Expected output includes:

```text
6e400000-6fffffff : Reserved
```

The matching Zephyr sample provides:

- Heartbeat at `0x6e400000`.
- Log ring at `0x6e401000`.
- Persistent crash record at `0x6e411100`.
- Shared-memory shell at `0x6e412000`.

Use the Python tools in the Zephyr `vf2-s7-amp` branch to read logs and enter
the shell from Linux.
