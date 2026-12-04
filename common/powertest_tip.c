/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdbool.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/printk.h>

#include "powertest_tip.h"

#define TIP_HASH_LEN   16
#define TIP_SERIAL_MAX 100

static bool is_hex(char c)
{
	return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static bool is_serial_char(char c)
{
	return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
	       c == '-' || c == '_';
}

/* The values themselves are never printed: only what is wrong with them. */
int pt_tip_credentials_check(void)
{
	const char *hash = CONFIG_TAGO_HASH;
	const char *serial = CONFIG_TAGO_SERIAL;
	size_t hash_len = strlen(hash);
	size_t serial_len = strlen(serial);
	int err = 0;

	if (hash_len == 0 || serial_len == 0) {
		printk("TagoIO hash/serial not set: copy common/secrets.conf.example to "
		       "common/secrets.conf and rebuild\n");
		return -1;
	}

	if (hash_len != TIP_HASH_LEN) {
		printk("CONFIG_TAGO_HASH is %u characters; the TIP authorization hash is "
		       "exactly %d hex characters%s\n", (unsigned int)hash_len, TIP_HASH_LEN,
		       hash_len == 36 ? " (36 looks like a device token, not the hash)" : "");
		err = -1;
	} else {
		for (size_t i = 0; i < hash_len; i++) {
			if (!is_hex(hash[i])) {
				printk("CONFIG_TAGO_HASH has a non-hex character at position %u\n",
				       (unsigned int)i);
				err = -1;
				break;
			}
		}
	}

	if (serial_len > TIP_SERIAL_MAX) {
		printk("CONFIG_TAGO_SERIAL is %u characters; the maximum is %d\n",
		       (unsigned int)serial_len, TIP_SERIAL_MAX);
		err = -1;
	}
	for (size_t i = 0; i < serial_len; i++) {
		if (!is_serial_char(serial[i])) {
			printk("CONFIG_TAGO_SERIAL has an invalid character at position %u "
			       "(allowed: letters, digits, '-', '_')\n", (unsigned int)i);
			err = -1;
			break;
		}
	}

	return err;
}

int pt_tip_payload_build(char *buf, size_t buf_size, int size, const char *tid)
{
	int n;

	if (size < 2 || buf_size < (size_t)size + 1) {
		return -1;
	}

	n = snprintk(buf, buf_size, "PUSH|%s|%s|[tid=%s;pad=", CONFIG_TAGO_HASH,
		     CONFIG_TAGO_SERIAL, tid);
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
