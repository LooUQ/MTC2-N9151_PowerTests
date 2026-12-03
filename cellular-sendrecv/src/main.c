/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 *
 * MTC2-N9151 power test 3: cellular send/receive, 128 bytes, TagoIO TIP (UDP).
 *
 * Measures one UDP exchange over LTE-M, starting from registered idle, with
 * no RAI: the network's inactivity timer ends the connection.
 *
 *   setup (not measured):
 *     modem library init, AT+CFUN=0 (verified), PSM off, eDRX off, APN cid 0
 *     connect (LTE-M), resolve the TagoIO server and open the UDP socket
 *     wait for RRC idle, then CONFIG_POWERTEST_START_DELAY_S
 *   [P0.13] high 500 ms, low, wait 500 ms
 *   send 128-byte TIP PUSH
 *   [P0.14] high 500 ms, low, wait 500 ms
 *   receive the reply (up to CONFIG_POWERTEST_RECV_TIMEOUT_S)
 *   wait for RRC idle, then CFUN=0 (detach), application loop with RF off
 *
 * Any setup failure stops the test before P0.13, so a capture with no P0.13
 * pulse is not a valid run. Use the measurement build (overlay-power.conf)
 * with the debug probe disconnected and the board power-cycled.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/printk.h>

#include <modem/lte_lc.h>

#include "powertest_lte.h"
#include "powertest_marker.h"

/* TIP PUSH payload, padded to exactly CONFIG_POWERTEST_PAYLOAD_SIZE bytes:
 *   PUSH|<hash>|<token>|[tid=<name>;pad=0123456789...]
 */
#define TIP_OVERHEAD (sizeof("PUSH|||[tid=;pad=]") - 1)
BUILD_ASSERT(TIP_OVERHEAD + (sizeof(CONFIG_TAGO_HASH) - 1) +
	     (sizeof(CONFIG_TAGO_DEVICE_TOKEN) - 1) +
	     (sizeof(CONFIG_POWERTEST_TEST_NAME) - 1) <= CONFIG_POWERTEST_PAYLOAD_SIZE,
	     "TIP header (hash, token, test name) does not fit in the payload size");

static char payload[CONFIG_POWERTEST_PAYLOAD_SIZE + 1];

/* Returns the payload length (CONFIG_POWERTEST_PAYLOAD_SIZE), or -1. */
static int build_payload(void)
{
	const int size = CONFIG_POWERTEST_PAYLOAD_SIZE;
	int n = snprintk(payload, sizeof(payload), "PUSH|%s|%s|[tid=%s;pad=",
			 CONFIG_TAGO_HASH, CONFIG_TAGO_DEVICE_TOKEN,
			 CONFIG_POWERTEST_TEST_NAME);

	if (n < 0 || n + 1 > size) {
		return -1;
	}

	/* Repeating 0-9 pattern, so truncation is easy to spot on the server. */
	for (int i = 0; n < size - 1; i++) {
		payload[n++] = '0' + (i % 10);
	}
	payload[n++] = ']';
	payload[n] = '\0';
	return n;
}

/* Resolve the server and open a connected UDP socket with a receive timeout.
 * DNS uses the network, so this runs in setup, before the RRC-idle wait.
 * Returns the socket, or -1.
 */
static int udp_socket_open(void)
{
	struct zsock_addrinfo hints = {
		.ai_family = NET_AF_INET,
		.ai_socktype = NET_SOCK_DGRAM,
	};
	struct zsock_addrinfo *res;
	struct zsock_timeval recv_timeout = {
		.tv_sec = CONFIG_POWERTEST_RECV_TIMEOUT_S,
	};
	int fd, err;

	err = zsock_getaddrinfo(CONFIG_TAGO_SERVER_ADDRESS, NULL, &hints, &res);
	if (err) {
		printk("DNS lookup of %s failed, error: %d\n",
		       CONFIG_TAGO_SERVER_ADDRESS, err);
		return -1;
	}
	((struct net_sockaddr_in *)res->ai_addr)->sin_port =
		net_htons(CONFIG_TAGO_SERVER_PORT);

	fd = zsock_socket(NET_AF_INET, NET_SOCK_DGRAM, NET_IPPROTO_UDP);
	if (fd < 0) {
		printk("Create socket failed, errno: %d\n", errno);
		zsock_freeaddrinfo(res);
		return -1;
	}

	err = zsock_setsockopt(fd, ZSOCK_SOL_SOCKET, ZSOCK_SO_RCVTIMEO,
			       &recv_timeout, sizeof(recv_timeout));
	if (err == 0) {
		err = zsock_connect(fd, res->ai_addr, res->ai_addrlen);
	}
	zsock_freeaddrinfo(res);

	if (err) {
		printk("Socket setup failed, errno: %d\n", errno);
		zsock_close(fd);
		return -1;
	}

	printk("UDP socket to %s:%d\n", CONFIG_TAGO_SERVER_ADDRESS,
	       CONFIG_TAGO_SERVER_PORT);
	return fd;
}

int main(void)
{
	static char reply[256];
	int64_t sent_at;
	ssize_t len;
	int fd = -1;
	int payload_len;

	printk("LooUQ MTC2-N9151 power test: cellular send/receive %d bytes (TIP)\n",
	       CONFIG_POWERTEST_PAYLOAD_SIZE);

	if (pt_marker_init() != 0) {
		return 0;
	}

	/* Checks that need no radio come first. */
	if (strlen(CONFIG_TAGO_DEVICE_TOKEN) == 0 || strlen(CONFIG_TAGO_HASH) == 0) {
		printk("TagoIO token/hash not set: copy common/secrets.conf.example to "
		       "common/secrets.conf and rebuild\n");
		return 0;
	}
	payload_len = build_payload();
	if (payload_len < 0) {
		printk("TIP header does not fit in %d bytes\n", CONFIG_POWERTEST_PAYLOAD_SIZE);
		return 0;
	}

	if (pt_modem_rf_off() != 0 || pt_lte_configure() != 0) {
		printk("Setup failed; test not started\n");
		return 0;
	}

	/* Setup on the network, outside the measured window. */
	if (pt_lte_connect(K_SECONDS(CONFIG_POWERTEST_CONNECT_TIMEOUT_S)) != 0) {
		goto abort;
	}
	pt_lte_log_connection();

	fd = udp_socket_open();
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

	len = zsock_send(fd, payload, payload_len, 0);
	sent_at = k_uptime_get();
	if (len != payload_len) {
		printk("Send failed, result %d, errno %d\n", (int)len, errno);
	}

	pt_marker_signal(&pt_marker_iter, "between send and receive");

	len = zsock_recv(fd, reply, sizeof(reply) - 1, 0);
	if (len > 0) {
		reply[len] = '\0';
		printk("[%lld ms] Reply, %d bytes, read %lld ms after send: %s\n",
		       k_uptime_get(), (int)len, k_uptime_get() - sent_at, reply);
	} else if (len < 0 && errno == EAGAIN) {
		printk("[%lld ms] No reply within %d s\n", k_uptime_get(),
		       CONFIG_POWERTEST_RECV_TIMEOUT_S);
	} else {
		printk("Receive failed, result %d, errno %d\n", (int)len, errno);
	}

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
