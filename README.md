# MTC2-N9151 Power Tests

Power-consumption test applications for the LooUQ MTC2-N9151 (nRF9151 SiP).
Each folder is a standalone Zephyr / nRF Connect SDK application.

- **SDK:** nRF Connect SDK v3.4.2
- **Board:** `mtc2n9151/nrf9151/ns`, built with `-DBOARD_ROOT=C:/ncs/loouq`

| Folder | Test |
|---|---|
| [baseline-idle](baseline-idle/README.rst) | 1. Baseline application loop, RF off (`AT+CFUN=0`) |
| [cellular-connect](cellular-connect/README.rst) | 2. LTE-M network connect from RF off, then registered idle (APN `go.mono`, PSM/eDRX off) |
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
- `Kconfig.powertest`: start delay, marker timing and loop interval, pulled in by each test's `Kconfig` (`rsource`)

To add a test, copy an existing test folder, keep those three hooks, and add a
row to the table above.

**Two builds per test:**

- Development build (`prj.conf`): serial console, for checking the sequence. Do not measure with it.
- Measurement build (`-DEXTRA_CONF_FILE=overlay-power.conf`): UART, console, printk, logging and TF-M logging compiled out.

**Before measuring:** flash the measurement build, disconnect the SWD probe and
serial adapter, then power-cycle the board. A debug session keeps the
nRF9151 debug interface powered until a power-on reset.
