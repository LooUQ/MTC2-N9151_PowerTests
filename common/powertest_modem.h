/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 *
 * Modem start-up shared by every power test that uses the modem.
 */

#ifndef POWERTEST_MODEM_H_
#define POWERTEST_MODEM_H_

/* Initialize the modem library, set AT+CFUN=0 and confirm it with AT+CFUN?
 * (RF off). Returns 0 on success.
 */
int pt_modem_rf_off(void);

#endif /* POWERTEST_MODEM_H_ */
