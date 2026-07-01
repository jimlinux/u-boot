/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Based on arch/mips/include/asm/spl.h.
 *
 * (C) Copyright 2012
 * Texas Instruments, <www.ti.com>
 */
#ifndef _ASM_RISCV_SPL_H_
#define _ASM_RISCV_SPL_H_

enum {
	BOOT_DEVICE_RAM,
	BOOT_DEVICE_MMC1,
	BOOT_DEVICE_MMC2,
	BOOT_DEVICE_MMC2_2,
	BOOT_DEVICE_NAND,
	BOOT_DEVICE_ONENAND,
	BOOT_DEVICE_NOR,
	BOOT_DEVICE_UART,
	BOOT_DEVICE_SPI,
	BOOT_DEVICE_USB,
	BOOT_DEVICE_SATA,
	BOOT_DEVICE_I2C,
	BOOT_DEVICE_BOARD,
	BOOT_DEVICE_DFU,
	BOOT_DEVICE_XIP,
	BOOT_DEVICE_BOOTROM,
	BOOT_DEVICE_NONE
};

/**
 * spl_board_init_f() - initialize board in the SPL phase
 *
 * @return 0 if succeeded, -ve on error
 */
int spl_board_init_f(void);

/**
 * spl_board_payload_hart() - Return the hart that should run the payload
 *
 * Boards may override this when the boot hart is a management core.
 *
 * Return: payload hart ID
 */
ulong spl_board_payload_hart(void);

/**
 * spl_board_prepare_payload_hart() - Prepare a target hart for handoff
 *
 * @hart: Target payload hart ID
 */
void spl_board_prepare_payload_hart(ulong hart);

/**
 * spl_board_boot_hart_payload() - Return an auxiliary boot-hart payload
 *
 * @size: Auxiliary payload size for cache maintenance
 * Return: payload entry address, or 0 when no auxiliary payload is present
 */
ulong spl_board_boot_hart_payload(ulong *size);

#endif
