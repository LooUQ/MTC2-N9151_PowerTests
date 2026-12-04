/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <modem/nrf_modem_lib.h>
#include <nrf_modem_at.h>

#include "powertest_modem.h"

int pt_modem_rf_off(void)
{
	int cfun = -1;
	int err = nrf_modem_lib_init();

	if (err) {
		printk("Modem library init failed, error: %d\n", err);
		return -1;
	}

	/* The modem starts at CFUN=0 after init; set it explicitly anyway so the
	 * tests do not depend on that default.
	 */
	err = nrf_modem_at_printf("AT+CFUN=0");
	if (err ||
	    nrf_modem_at_scanf("AT+CFUN?", "+CFUN: %d", &cfun) != 1 || cfun != 0) {
		printk("Modem not at CFUN=0 (err %d, read %d)\n", err, cfun);
		return -1;
	}

	printk("Modem at CFUN=0 (RF off)\n");
	return 0;
}
