# MTC2-N9151 Power Tests

Power-consumption test applications for the LooUQ MTC2-N9151 (nRF9151 SiP).
Each folder is a standalone Zephyr / nRF Connect SDK application.

**Results:** the measurement results are in the
[MTC2-N9151 power test results PDF](https://drive.google.com/file/d/1fMZ9HVPxXt8_WZN7XZ9yBSTIg7amLLNt/view?usp=drive_link)
on the LooUQ Google Drive.

- **SDK:** nRF Connect SDK v3.4.2
- **Board:** `mtc2n9151/nrf9151/ns`, built with `-DBOARD_ROOT=C:/ncs/loouq`

| Folder | Test |
|---|---|
| [baseline-idle](baseline-idle/README.rst) | 1. Baseline application loop, RF off (`AT+CFUN=0`): modem query (`AT%XVBAT`) every 1 s |
| [cellular-connect](cellular-connect/README.rst) | 2. LTE-M network connect from RF off, then registered idle (APN `go.mono`, PSM/eDRX off) |
| [cellular-sendrecv](cellular-sendrecv/README.rst) | 3. LTE-M send/receive, one 128-byte TagoIO TIP exchange, no RAI. Setup waits for the network to release the attach connection, so the exchange starts from registered idle and includes the connection setup each reporting cycle pays; short P0.14 pulses at send hand-off and reply arrival |
| [gnss-fix](gnss-fix/README.rst) | 4. GNSS single fix, cold start (stored GNSS data deleted each run), LTE off, then RF off |
| [ntn-connect](ntn-connect/README.rst) | 5. Test 2 over Skylo NTN: attach from RF off, then registered idle (fixed location, no GNSS); short P0.14 pulse at registration |
| [ntn-sendrecv](ntn-sendrecv/README.rst) | 6. Test 3 over Skylo NTN: one 128-byte TIP exchange from registered idle, **with RAI** (Skylo needs it to release the connection). The wait for the release of the attach connection puts the marker 2-3 minutes after power-on |
| [common](common) | Shared code used by every test (not a test) |

## Common conventions

**Marker GPIOs**, for lining up the logic analyzer with the current trace.
A full marker is 500 ms high, then 500 ms low, before the event it marks
(`pt_marker_signal()`); a short marker is a single 10 ms pulse inside the
event (`pt_marker_pulse()`):

| Pin | Alias | Marks |
|---|---|---|
| P0.13 | `marker-test` | Start of the state under test (once) |
| P0.14 | `marker-iter` | Points inside the event under test. Tests 3 and 6 use two short 10 ms pulses (`pt_marker_pulse()`), at send hand-off and at reply arrival, without the 500 ms gap. Test 5 uses one short pulse at registration. |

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

## Debug port (APPROTECT) and flashing

**Short version:** once a board has run a **measurement build**, its debug
port is closed. Before the next flash, recover it and write UICR (commands
below), then flash. This is expected, not a fault.

### Why the debug port closes

The nRF9151 opens its debug port only when both conditions hold:

1. **Hardware:** UICR.APPROTECT and UICR.SECUREAPPROTECT hold the
   "unprotected" value `0x50FA50FA`. An erased UICR, as `nrfutil device
   recover` leaves it, reads as protected.
2. **Software:** the firmware writes `APPROTECT.DISABLE` at boot. These builds
   do that by default (`CONFIG_NRF_APPROTECT_USE_UICR`).

On top of that, **nRF9151 Errata 36** ("Access port gets locked in WFI and
WFE"): the `APPROTECT.DISABLE` registers are not retained in SYSTEM ON IDLE,
so the port closes as soon as the chip reaches its deepest idle state.

| Build | Deepest idle reached? | Debug port while running |
|---|---|---|
| Development (`prj.conf`) | No: the UART receiver keeps the chip out of it | Open, if UICR is set |
| Measurement (`overlay-power.conf`, `CONFIG_SERIAL=n`) | Yes, within about a second of boot | **Closed** |

Nordic's workaround, constant-latency mode, keeps the registers but raises
the idle current, so it does not belong in a power test. For measurement, a
closed debug port is what we want anyway: no debug logic stays powered.

The symptom is that the next flash fails with "the target must be
recovered", or `nrfutil device protection-get` reports "Debug access is
currently disabled".

### Recover and flash

Use this whenever the debug port is closed: after a measurement build has
run, on a new board, or if a flash says the target must be recovered.

```console
nrfutil device recover --serial-number <J-Link S/N>
nrfutil device program --serial-number <J-Link S/N> --firmware common/uicr_unprotect.hex --options chip_erase_mode=ERASE_NONE,verify=VERIFY_READ
nrfutil device x-read --serial-number <J-Link S/N> --address 0x00FF8000 --bytes 4 --direct
nrfutil device x-read --serial-number <J-Link S/N> --address 0x00FF802C --bytes 4 --direct
west flash -d <test>/build_dev     # or build_power
```

- `recover` erases application flash, UICR and RAM. It does **not** erase the
  modem firmware. On these test boards nothing else is lost.
- [common/uicr_unprotect.hex](common/uicr_unprotect.hex) writes `0x50FA50FA`
  to UICR.APPROTECT (0x00FF8000) and UICR.SECUREAPPROTECT (0x00FF802C). Both
  reads must return `50FA50FA`.
- Without the UICR step, a development build still runs, but its debug port
  closes at the next power cycle.
- `west flash` erases only the ranges the image touches, and the images
  contain no UICR data, so UICR survives later flashes.

`nrfutil device protection-get --serial-number <J-Link S/N>` shows the current
state.

References: [nRF9151 Errata 36](https://docs.nordicsemi.com/bundle/errata_nRF9151_Rev2/page/ERR/nRF9151/Rev2/latest/anomaly_151_36.html),
[nRF9151 access port protection](https://docs.nordicsemi.com/bundle/ps_nrf9151/page/dif.html),
[NCS: Managing access port protection](https://docs.nordicsemi.com/bundle/ncs-latest/page/nrf/security/ap_protect.html).
