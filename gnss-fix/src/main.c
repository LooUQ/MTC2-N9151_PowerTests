/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 *
 * MTC2-N9151 power test 4: GNSS single fix, cold start.
 *
 * Measures one GNSS position fix from a cold start with the internal GNSS
 * receiver (LTE off), then the receiver is stopped and RF is turned off.
 *
 *   setup (not measured):
 *     modem library init, AT+CFUN=0 (verified)
 *     COEX0 for the external GNSS LNA, GNSS-only system mode, CFUN=31
 *     single-fix mode, delete all stored GNSS data (cold start)
 *     wait CONFIG_POWERTEST_START_DELAY_S
 *   [P0.13] high 500 ms, low, wait 500 ms
 *   start GNSS, wait for a valid fix (up to CONFIG_POWERTEST_GNSS_TIMEOUT_S)
 *   stop GNSS, AT+CFUN=0, application loop with RF off
 *
 * Single fix, no iterations: the P0.14 iteration marker stays low.
 * Any setup failure stops the test before P0.13. Use the measurement build
 * (overlay-power.conf) with the debug probe disconnected and the board
 * power-cycled.
 */

#include <stdlib.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <nrf_modem_at.h>
#include <nrf_modem_gnss.h>

#include "powertest_marker.h"
#include "powertest_modem.h"

/* Everything that can be deleted, for a cold start. EKF state is only
 * supported by newer modem firmware, so it is deleted separately.
 */
#define GNSS_DELETE_ALL                                                      \
	(NRF_MODEM_GNSS_DELETE_EPHEMERIDES | NRF_MODEM_GNSS_DELETE_ALMANACS |  \
	 NRF_MODEM_GNSS_DELETE_IONO_CORRECTION_DATA |                          \
	 NRF_MODEM_GNSS_DELETE_LAST_GOOD_FIX | NRF_MODEM_GNSS_DELETE_GPS_TOW | \
	 NRF_MODEM_GNSS_DELETE_GPS_WEEK | NRF_MODEM_GNSS_DELETE_UTC_DATA |     \
	 NRF_MODEM_GNSS_DELETE_TCXO_OFFSET |                                   \
	 NRF_MODEM_GNSS_DELETE_GPS_TOW_PRECISION)

static K_SEM_DEFINE(fix_sem, 0, 1);
static struct nrf_modem_gnss_pvt_data_frame pvt;

/* Modem library context: on a valid fix, keep it and wake main. */
static void gnss_event_handler(int event)
{
	if (event == NRF_MODEM_GNSS_EVT_PVT &&
	    nrf_modem_gnss_read(&pvt, sizeof(pvt), NRF_MODEM_GNSS_DATA_PVT) == 0 &&
	    (pvt.flags & NRF_MODEM_GNSS_PVT_FLAG_FIX_VALID)) {
		k_sem_give(&fix_sem);
	}
}

/* At CFUN=0: enable the GNSS path and configure a single fix from a cold
 * start. Returns 0 on success.
 */
static int gnss_setup(void)
{
	int err;

	/* COEX0 drives the MTC2-N9151's external GNSS LNA; the modem switches it
	 * by RF frequency once configured. Must be set before any RF activity.
	 */
	if (strlen(CONFIG_POWERTEST_GNSS_COEX0_CMD) > 0) {
		err = nrf_modem_at_printf("%s", CONFIG_POWERTEST_GNSS_COEX0_CMD);
		if (err) {
			printk("COEX0 config failed, type: %d, error: %d\n",
			       nrf_modem_at_err_type(err), nrf_modem_at_err(err));
			return -1;
		}
	}

	/* GNSS only (no LTE), then activate GNSS. The receiver can only be
	 * configured once GNSS is active in the functional mode.
	 */
	err = nrf_modem_at_printf("AT%%XSYSTEMMODE=0,0,1,0");
	if (err == 0) {
		err = nrf_modem_at_printf("AT+CFUN=31");
	}
	if (err) {
		printk("GNSS mode setup failed, type: %d, error: %d\n",
		       nrf_modem_at_err_type(err), nrf_modem_at_err(err));
		return -1;
	}

	if (nrf_modem_gnss_event_handler_set(gnss_event_handler) != 0 ||
	    nrf_modem_gnss_fix_retry_set(0) != 0 ||    /* no timeout: run until stopped */
	    nrf_modem_gnss_fix_interval_set(0) != 0) { /* single-fix mode */
		printk("GNSS configure failed\n");
		return -1;
	}

	/* Cold start: the receiver keeps this data in modem flash between runs. */
	if (nrf_modem_gnss_nv_data_delete(GNSS_DELETE_ALL) != 0) {
		printk("GNSS stored data delete failed\n");
		return -1;
	}
	(void)nrf_modem_gnss_nv_data_delete(NRF_MODEM_GNSS_DELETE_EKF);

	printk("GNSS ready: single fix, cold start, timeout %d s\n",
	       CONFIG_POWERTEST_GNSS_TIMEOUT_S);
	return 0;
}

/* Development build only: print the fix without floating-point printk. */
static void log_fix(int64_t ttff_ms)
{
	int64_t lat_u, lon_u;

	if (!IS_ENABLED(CONFIG_PRINTK)) {
		return;
	}

	lat_u = (int64_t)(pvt.latitude * 1e6);
	lon_u = (int64_t)(pvt.longitude * 1e6);
	printk("[%lld ms] GNSS fix in %lld ms: lat %s%lld.%06lld, lon %s%lld.%06lld, "
	       "alt %d m, accuracy %d m\n", k_uptime_get(), ttff_ms,
	       lat_u < 0 ? "-" : "", llabs(lat_u) / 1000000, llabs(lat_u) % 1000000,
	       lon_u < 0 ? "-" : "", llabs(lon_u) / 1000000, llabs(lon_u) % 1000000,
	       (int)pvt.altitude, (int)pvt.accuracy);
}

int main(void)
{
	int64_t start;

	printk("LooUQ MTC2-N9151 power test: GNSS single fix, cold start\n");

	if (pt_marker_init() != 0) {
		return 0;
	}

	/* On failure, do not signal the marker: a capture with no P0.13 pulse is
	 * not a valid test run.
	 */
	if (pt_modem_rf_off() != 0 || gnss_setup() != 0) {
		printk("Setup failed; test not started\n");
		(void)nrf_modem_at_printf("AT+CFUN=0");
		return 0;
	}

	printk("Marker in %d s\n", CONFIG_POWERTEST_START_DELAY_S);
	k_sleep(K_SECONDS(CONFIG_POWERTEST_START_DELAY_S));

	pt_marker_signal(&pt_marker_test, "GNSS fix start");

	/* The fix under test. */
	k_sem_reset(&fix_sem);
	start = k_uptime_get();
	if (nrf_modem_gnss_start() != 0) {
		printk("GNSS start failed\n");
	} else if (k_sem_take(&fix_sem, K_SECONDS(CONFIG_POWERTEST_GNSS_TIMEOUT_S)) == 0) {
		log_fix(k_uptime_get() - start);
	} else {
		printk("[%lld ms] No fix within %d s\n", k_uptime_get(),
		       CONFIG_POWERTEST_GNSS_TIMEOUT_S);
	}

	(void)nrf_modem_gnss_stop();
	(void)nrf_modem_at_printf("AT+CFUN=0");
	printk("[%lld ms] GNSS stopped, modem at CFUN=0\n", k_uptime_get());

	/* RF off: nothing runs between wakeups. */
	while (1) {
		if (CONFIG_POWERTEST_LOOP_INTERVAL_MS > 0) {
			k_msleep(CONFIG_POWERTEST_LOOP_INTERVAL_MS);
		} else {
			k_sleep(K_FOREVER);
		}
	}

	return 0;
}
