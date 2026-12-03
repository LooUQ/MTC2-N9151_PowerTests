/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 *
 * LTE setup shared by the cellular power tests. Settings come from
 * Kconfig.lte (APN) and the test's prj.conf (network mode, PSM/eDRX modules).
 */

#ifndef POWERTEST_LTE_H_
#define POWERTEST_LTE_H_

#include <zephyr/kernel.h>

/* Initialize the modem library and confirm the modem is at CFUN=0 (RF off).
 * Returns 0 on success.
 */
int pt_modem_rf_off(void);

/* At CFUN=0: request PSM and eDRX off, and set CONFIG_POWERTEST_APN on the
 * default context (cid 0). Sends settings only, no RF activity. Returns 0 on
 * success.
 */
int pt_lte_configure(void);

/* Start the connect (CFUN=1: cell search and attach) and wait up to timeout
 * for network registration. Returns 0 when registered, -ETIMEDOUT, or another
 * negative error. The modem is left as it is on failure.
 */
int pt_lte_connect(k_timeout_t timeout);

/* Wait up to timeout for the network to release the RRC connection. Returns
 * 0 once RRC is idle (immediately if it already is), -ETIMEDOUT otherwise.
 */
int pt_lte_wait_rrc_idle(k_timeout_t timeout);

/* Development build only: print RSRP/RSRQ and AT%XMONITOR. Does nothing when
 * printk is compiled out, so no AT queries run in the measurement build.
 */
void pt_lte_log_connection(void);

#endif /* POWERTEST_LTE_H_ */
