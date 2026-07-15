// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (C) 2019 Fraunhofer AISEC,
 * Lukas Auer <lukas.auer@aisec.fraunhofer.de>
 */
#include <common.h>
#include <cpu_func.h>
#include <hang.h>
#include <init.h>
#include <log.h>
#include <spl.h>
#include <asm/global_data.h>
#include <asm/smp.h>

DECLARE_GLOBAL_DATA_PTR;

__weak int spl_board_init_f(void)
{
	return 0;
}

__weak ulong spl_board_payload_hart(void)
{
	return gd->arch.boot_hart;
}

__weak ulong spl_board_payload_hart_mask(void)
{
	return BIT(spl_board_payload_hart());
}

__weak void spl_board_prepare_payload_hart(ulong hart)
{
}

__weak void board_init_f(ulong dummy)
{
	int ret;

	ret = spl_early_init();
	if (ret)
		panic("spl_early_init() failed: %d\n", ret);

	arch_cpu_init_dm();

	preloader_console_init();

	ret = spl_board_init_f();
	if (ret)
		panic("spl_board_init_f() failed: %d\n", ret);
}

void __noreturn jump_to_image_no_args(struct spl_image_info *spl_image)
{
	typedef void __noreturn (*image_entry_riscv_t)(ulong hart, void *dtb);
	void *fdt_blob;
	__maybe_unused int ret;

#if CONFIG_IS_ENABLED(LOAD_FIT) || CONFIG_IS_ENABLED(LOAD_FIT_FULL)
	fdt_blob = spl_image->fdt_addr;
#else
	fdt_blob = (void *)gd->fdt_blob;
#endif

	image_entry_riscv_t image_entry =
		(image_entry_riscv_t)spl_image->entry_point;
	u32 *payload = (u32 *)spl_image->load_addr;

	printf("Payload words: %08x %08x %08x %08x\n",
	       payload[0], payload[1], payload[2], payload[3]);
	flush_dcache_range(spl_image->load_addr,
			   spl_image->load_addr + spl_image->size);
	invalidate_icache_all();

	printf("Jumping to payload at 0x%08x, size 0x%08x\n",
	       (u32)spl_image->entry_point, (u32)spl_image->size);
	debug("image entry point: 0x%lX\n", spl_image->entry_point);
	ulong payload_hart = spl_board_payload_hart();
	ulong payload_hart_mask = spl_board_payload_hart_mask();
	ulong hart;

	if (!(payload_hart_mask & BIT(payload_hart)))
		panic("Primary payload hart %lu is absent from mask 0x%lx\n",
		      payload_hart, payload_hart_mask);

#ifdef CONFIG_SPL_SMP
	printf("Starting payload on hart mask 0x%lx; primary hart %lu\n",
	       payload_hart_mask, payload_hart);

	/* Start secondaries first so they wait in the payload's SMP reset path. */
	for (hart = 0; hart < CONFIG_NR_CPUS; hart++) {
		if (!(payload_hart_mask & BIT(hart)) ||
		    hart == payload_hart || hart == gd->arch.boot_hart)
			continue;

		printf("Launching secondary payload hart %lu\n", hart);
		spl_board_prepare_payload_hart(hart);
		ret = smp_call_function_hart(hart, spl_image->entry_point,
					     (ulong)fdt_blob, 0, 0);
		if (ret)
			panic("Cannot hand payload to hart %lu (error %d)\n",
			      hart, ret);
	}
#else
	if (payload_hart_mask & ~BIT(gd->arch.boot_hart))
		panic("Payload hart mask 0x%lx requires CONFIG_SPL_SMP\n",
		      payload_hart_mask);
#endif

	if (payload_hart != gd->arch.boot_hart) {
#ifdef CONFIG_SPL_SMP
		printf("Launching primary payload hart %lu; parking SPL boot hart %ld\n",
		       payload_hart, gd->arch.boot_hart);

		spl_board_prepare_payload_hart(payload_hart);
		ret = smp_call_function_hart(payload_hart,
					     spl_image->entry_point,
					     (ulong)fdt_blob, 0, 1);
		if (ret)
			panic("Cannot hand payload to hart %lu (error %d)\n",
			      payload_hart, ret);

		for (;;)
			asm volatile("wfi");
#else
		panic("Payload hart %lu requires CONFIG_SPL_SMP\n",
		      payload_hart);
#endif
	}

	image_entry(gd->arch.boot_hart, fdt_blob);
}
