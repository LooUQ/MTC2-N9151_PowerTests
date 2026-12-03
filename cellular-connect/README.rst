MTC2-N9151 Power Test 2: Cellular Connect (LTE-M)
#################################################

Measures one LTE-M network attach on the LooUQ MTC2-N9151 (nRF9151 SiP),
starting from RF off, then the registered-idle current after the network
releases the RRC connection.

Target: nRF Connect SDK **v3.4.2**, board ``mtc2n9151/nrf9151/ns``
(board definition in ``C:/ncs/loouq``).

Sequence
********

#. Boot. P0.13 (test marker) and P0.14 (iteration marker) are configured as
   outputs, driven low. This test has no iterations, so P0.14 stays low.
#. Modem library init, ``AT+CFUN=0`` (confirmed with ``AT+CFUN?``), then at
   CFUN=0: PSM off (``AT+CPSMS=0``), eDRX off (``AT+CEDRXS``), APN
   ``go.mono`` on the default context (``AT+CGDCONT=0``).
   If any step fails, the test stops and **no marker is produced**.
#. Wait ``CONFIG_POWERTEST_START_DELAY_S`` (5 s) to arm the instruments.
#. **Marker:** P0.13 high for 500 ms, low, then wait 500 ms.
#. **Power test state**, starting 1000 ms after the P0.13 rising edge:

   * connect: ``CFUN=1``, cell search, LTE-M attach (system mode LTE-M only)
   * RRC connected until the network's inactivity timer releases it
   * registered idle, in an application loop that wakes every
     ``CONFIG_POWERTEST_LOOP_INTERVAL_MS`` (1000 ms), until reset

If the modem is not registered within ``CONFIG_POWERTEST_CONNECT_TIMEOUT_S``
(600 s), it is set back to CFUN=0 and the trace drops to the RF-off floor of
test 1 (baseline-idle). Use the development build to see why.

PSM and eDRX are requested off, but the network still sets the idle-mode
paging (DRX) cycle, so the registered-idle current depends on the network.

Development build output
************************

The development build prints registration status changes, RRC connected/idle
transitions with their time from the start of the connect, the time to
register, RSRP/RSRQ and ``AT%XMONITOR``. Use it to confirm the SIM attaches
and to see when the network releases the RRC connection, so you know where
the registered-idle part of the trace begins.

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
#. The connect starts 1000 ms after the P0.13 rising edge.

Files
*****

``src/main.c``
   The test sequence.
``prj.conf``
   Network mode, APN, connect timeout, and the shared timing settings.
``overlay-power.conf``
   Measurement-build overrides.
``boards/mtc2n9151_nrf9151_ns.overlay``
   Includes the shared marker pin definitions.

Shared with the other tests, in ``../common``: marker helper and pins, LTE
setup and connect (``powertest_lte.c``), ``Kconfig.powertest`` and
``Kconfig.lte`` (APN, connect timeout).
