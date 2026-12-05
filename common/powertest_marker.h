/*
 * Copyright (c) 2026 LooUQ, Inc.
 * SPDX-License-Identifier: Apache-2.0
 *
 * Power-test marker GPIOs, shared by the MTC2-N9151 power test applications.
 *
 * A marker signal is a single blocking sequence on one GPIO:
 *
 *       |<- CONFIG_POWERTEST_MARKER_PULSE_MS ->|<- CONFIG_POWERTEST_MARKER_GAP_MS ->|
 *   ____/‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾‾\____________________________________|
 *                                                                                  ^
 *                                       state/event under test starts here --------+
 *
 * so the event under test always starts PULSE + GAP after the rising edge
 * (1000 ms with the defaults), and a capture can be cut relative to it.
 */

#ifndef POWERTEST_MARKER_H_
#define POWERTEST_MARKER_H_

#include <zephyr/drivers/gpio.h>

/* P0.13 (alias marker-test): signalled once, just before the state under test. */
extern const struct gpio_dt_spec pt_marker_test;

/* P0.14 (alias marker-iter): signalled before each iteration of the event
 * under test, in tests that repeat an event. Held low otherwise.
 */
extern const struct gpio_dt_spec pt_marker_iter;

/* Configure every marker GPIO as an output, driven low. Returns 0 on success. */
int pt_marker_init(void);

/* Drive the marker high for CONFIG_POWERTEST_MARKER_PULSE_MS, then low, then
 * wait CONFIG_POWERTEST_MARKER_GAP_MS. Returns when the gap has elapsed.
 */
void pt_marker_signal(const struct gpio_dt_spec *marker, const char *what);

/* Short in-event marker: drive the marker high for
 * CONFIG_POWERTEST_MARKER_SHORT_MS (10 ms), then low, with no gap. For
 * marking a point inside the event under test (for example the hand-off of a
 * send, or the arrival of a reply) without holding up what follows. The
 * rising edge is the marked instant.
 */
void pt_marker_pulse(const struct gpio_dt_spec *marker, const char *what);

#endif /* POWERTEST_MARKER_H_ */
