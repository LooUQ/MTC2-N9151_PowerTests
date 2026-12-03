/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 *
 * MTC2-N9151 power test 1: baseline idle, RF off.
 *
 * Measures the floor current of a running application with the modem
 * library initialized and the modem at minimum functionality (AT+CFUN=0,
 * no RF). Every later power test is measured against this baseline.
 *
 *   boot, marker GPIOs low, modem library init, AT+CFUN=0 (verified)
 *   wait CONFIG_POWERTEST_START_DELAY_S        (arm the instruments)
 *   [P0.13] high 500 ms, low, wait 500 ms
 *   baseline: application loop, waking every CONFIG_POWERTEST_LOOP_INTERVAL_MS
 *             (0 = never wakes), forever
 *
 * Use the measurement build (overlay-power.conf, no UART/console) with the
 * debug probe disconnected and the board power-cycled; see README.rst.
 *
 * There are no iterations, so the P0.14 iteration marker stays low.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <modem/nrf_modem_lib.h>
#include <nrf_modem_at.h>

#include "powertest_marker.h"

/* Initialize the modem library and leave the modem at CFUN=0 (RF off).
 * Returns 0 if the modem confirms CFUN=0, -1 otherwise.
 */
static int modem_rf_off(void)
{
	int cfun = -1;
	int err = nrf_modem_lib_init();

	if (err) {
		printk("Modem library init failed, error: %d\n", err);
		return -1;
	}

	/* The modem starts at CFUN=0 after init; set it explicitly anyway so the
	 * test does not depend on that default.
	 */
	err = nrf_modem_at_printf("AT+CFUN=0");
	if (err) {
		printk("AT+CFUN=0 failed, type: %d, error: %d\n",
		       nrf_modem_at_err_type(err), nrf_modem_at_err(err));
		return -1;
	}

	if (nrf_modem_at_scanf("AT+CFUN?", "+CFUN: %d", &cfun) != 1 || cfun != 0) {
		printk("Modem not at CFUN=0 (read %d)\n", cfun);
		return -1;
	}

	printk("Modem at CFUN=0 (RF off)\n");
	return 0;
}

int main(void)
{
	printk("LooUQ MTC2-N9151 power test: baseline idle, RF off (CFUN=0)\n");

	if (pt_marker_init() != 0) {
		return 0;
	}

	/* On failure, do not signal the marker: a capture with no P0.13 pulse is
	 * not a valid baseline.
	 */
	if (modem_rf_off() != 0) {
		printk("Setup failed; test not started\n");
		return 0;
	}

	printk("Loop interval %d ms; marker in %d s\n",
	       CONFIG_POWERTEST_LOOP_INTERVAL_MS, CONFIG_POWERTEST_START_DELAY_S);
	k_sleep(K_SECONDS(CONFIG_POWERTEST_START_DELAY_S));

	pt_marker_signal(&pt_marker_test, "baseline idle start");

	/* The state under test. Nothing runs between wakeups, so the trace shows
	 * the System ON idle floor plus one short tick per interval.
	 */
	while (1) {
		if (CONFIG_POWERTEST_LOOP_INTERVAL_MS > 0) {
			k_msleep(CONFIG_POWERTEST_LOOP_INTERVAL_MS);
		} else {
			k_sleep(K_FOREVER);
		}
	}

	return 0;
}
