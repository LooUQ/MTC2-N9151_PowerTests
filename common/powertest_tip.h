/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 *
 * TagoIO TIP over UDP, shared by the send/receive power tests. Endpoint and
 * credentials come from Kconfig.tagoio and common/secrets.conf.
 */

#ifndef POWERTEST_TIP_H_
#define POWERTEST_TIP_H_

#include <stddef.h>
#include <stdint.h>

/* Length of a TIP PUSH header for test name tid (a string literal):
 *   PUSH|<hash>|<serial>|[tid=<name>;pad=]
 * Use in a BUILD_ASSERT against the payload size.
 */
#define PT_TIP_HEADER_LEN(tid)                                      \
	((sizeof("PUSH|||[tid=;pad=]") - 1) +                        \
	 (sizeof(CONFIG_TAGO_HASH) - 1) + (sizeof(CONFIG_TAGO_SERIAL) - 1) + \
	 (sizeof(tid) - 1))

/* Returns 0 if the TIP credentials are usable: CONFIG_TAGO_HASH is exactly
 * 16 hex characters and CONFIG_TAGO_SERIAL is 1-100 letters, digits, '-' or
 * '_'. Otherwise prints what is wrong (never the values) and returns -1.
 */
int pt_tip_credentials_check(void);

/* Build a TIP PUSH padded to exactly size bytes into buf (buf_size must be at
 * least size + 1):
 *   PUSH|<hash>|<serial>|[tid=<tid>;pad=0123456789...]
 * Returns size, or -1 if the header alone does not fit.
 */
int pt_tip_payload_build(char *buf, size_t buf_size, int size, const char *tid);

/* Resolve the TagoIO server (DNS, so it uses the network) and open a
 * connected UDP socket with a receive timeout. Returns the socket, or -1.
 */
int pt_tip_socket_open(int recv_timeout_s);

/* Development build only: print the outcome of a receive (the reply, a
 * timeout or an error). len and err are recv()'s result and errno.
 */
void pt_tip_log_reply(const char *reply, int len, int err, int64_t sent_at);

#endif /* POWERTEST_TIP_H_ */
