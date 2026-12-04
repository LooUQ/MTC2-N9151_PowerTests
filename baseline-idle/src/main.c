/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 *
 * MTC2-N9151 power test 1: baseline application loop, RF off.
 *
 * Measures a running application that queries the modem periodically while
 * the modem stays at minimum functionality (AT+CFUN=0, no RF). Every later
 * power test is measured against this baseline.
 *
 *   boot, marker GPIOs low, modem library init, AT+CFUN=0 (verified)
 *   wait CONFIG_POWERTEST_START_DELAY_S        (arm the instruments)
 *   [P0.13] high 500 ms, low, wait 500 ms
 *   baseline: application loop, forever:
 *             sleep CONFIG_POWERTEST_LOOP_INTERVAL_MS,
 *             send CONFIG_POWERTEST_LOOP_AT_CMD (default AT%XVBAT)
 *
 * Use the measurement build (overlay-power.conf, no UART/console) with the
 * debug probe disconnected and the board power-cycled; see README.rst.
 *
 * Each loop pass is one wake of the application and modem cores. There is
 * no P0.14 marker per pass: at a 1 s interval the marker would dominate the
 * trace, and the passes are evenly spaced, so they are easy to find.
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <nrf_modem_at.h>

#include "powertest_marker.h"
#include "powertest_modem.h"

#define LOOP_HAS_QUERY (sizeof(CONFIG_POWERTEST_LOOP_AT_CMD) > 1)

/* One application pass: query the modem and, in the development build,
 * print the answer. The answer is read in both builds, so the work on the
 * application core is the same; only the printing is left out.
 */
static void loop_pass(uint32_t pass)
{
	static char resp[64];
	int err;

	err = nrf_modem_at_cmd(resp, sizeof(resp), "%s", CONFIG_POWERTEST_LOOP_AT_CMD);

	if (!IS_ENABLED(CONFIG_PRINTK)) {
		return;
	}
	if (err) {
		printk("[%lld ms] pass %u: %s failed, error %d\n", k_uptime_get(),
		       pass, CONFIG_POWERTEST_LOOP_AT_CMD, err);
		return;
	}
	/* First line of the answer, without the trailing OK */
	resp[strcspn(resp, "\r\n")] = '\0';
	printk("[%lld ms] pass %u: %s\n", k_uptime_get(), pass, resp);
}

int main(void)
{
	printk("LooUQ MTC2-N9151 power test: baseline application loop, RF off (CFUN=0)\n");

	if (pt_marker_init() != 0) {
		return 0;
	}

	/* On failure, do not signal the marker: a capture with no P0.13 pulse is
	 * not a valid baseline.
	 */
	if (pt_modem_rf_off() != 0) {
		printk("Setup failed; test not started\n");
		return 0;
	}

	/* Check the query once before the marker, so a command the modem
	 * rejects is caught here and not during the measurement.
	 */
	if (LOOP_HAS_QUERY) {
		static char resp[64];
		int err = nrf_modem_at_cmd(resp, sizeof(resp), "%s",
					   CONFIG_POWERTEST_LOOP_AT_CMD);

		if (err) {
			printk("%s failed at CFUN=0, error %d; test not started\n",
			       CONFIG_POWERTEST_LOOP_AT_CMD, err);
			return 0;
		}
	}

	printk("Loop: every %d ms, %s; marker in %d s\n",
	       CONFIG_POWERTEST_LOOP_INTERVAL_MS,
	       LOOP_HAS_QUERY ? CONFIG_POWERTEST_LOOP_AT_CMD : "no query",
	       CONFIG_POWERTEST_START_DELAY_S);
	k_sleep(K_SECONDS(CONFIG_POWERTEST_START_DELAY_S));

	pt_marker_signal(&pt_marker_test, "baseline loop start");

	/* The state under test: sleep, wake, query the modem, sleep again. */
	for (uint32_t pass = 1;; pass++) {
		if (CONFIG_POWERTEST_LOOP_INTERVAL_MS > 0) {
			k_msleep(CONFIG_POWERTEST_LOOP_INTERVAL_MS);
		} else {
			k_sleep(K_FOREVER);
		}
		if (LOOP_HAS_QUERY) {
			loop_pass(pass);
		}
	}

	return 0;
}
