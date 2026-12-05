/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include "powertest_marker.h"

/* Pin assignment comes from the alias in boards/<board>.overlay. */
const struct gpio_dt_spec pt_marker_test =
	GPIO_DT_SPEC_GET(DT_ALIAS(marker_test), gpios);
const struct gpio_dt_spec pt_marker_iter =
	GPIO_DT_SPEC_GET(DT_ALIAS(marker_iter), gpios);

int pt_marker_init(void)
{
	const struct gpio_dt_spec *markers[] = { &pt_marker_test, &pt_marker_iter };

	for (size_t i = 0; i < ARRAY_SIZE(markers); i++) {
		if (!gpio_is_ready_dt(markers[i]) ||
		    gpio_pin_configure_dt(markers[i], GPIO_OUTPUT_INACTIVE) != 0) {
			printk("Marker GPIO P0.%02u init failed\n", markers[i]->pin);
			return -1;
		}
	}
	return 0;
}

void pt_marker_signal(const struct gpio_dt_spec *marker, const char *what)
{
	/* Print before the rising edge so console output (development build only)
	 * never lands inside the marker or the gap.
	 */
	printk("[%lld ms] MARKER P0.%02u: %s\n", k_uptime_get(), marker->pin, what);

	gpio_pin_set_dt(marker, 1);
	k_msleep(CONFIG_POWERTEST_MARKER_PULSE_MS);
	gpio_pin_set_dt(marker, 0);
	k_msleep(CONFIG_POWERTEST_MARKER_GAP_MS);
}

void pt_marker_pulse(const struct gpio_dt_spec *marker, const char *what)
{
	int64_t at = k_uptime_get();

	gpio_pin_set_dt(marker, 1);
	k_msleep(CONFIG_POWERTEST_MARKER_SHORT_MS);
	gpio_pin_set_dt(marker, 0);

	/* Print after the falling edge, so console output (development build only)
	 * never delays the edge the trace is aligned on.
	 */
	printk("[%lld ms] MARKER P0.%02u (short): %s\n", at, marker->pin, what);
}
