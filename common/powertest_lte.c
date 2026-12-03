/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/printk.h>

#include <modem/lte_lc.h>
#include <modem/nrf_modem_lib.h>
#include <nrf_modem_at.h>

#include "powertest_lte.h"

static K_SEM_DEFINE(registered_sem, 0, 1);
static K_SEM_DEFINE(rrc_idle_sem, 0, 1);
static atomic_t rrc_connected;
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
	case LTE_LC_EVT_RRC_UPDATE: {
		bool connected = (evt->rrc_mode == LTE_LC_RRC_MODE_CONNECTED);

		atomic_set(&rrc_connected, connected);
		printk("[%lld ms] RRC %s (+%lld ms from connect)\n", k_uptime_get(),
		       connected ? "connected" : "idle",
		       k_uptime_get() - connect_start_ms);
		if (!connected) {
			k_sem_give(&rrc_idle_sem);
		}
		break;
	}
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

int pt_modem_rf_off(void)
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
	return 0;
}

int pt_lte_configure(void)
{
	/* lte_lc's modem-init hook already applies CONFIG_LTE_PSM_REQ=n and
	 * CONFIG_LTE_EDRX_REQ=n; request them off again so the test does not
	 * depend on those defaults. The network still sets the idle DRX cycle.
	 */
	int err = lte_lc_psm_req(false);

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

	printk("Modem at CFUN=0; APN \"%s\", PSM off, eDRX off\n", CONFIG_POWERTEST_APN);
	return 0;
}

int pt_lte_connect(k_timeout_t timeout)
{
	int err;

	k_sem_reset(&registered_sem);
	connect_start_ms = k_uptime_get();

	err = lte_lc_connect_async(lte_handler);
	if (err) {
		printk("Connect request failed, error: %d\n", err);
		return err;
	}

	if (k_sem_take(&registered_sem, timeout) != 0) {
		printk("[%lld ms] Not registered in time\n", k_uptime_get());
		return -ETIMEDOUT;
	}

	printk("[%lld ms] Registered in %lld ms\n", k_uptime_get(),
	       k_uptime_get() - connect_start_ms);
	return 0;
}

int pt_lte_wait_rrc_idle(k_timeout_t timeout)
{
	/* Reset before checking, so an idle event that lands in between is not
	 * lost.
	 */
	k_sem_reset(&rrc_idle_sem);
	if (!atomic_get(&rrc_connected)) {
		return 0;
	}
	return k_sem_take(&rrc_idle_sem, timeout) == 0 ? 0 : -ETIMEDOUT;
}

void pt_lte_log_connection(void)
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
