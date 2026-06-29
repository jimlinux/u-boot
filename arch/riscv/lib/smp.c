// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2019 Fraunhofer AISEC,
 * Lukas Auer <lukas.auer@aisec.fraunhofer.de>
 */

#include <common.h>
#include <cpu_func.h>
#include <dm.h>
#include <asm/barrier.h>
#include <asm/global_data.h>
#include <asm/smp.h>

DECLARE_GLOBAL_DATA_PTR;

static int send_ipi_hart(struct ipi_data *ipi, u32 hart, int wait)
{
	int ret, pending;

	if (hart == gd->arch.boot_hart)
		return -EINVAL;

	if (hart >= CONFIG_NR_CPUS) {
		pr_err("Hart ID %d is out of range, increase CONFIG_NR_CPUS\n",
		       hart);
		return -EINVAL;
	}

#ifndef CONFIG_XIP
	if (!(gd->arch.available_harts & (1 << hart)))
		return -ENODEV;
#endif

	gd->arch.ipi[hart].addr = ipi->addr;
	gd->arch.ipi[hart].arg0 = ipi->arg0;
	gd->arch.ipi[hart].arg1 = ipi->arg1;

	/* Publish the parameters before waking the target hart. */
	__smp_store_release(&gd->arch.ipi[hart].valid, 1);

	ret = riscv_send_ipi(hart);
	if (ret) {
		pr_err("Cannot send IPI to hart %d\n", hart);
		return ret;
	}

	if (wait) {
		do {
			ret = riscv_get_ipi(hart, &pending);
			if (ret)
				return ret;
		} while (pending);
	}

	return 0;
}

static int send_ipi_many(struct ipi_data *ipi, int wait)
{
	ofnode node, cpus;
	u32 reg;
	int ret;

	cpus = ofnode_path("/cpus");
	if (!ofnode_valid(cpus)) {
		pr_err("Can't find cpus node!\n");
		return -EINVAL;
	}

	ofnode_for_each_subnode(node, cpus) {
		if (!ofnode_is_available(node))
			continue;

		ret = ofnode_read_u32(node, "reg", &reg);
		if (ret || reg == gd->arch.boot_hart)
			continue;

		ret = send_ipi_hart(ipi, reg, wait);
		if (ret == -ENODEV)
			continue;
		if (ret)
			return ret;
	}

	return 0;
}

void handle_ipi(ulong hart)
{
	int ret;
	void (*smp_function)(ulong hart, ulong arg0, ulong arg1);

	if (hart >= CONFIG_NR_CPUS)
		return;

	/*
	 * If valid is not set, then U-Boot has not requested the IPI. The
	 * IPI device may not be initialized, so all we can do is wait for
	 * U-Boot to initialize it and send an IPI
	 */
	if (!__smp_load_acquire(&gd->arch.ipi[hart].valid))
		return;

	smp_function = (void (*)(ulong, ulong, ulong))gd->arch.ipi[hart].addr;
	invalidate_icache_all();

	/*
	 * Clear the IPI to acknowledge the request before jumping to the
	 * requested function.
	 */
	ret = riscv_clear_ipi(hart);
	if (ret) {
		pr_err("Cannot clear IPI of hart %ld (error %d)\n", hart, ret);
		return;
	}

	smp_function(hart, gd->arch.ipi[hart].arg0, gd->arch.ipi[hart].arg1);
}

int smp_call_function(ulong addr, ulong arg0, ulong arg1, int wait)
{
	struct ipi_data ipi = {
		.addr = addr,
		.arg0 = arg0,
		.arg1 = arg1,
	};

	return send_ipi_many(&ipi, wait);
}

int smp_call_function_hart(u32 hart, ulong addr, ulong arg0, ulong arg1,
			   int wait)
{
	struct ipi_data ipi = {
		.addr = addr,
		.arg0 = arg0,
		.arg1 = arg1,
	};

	return send_ipi_hart(&ipi, hart, wait);
}
