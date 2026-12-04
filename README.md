# MTC2-N9151 Power Tests

Power-consumption test applications for the LooUQ MTC2-N9151 (nRF9151 SiP).
Each folder is a standalone Zephyr / nRF Connect SDK application.

- **SDK:** nRF Connect SDK v3.4.2
- **Board:** `mtc2n9151/nrf9151/ns`, built with `-DBOARD_ROOT=C:/ncs/loouq`

| Folder | Test |
|---|---|
| [baseline-idle](baseline-idle/README.rst) | 1. Baseline application loop, RF off (`AT+CFUN=0`): modem query (`AT%XVBAT`) every 1 s |
| [cellular-connect](cellular-connect/README.rst) | 2. LTE-M network connect from RF off, then registered idle (APN `go.mono`, PSM/eDRX off) |
| [cellular-sendrecv](cellular-sendrecv/README.rst) | 3. LTE-M send/receive, one 128-byte TagoIO TIP exchange from registered idle, no RAI; P0.14 between send and receive |
| [ntn-connect](ntn-connect/README.rst) | 4. Test 2 over Skylo NTN: attach from RF off, then registered idle (fixed location, no GNSS) |
| [ntn-sendrecv](ntn-sendrecv/README.rst) | 5. Test 3 over Skylo NTN: one 128-byte TIP exchange, **with RAI** (Skylo needs it to release the connection) |
| [gnss-fix](gnss-fix/README.rst) | 6. GNSS single fix, cold start (stored GNSS data deleted each run), LTE off, then RF off |
| [common](common) | Shared code used by every test (not a test) |

## Common conventions

**Marker GPIOs**, for lining up the logic analyzer with the current trace.
Each signal is 500 ms high, then 500 ms low, before the event it marks:

| Pin | Alias | Marks |
|---|---|---|
| P0.13 | `marker-test` | Start of the state under test (once) |
| P0.14 | `marker-iter` | Each iteration of the event under test (tests with iterations) |

The pins, the helper (`pt_marker_signal()`) and the shared timing Kconfig live
once in [common](common):

- `powertest_marker.c/.h`: marker helper, added to each test by its `CMakeLists.txt`
- `powertest_markers.dtsi`: marker pins, included by each test's `boards/mtc2n9151_nrf9151_ns.overlay`
- `powertest_flash.dtsi`: flash layout with no bootloader (TF-M at 0x0, application at 0x40000), included by the same overlay. NCS v3.4.x takes the layout from devicetree, and the default nRF91 layout reserves 0x0 for MCUboot. Without this file the image has nothing at 0x0 and the board doesn't boot, or runs whatever an earlier project left there.
- `Kconfig.powertest`: start delay, marker timing and loop interval, pulled in by each test's `Kconfig` (`rsource`)

Tests that use the modem also use:

- `powertest_modem.c/.h`: modem library init, modem to CFUN=0 (confirmed)

Cellular tests also use:

- `powertest_lte.c/.h`: LTE setup (PSM/eDRX off, APN), connect, wait for RRC idle
- `Kconfig.lte`: APN and connect timeout

NTN tests also use:

- `powertest_ntn.c/.h`: band lock, fixed device location, answers the modem's location requests
- `Kconfig.ntn`: band list and device position (default: LooUQ, Traverse City, MI)

Tests that send data to TagoIO (TIP over UDP) also use `powertest_tip.c/.h`
(payload, socket), `Kconfig.tagoio` and `common/secrets.conf`, which holds the TIP authorization hash and device serial and is ignored by
git. Copy `common/secrets.conf.example` to `common/secrets.conf` and fill it
in.

To add a test, copy an existing test folder, keep its hooks into `common`, and
add a row to the table above.

**Two builds per test:**

- Development build (`prj.conf`): serial console, for checking the sequence. Do not measure with it.
- Measurement build (`-DEXTRA_CONF_FILE=overlay-power.conf`): UART, console, printk, logging and TF-M logging compiled out.

**Before measuring:** flash the measurement build, disconnect the SWD probe and
serial adapter, then power-cycle the board. A debug session keeps the
nRF9151 debug interface powered until a power-on reset.
