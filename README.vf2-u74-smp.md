# VisionFive 2 UART Zephyr on U74 SMP

This branch builds a JH7110 SPL for a two-stage UART development flow:

1. The JH7110 BootROM receives the wrapped SPL through XMODEM.
2. SPL initializes LPDDR4 and receives a raw Zephyr binary through XMODEM.
3. SPL starts the same Zephyr image on U74 harts 1, 2, 3, and 4. Hart 1 is
   the primary Zephyr CPU and the S7 hart is parked in SPL.

The payload is loaded at `0x40000000`. This branch is intended to be paired
with the Zephyr `vf2-smp` branch.

## Build SPL

The examples assume the StarFive source tree is under
`/home/linux/starfive` and the RISC-V cross compiler is available in `PATH`.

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

The BootROM-ready image is:

```text
/home/linux/starfive/u-boot/spl/u-boot-spl.bin.normal.out
```

## Build Zephyr

Use the Zephyr `vf2-smp` branch. Its VisionFive 2 board configuration enables
SMP with four logical CPUs by default.

```sh
cd /home/linux/zephyrproject
goenv
west build -p always -b visionfive2/jh7110 \
    zephyr/samples/hello_world
```

The raw payload is:

```text
/home/linux/zephyrproject/build/zephyr/zephyr.bin
```

Other applications and tests can replace `zephyr/samples/hello_world`. They
must use the VisionFive 2 board support from the `vf2-smp` branch and fit in
the available DRAM region beginning at `0x40000000`.

## Run

1. Set the VisionFive 2 boot-mode switches to UART mode (`GPIO_1=1`,
   `GPIO_0=1`).
2. Open UART0 at 115200 baud, 8 data bits, no parity, and 1 stop bit.
3. Reset the board. When the BootROM prints `C`, send
   `u-boot-spl.bin.normal.out` using XMODEM.
4. Wait for `SPL UART: waiting for raw payload by XMODEM` and a new `C`.
5. Send `zephyr.bin` using XMODEM.

A successful handoff includes output similar to:

```text
Loaded ... bytes
Jumping to payload at 0x40000000, size 0x...
Starting payload on hart mask 0x1e; primary hart 1
Launching secondary payload hart 2
Launching secondary payload hart 3
Launching secondary payload hart 4
*** Booting Zephyr OS build ... ***
RISC-V SMP: hart 2 is logical CPU 1
RISC-V SMP: hart 3 is logical CPU 2
RISC-V SMP: hart 4 is logical CPU 3
```

## Notes

- Use XMODEM for both transfers. The SPL UART loader deliberately uses raw
  XMODEM rather than YMODEM file metadata.
- Reset the board before every complete test. A failed or cancelled transfer
  can leave the BootROM or SPL receiver in a state that makes the next
  transfer misleading.
- `CONFIG_NR_CPUS=5` lets SPL address S7 hart 0 and U74 harts 1 through 4.
