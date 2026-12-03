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
#include <modem/nrf_modem_lib.h>
#include <nrf_modem_at.h>

#include "powertest_marker.h"

K_SEM_DEFINE(registered_sem, 0, 1);

static int64_t connect_start_ms;

static void lte_handler(const struct lte_lc_evt *const evt)
{
	switch (evt->type) {
	case LTE_LC_EVT_NW_REG_STATUS:
		printk("[%lld ms] Registration status: %d\n", k_uptime_get(),
		       evt->nw_reg_status);
		if (evt->nw_reg_status == LTE_LC_NW_REG_REGISTERED_HOME ||
		    evt->nw_reg_status == LTE_LC_NW_REG_REGISTERED_ROAMING) {
			k_sem_give(&registered_sem);
		}
		break;
	case LTE_LC_EVT_RRC_UPDATE:
		/* Logged only: the release comes from the network's inactivity
		 * timer and marks the start of the registered-idle part of the
		 * trace.
		 */
		printk("[%lld ms] RRC %s (+%lld ms from connect)\n", k_uptime_get(),
		       evt->rrc_mode == LTE_LC_RRC_MODE_CONNECTED ? "connected" : "idle",
		       k_uptime_get() - connect_start_ms);
		break;
	case LTE_LC_EVT_CELL_UPDATE:
		printk("Cell ID %d, TAC %d\n", evt->cell.id, evt->cell.tac);
		break;
	case LTE_LC_EVT_LTE_MODE_UPDATE:
		printk("LTE mode %d\n", evt->lte_mode);
		break;
	default:
		break;
	}
}

/* Initialize the modem library, hold the modem at CFUN=0 and configure the
 * connection: PSM and eDRX off, APN on cid 0. Returns 0 on success.
 */
static int modem_setup(void)
{
	int cfun = -1;
	int err = nrf_modem_lib_init();

	if (err) {
		printk("Modem library init failed, error: %d\n", err);
		return -1;
	}

	err = nrf_modem_at_printf("AT+CFUN=0");
	if (err ||
	    nrf_modem_at_scanf("AT+CFUN?", "+CFUN: %d", &cfun) != 1 || cfun != 0) {
		printk("Modem not at CFUN=0 (err %d, read %d)\n", err, cfun);
		return -1;
	}

	/* Request PSM and eDRX off so the trace shows plain connected -> idle
	 * behavior. The network can still impose its own DRX cycle.
	 */
	err = lte_lc_psm_req(false);
	if (err) {
		printk("Disable PSM failed, error: %d\n", err);
		return -1;
	}
	err = lte_lc_edrx_req(false);
	if (err) {
		printk("Disable eDRX failed, error: %d\n", err);
		return -1;
	}

	/* The attach uses the default context (cid 0). */
	err = nrf_modem_at_printf("AT+CGDCONT=0,\"IP\",\"%s\"", CONFIG_POWERTEST_APN);
	if (err) {
		printk("Set APN failed, type: %d, error: %d\n",
		       nrf_modem_at_err_type(err), nrf_modem_at_err(err));
		return -1;
	}

	printk("Modem at CFUN=0; LTE-M, APN \"%s\", PSM off, eDRX off\n",
	       CONFIG_POWERTEST_APN);
	return 0;
}

/* Development build only: these AT queries are skipped in the measurement
 * build, where there is no console to show them.
 */
static void log_connection(void)
{
	char resp[192];
	int rsrq, rsrp;

	if (!IS_ENABLED(CONFIG_PRINTK)) {
		return;
	}

	if (nrf_modem_at_scanf("AT+CESQ", "+CESQ: %*d,%*d,%*d,%*d,%d,%d",
			       &rsrq, &rsrp) == 2 && rsrp != 255 && rsrq != 255) {
		/* RSRQ index n means (n / 2 - 19.5) dB; print it in tenths
		 * without floating point.
		 */
		int rsrq_tenths = rsrq * 5 - 195;
		int mag = rsrq_tenths < 0 ? -rsrq_tenths : rsrq_tenths;

		printk("RSRP %d dBm, RSRQ %s%d.%d dB\n", rsrp - 140,
		       rsrq_tenths < 0 ? "-" : "", mag / 10, mag % 10);
	}
	if (nrf_modem_at_cmd(resp, sizeof(resp), "AT%%XMONITOR") == 0) {
		printk("%s", resp);
	}
}

int main(void)
{
	int err;

	printk("LooUQ MTC2-N9151 power test: cellular connect (LTE-M)\n");

	if (pt_marker_init() != 0) {
		return 0;
	}

	/* On failure, do not signal the marker: a capture with no P0.13 pulse is
	 * not a valid test run.
	 */
	if (modem_setup() != 0) {
		printk("Setup failed; test not started\n");
		return 0;
	}

	printk("Connect timeout %d s; marker in %d s\n",
	       CONFIG_POWERTEST_CONNECT_TIMEOUT_S, CONFIG_POWERTEST_START_DELAY_S);
	k_sleep(K_SECONDS(CONFIG_POWERTEST_START_DELAY_S));

	pt_marker_signal(&pt_marker_test, "cellular connect start");

	/* The state under test starts here. */
	connect_start_ms = k_uptime_get();
	err = lte_lc_connect_async(lte_handler);
	if (err) {
		printk("Connect request failed, error: %d\n", err);
		(void)lte_lc_power_off();
	} else if (k_sem_take(&registered_sem,
			      K_SECONDS(CONFIG_POWERTEST_CONNECT_TIMEOUT_S)) != 0) {
		printk("[%lld ms] Not registered within %d s; modem to CFUN=0\n",
		       k_uptime_get(), CONFIG_POWERTEST_CONNECT_TIMEOUT_S);
		(void)lte_lc_power_off();
	} else {
		printk("[%lld ms] Registered in %lld ms\n", k_uptime_get(),
		       k_uptime_get() - connect_start_ms);
		log_connection();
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
