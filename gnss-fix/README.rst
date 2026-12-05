MTC2-N9151 Power Test 4: GNSS Single Fix (Cold Start)
#####################################################

Measures one GNSS position fix on the LooUQ MTC2-N9151 (nRF9151 SiP) with the
internal GNSS receiver, from a cold start, with LTE off. The receiver is then
stopped and RF turned off.

Target: nRF Connect SDK **v3.4.2**, board ``mtc2n9151/nrf9151/ns``
(board definition in ``C:/ncs/loouq``).

Sequence
********

Setup, outside the measured window:

#. Boot. P0.13 and P0.14 are configured as outputs, driven low. This test has
   no iterations, so P0.14 stays low.
#. Modem library init, ``AT+CFUN=0`` (confirmed).
#. ``AT%XCOEX0=1,1,1570,1580``: COEX0 powers the external GNSS LNA while
   the receiver runs, so the LNA current is part of the trace.
#. GNSS-only system mode (``AT%XSYSTEMMODE=0,0,1,0``), ``AT+CFUN=31``
   (GNSS active, receiver not yet started).
#. Single-fix mode, no fix timeout in the receiver.
#. **Cold start:** delete all GNSS data the modem keeps in flash between runs
   (ephemerides, almanacs, time, last fix, clock offset, filter state), so
   every run starts from the same state.
#. Wait ``CONFIG_POWERTEST_START_DELAY_S`` (5 s).

If any setup step fails, the modem is set to CFUN=0 and **no marker is
produced**.

The fix under test:

#. **P0.13:** high 500 ms, low, wait 500 ms.
#. Start the receiver; wait for a valid fix, up to
   ``CONFIG_POWERTEST_GNSS_TIMEOUT_S`` (300 s).
#. Stop the receiver, ``AT+CFUN=0``. The application then idles with RF off,
   as in test 1.

A fix or a timeout both end the same way, so the trace always ends at the
RF-off floor. The development build prints the time to fix (TTFF), position,
altitude and accuracy.

Notes
*****

* A cold start needs open sky. Indoors or with a poor antenna view, expect a
  timeout. Run the development build where you will measure, and check the
  time to fix it reports.
* The 300 s timeout bounds the trace; raise it if cold-start fixes at your
  site take longer.
* No assistance data (A-GNSS) is used, because LTE is off.

Builds
******

Run from an nRF Connect SDK v3.4.2 shell
(``nrfutil sdk-manager toolchain launch --ncs-version v3.4.2``).

Development build, with a serial console on UART0 at 115200 baud. Use it only to check the
sequence, **not** for measurement:

.. code-block:: console

   west build -b mtc2n9151/nrf9151/ns -d build_dev . -- -DBOARD_ROOT=C:/ncs/loouq

Measurement build: UART driver, console, printk, logging and TF-M logging
are all compiled out:

.. code-block:: console

   west build -b mtc2n9151/nrf9151/ns -d build_power . -- -DBOARD_ROOT=C:/ncs/loouq -DEXTRA_CONF_FILE=overlay-power.conf

Measurement procedure
*********************

#. Flash the ``build_power`` image.
#. **Disconnect the SWD probe** (and any serial adapter) from the board.
#. **Power-cycle the board.** A debug session leaves the nRF9151 debug
   interface powered until power-on reset.
#. Arm the power analyzer and the logic analyzer (trigger on the P0.13 rising
   edge), and keep the logic analyzer ground common with the board.
#. The receiver starts 1000 ms after the P0.13 rising edge.

Files
*****

``src/main.c``
   The test sequence and GNSS setup.
``Kconfig``, ``prj.conf``
   Fix timeout, COEX0 command, shared timing settings.
``overlay-power.conf``
   Measurement-build overrides.
``boards/mtc2n9151_nrf9151_ns.overlay``
   Includes the shared marker pin definitions.

Shared with the other tests, in ``../common``: marker helper and pins,
modem start-up (``powertest_modem.c``), ``Kconfig.powertest``.
