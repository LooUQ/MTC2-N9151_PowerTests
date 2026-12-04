/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 *
 * Skylo NTN setup shared by the NTN power tests. Settings come from
 * Kconfig.ntn. The NTN NB-IoT system mode itself is set by lte_lc
 * (CONFIG_LTE_NETWORK_MODE_NTN_NBIOT in the test's prj.conf).
 */

#ifndef POWERTEST_NTN_H_
#define POWERTEST_NTN_H_

/* At CFUN=0, after pt_lte_configure(): lock the NTN band list and give the
 * modem the fixed device location (CONFIG_POWERTEST_NTN_LATITUDE/LONGITUDE/
 * ALTITUDE), and answer the modem's later location requests with the same
 * position. Sends settings only, no RF activity. Returns 0 on success.
 */
int pt_ntn_configure(void);

#endif /* POWERTEST_NTN_H_ */
