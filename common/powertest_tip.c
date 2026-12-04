/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/printk.h>

#include "powertest_tip.h"

int pt_tip_credentials_check(void)
{
	if (strlen(CONFIG_TAGO_DEVICE_TOKEN) == 0 || strlen(CONFIG_TAGO_HASH) == 0) {
		printk("TagoIO token/hash not set: copy common/secrets.conf.example to "
		       "common/secrets.conf and rebuild\n");
		return -1;
	}
	return 0;
}

int pt_tip_payload_build(char *buf, size_t buf_size, int size, const char *tid)
{
	int n;

	if (size < 2 || buf_size < (size_t)size + 1) {
		return -1;
	}

	n = snprintk(buf, buf_size, "PUSH|%s|%s|[tid=%s;pad=", CONFIG_TAGO_HASH,
		     CONFIG_TAGO_DEVICE_TOKEN, tid);
	if (n < 0 || n + 1 > size) {
		return -1;
	}

	/* Repeating 0-9 pattern, so truncation is easy to spot on the server. */
	for (int i = 0; n < size - 1; i++) {
		buf[n++] = '0' + (i % 10);
	}
	buf[n++] = ']';
	buf[n] = '\0';
	return n;
}

int pt_tip_socket_open(int recv_timeout_s)
{
	struct zsock_addrinfo hints = {
		.ai_family = NET_AF_INET,
		.ai_socktype = NET_SOCK_DGRAM,
	};
	struct zsock_addrinfo *res;
	struct zsock_timeval recv_timeout = {
		.tv_sec = recv_timeout_s,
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

void pt_tip_log_reply(const char *reply, int len, int err, int64_t sent_at)
{
	if (len > 0) {
		printk("[%lld ms] Reply, %d bytes, read %lld ms after send: %.*s\n",
		       k_uptime_get(), len, k_uptime_get() - sent_at, len, reply);
	} else if (len < 0 && err == EAGAIN) {
		printk("[%lld ms] No reply before the receive timeout\n", k_uptime_get());
	} else {
		printk("Receive failed, result %d, errno %d\n", len, err);
	}
}
