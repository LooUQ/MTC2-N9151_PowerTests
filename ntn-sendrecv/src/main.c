/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 *
 * MTC2-N9151 power test 5: NTN send/receive, 128 bytes, TagoIO TIP (UDP).
 *
 * Same as test 3 (cellular-sendrecv), over Skylo NTN, with one difference:
 * the exchange uses RAI, because Skylo needs it to release the connection.
 *
 *   setup (not measured):
 *     modem library init, AT+CFUN=0 (verified), PSM off, eDRX off, APN cid 0
 *     NTN: band lock, fixed device location (no GNSS)
 *     connect, resolve the TagoIO server and open the UDP socket
 *     wait for RRC idle (Skylo releases the setup connection after about
 *     1.5-2 minutes), then CONFIG_POWERTEST_START_DELAY_S
 *   [P0.13] high 500 ms, low, wait 500 ms
 *   RAI_ONE_RESP, send 128-byte TIP PUSH
 *   [P0.14] short pulse (10 ms): send handed to the modem
 *   receive the reply (up to CONFIG_POWERTEST_RECV_TIMEOUT_S)
 *   [P0.14] short pulse (10 ms): reply received (or receive timed out)
 *   RAI_NO_DATA
 *   wait for RRC idle, then CFUN=0 (detach), application loop with RF off
 *
 * Any setup failure stops the test before P0.13, so a capture with no P0.13
 * pulse is not a valid run. Use the measurement build (overlay-power.conf)
 * with the debug probe disconnected and the board power-cycled.
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/socket_ncs.h>
#include <zephyr/sys/printk.h>

#include <modem/lte_lc.h>

#include "powertest_lte.h"
#include "powertest_marker.h"
#include "powertest_modem.h"
#include "powertest_ntn.h"
#include "powertest_tip.h"

BUILD_ASSERT(PT_TIP_HEADER_LEN(CONFIG_POWERTEST_TEST_NAME) <= CONFIG_POWERTEST_PAYLOAD_SIZE,
	     "TIP header (hash, serial, test name) does not fit in the payload size");

static char payload[CONFIG_POWERTEST_PAYLOAD_SIZE + 1];
static char reply[256];

static void set_rai(int fd, int option, const char *what)
{
	if (zsock_setsockopt(fd, ZSOCK_SOL_SOCKET, SO_RAI, &option, sizeof(option)) != 0) {
		printk("Set RAI (%s) failed, errno: %d\n", what, errno);
	}
}

int main(void)
{
	int64_t sent_at;
	ssize_t len;
	int send_errno, recv_errno;
	int fd = -1;
	int payload_len;

	printk("LooUQ MTC2-N9151 power test: NTN send/receive %d bytes (TIP)\n",
	       CONFIG_POWERTEST_PAYLOAD_SIZE);

	if (pt_marker_init() != 0) {
		return 0;
	}

	/* Checks that need no radio come first. */
	if (pt_tip_credentials_check() != 0) {
		return 0;
	}
	payload_len = pt_tip_payload_build(payload, sizeof(payload),
					   CONFIG_POWERTEST_PAYLOAD_SIZE,
					   CONFIG_POWERTEST_TEST_NAME);
	if (payload_len < 0) {
		printk("TIP header does not fit in %d bytes\n", CONFIG_POWERTEST_PAYLOAD_SIZE);
		return 0;
	}

	if (pt_modem_rf_off() != 0 || pt_lte_configure() != 0 || pt_ntn_configure() != 0) {
		printk("Setup failed; test not started\n");
		return 0;
	}

	/* Setup on the network, outside the measured window. */
	if (pt_lte_connect(K_SECONDS(CONFIG_POWERTEST_CONNECT_TIMEOUT_S)) != 0) {
		goto abort;
	}
	pt_lte_log_connection();

	fd = pt_tip_socket_open(CONFIG_POWERTEST_RECV_TIMEOUT_S);
	if (fd < 0) {
		goto abort;
	}

	printk("Waiting up to %d s for RRC idle\n", CONFIG_POWERTEST_RRC_IDLE_TIMEOUT_S);
	if (pt_lte_wait_rrc_idle(K_SECONDS(CONFIG_POWERTEST_RRC_IDLE_TIMEOUT_S)) != 0) {
		printk("RRC still connected\n");
		goto abort;
	}

	printk("Registered and idle; marker in %d s\n", CONFIG_POWERTEST_START_DELAY_S);
	k_sleep(K_SECONDS(CONFIG_POWERTEST_START_DELAY_S));

	/* The exchange under test. */
	pt_marker_signal(&pt_marker_test, "send/receive start");

	/* One reply expected: the modem releases the connection once it has
	 * arrived.
	 */
	set_rai(fd, RAI_ONE_RESP, "one response");
	len = zsock_send(fd, payload, payload_len, 0);
	send_errno = errno;
	sent_at = k_uptime_get();
	/* send() only hands the datagram to the modem: the RRC connection and
	 * uplink follow this pulse on the trace.
	 */
	pt_marker_pulse(&pt_marker_iter, "send handed to modem");
	if (len != payload_len) {
		printk("Send failed, result %d, errno %d\n", (int)len, send_errno);
	}

	/* Receive at once, so nothing delays the reply; the second pulse marks
	 * its arrival (or the end of the receive timeout).
	 */
	len = zsock_recv(fd, reply, sizeof(reply), 0);
	recv_errno = errno;
	pt_marker_pulse(&pt_marker_iter, len > 0 ? "reply received" : "receive ended, no reply");
	pt_tip_log_reply(reply, (int)len, recv_errno, sent_at);

	/* Release now if the reply never came. */
	set_rai(fd, RAI_NO_DATA, "no more data");

	/* Let the release tail into the trace before detaching. */
	if (pt_lte_wait_rrc_idle(K_SECONDS(CONFIG_POWERTEST_RRC_IDLE_TIMEOUT_S)) != 0) {
		printk("RRC still connected; powering off anyway\n");
	}
	printk("[%lld ms] Modem to CFUN=0\n", k_uptime_get());
	(void)lte_lc_power_off();
	zsock_close(fd);
	goto idle;

abort:
	printk("Setup failed; test not started, modem to CFUN=0\n");
	if (fd >= 0) {
		zsock_close(fd);
	}
	(void)lte_lc_power_off();

idle:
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
