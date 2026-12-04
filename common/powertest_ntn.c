/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdlib.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <modem/ntn.h>
#include <nrf_modem_at.h>

#include "powertest_ntn.h"

static double loc_lat;
static double loc_lon;
static float loc_alt;

/* The modem asks for the location again when it needs a fresher or more
 * accurate one; answer with the same fixed position.
 */
static void ntn_handler(const struct ntn_evt *evt)
{
	if (evt->type != NTN_EVT_LOCATION_REQUEST || !evt->location_request.requested) {
		return;
	}

	printk("[%lld ms] NTN location requested (accuracy %u m)\n", k_uptime_get(),
	       evt->location_request.accuracy);
	if (ntn_location_set(loc_lat, loc_lon, loc_alt,
			     CONFIG_POWERTEST_NTN_LOCATION_VALIDITY_S) != 0) {
		printk("NTN location set failed\n");
	}
}

/* Parse one decimal Kconfig string. Returns 0 on success. */
static int parse_number(const char *str, double *out)
{
	char *end;

	*out = strtod(str, &end);
	return (end == str || *end != '\0') ? -1 : 0;
}

int pt_ntn_configure(void)
{
	double alt;
	int err;

	if (parse_number(CONFIG_POWERTEST_NTN_LATITUDE, &loc_lat) != 0 ||
	    parse_number(CONFIG_POWERTEST_NTN_LONGITUDE, &loc_lon) != 0 ||
	    parse_number(CONFIG_POWERTEST_NTN_ALTITUDE, &alt) != 0) {
		printk("NTN location Kconfig is not numeric\n");
		return -1;
	}
	loc_alt = (float)alt;

	ntn_register_handler(ntn_handler);

	/* Band lock must be set at CFUN=0 (else +CME ERROR 518). */
	err = nrf_modem_at_printf("AT%%XBANDLOCK=2,,\"%s\"", CONFIG_POWERTEST_NTN_BAND_LIST);
	if (err) {
		printk("NTN band lock failed, type: %d, error: %d\n",
		       nrf_modem_at_err_type(err), nrf_modem_at_err(err));
		return -1;
	}

	/* Location up front, so the first attach can pre-compensate Doppler and
	 * timing without waiting for a location request.
	 */
	err = nrf_modem_at_printf("AT%%LOCATION=2,\"%s\",\"%s\",\"%s\",%d,%d",
				  CONFIG_POWERTEST_NTN_LATITUDE,
				  CONFIG_POWERTEST_NTN_LONGITUDE,
				  CONFIG_POWERTEST_NTN_ALTITUDE,
				  CONFIG_POWERTEST_NTN_LOCATION_ACCURACY_M,
				  CONFIG_POWERTEST_NTN_LOCATION_VALIDITY_S);
	if (err) {
		printk("NTN location set failed, type: %d, error: %d\n",
		       nrf_modem_at_err_type(err), nrf_modem_at_err(err));
		return -1;
	}

	printk("NTN: bands %s, location %s, %s, %s m\n", CONFIG_POWERTEST_NTN_BAND_LIST,
	       CONFIG_POWERTEST_NTN_LATITUDE, CONFIG_POWERTEST_NTN_LONGITUDE,
	       CONFIG_POWERTEST_NTN_ALTITUDE);
	return 0;
}
