/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 *
 * MTC2-N9151 power test 2: cellular connect (LTE-M).
 *
 * Measures one LTE-M network attach from RF off, then the registered-idle
 * current once the network releases the RRC connection.
 *
 *   boot, marker GPIOs low, modem library init, AT+CFUN=0 (verified)
 *   PSM off, eDRX off, APN on the default context (cid 0)
 *   wait CONFIG_POWERTEST_START_DELAY_S        (arm the instruments)
 *   [P0.13] high 500 ms, low, wait 500 ms
 *   power test state: connect (CFUN=1, search, attach), RRC connected until
 *     the network releases it, then registered idle in an application loop
 *     waking every CONFIG_POWERTEST_LOOP_INTERVAL_MS, forever
 *
 * If no registration within CONFIG_POWERTEST_CONNECT_TIMEOUT_S, the modem is
 * set back to CFUN=0 so the trace drops to the RF-off floor.
 *
 * Single connect, no iterations: the P0.14 iteration marker stays low.
 * Use the measurement build (overlay-power.conf) with the debug probe
 * disconnected and the board power-cycled; see README.rst.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <modem/lte_lc.h>

#include "powertest_lte.h"
#include "powertest_marker.h"
#include "powertest_modem.h"

int main(void)
{
	printk("LooUQ MTC2-N9151 power test: cellular connect (LTE-M)\n");

	if (pt_marker_init() != 0) {
		return 0;
	}

	/* On failure, do not signal the marker: a capture with no P0.13 pulse is
	 * not a valid test run.
	 */
	if (pt_modem_rf_off() != 0 || pt_lte_configure() != 0) {
		printk("Setup failed; test not started\n");
		return 0;
	}

	printk("Connect timeout %d s; marker in %d s\n",
	       CONFIG_POWERTEST_CONNECT_TIMEOUT_S, CONFIG_POWERTEST_START_DELAY_S);
	k_sleep(K_SECONDS(CONFIG_POWERTEST_START_DELAY_S));

	pt_marker_signal(&pt_marker_test, "cellular connect start");

	/* The state under test starts here. */
	if (pt_lte_connect(K_SECONDS(CONFIG_POWERTEST_CONNECT_TIMEOUT_S)) != 0) {
		printk("Connect failed; modem to CFUN=0\n");
		(void)lte_lc_power_off();
	} else {
		pt_lte_log_connection();
	}

	/* Registered idle: nothing runs between wakeups. */
	while (1) {
		if (CONFIG_POWERTEST_LOOP_INTERVAL_MS > 0) {
			k_msleep(CONFIG_POWERTEST_LOOP_INTERVAL_MS);
		} else {
			k_sleep(K_FOREVER);
		}
	}

	return 0;
}
