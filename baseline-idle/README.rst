MTC2-N9151 Power Test 1: Baseline Idle, RF Off
##############################################

Measures the floor current of the LooUQ MTC2-N9151 (nRF9151 SiP) running an
application loop with the modem library initialized and the modem at minimum
functionality (``AT+CFUN=0``, RF off). Later power tests are compared against
this baseline.

Target: nRF Connect SDK **v3.4.2**, board ``mtc2n9151/nrf9151/ns``
(board definition in ``C:/ncs/loouq``).

Sequence
********

#. Boot. P0.13 (test marker) and P0.14 (iteration marker) are configured as
   outputs, driven low. This test has no iterations, so P0.14 stays low.
#. Modem library init, ``AT+CFUN=0``, then ``AT+CFUN?`` confirms 0.
   If any step fails, the test stops and **no marker is produced**.
#. Wait ``CONFIG_POWERTEST_START_DELAY_S`` (5 s) to arm the instruments.
#. **Marker:** P0.13 high for 500 ms, low, then wait 500 ms.
#. **Power test state:** application loop that sleeps
   ``CONFIG_POWERTEST_LOOP_INTERVAL_MS`` (1000 ms), wakes and sleeps again,
   doing no other work. It runs until reset. Set the interval to 0 to sleep
   forever (no periodic ticks).

The baseline window therefore starts 1000 ms after the P0.13 rising edge.

Builds
******

Two builds from the same source. Run from an nRF Connect SDK v3.4.2 shell
(``nrfutil sdk-manager toolchain launch --ncs-version v3.4.2``):

Development build, with a serial console on UART0 at 115200 baud. Use it only to check the
sequence, **not** for measurement:

.. code-block:: console

   west build -b mtc2n9151/nrf9151/ns -d build_dev . -- -DBOARD_ROOT=C:/ncs/loouq

Measurement build: UART driver, console, printk, logging and TF-M logging
are all compiled out:

.. code-block:: console

   west build -b mtc2n9151/nrf9151/ns -d build_power . -- -DBOARD_ROOT=C:/ncs/loouq -DEXTRA_CONF_FILE=overlay-power.conf

Flash with ``west flash -d build_power``.

Measurement procedure
*********************

#. Flash the ``build_power`` image.
#. **Disconnect the SWD probe** (and any serial adapter) from the board.
#. **Power-cycle the board.** A debug session leaves the nRF9151 debug
   interface powered until power-on reset, adding current that a pin reset
   does not clear.
#. Arm the power analyzer and the logic analyzer (trigger on the P0.13 rising
   edge), and keep the logic analyzer ground common with the board.
#. Measure from 1000 ms after the P0.13 rising edge.

Files
*****

``src/main.c``
   The test sequence.
``prj.conf``
   Test timing parameters.
``overlay-power.conf``
   Measurement-build overrides.
``boards/mtc2n9151_nrf9151_ns.overlay``
   Includes the shared marker pin definitions.

Shared with the other tests, in ``../common``:

``powertest_marker.c/.h``
   Marker helper: ``pt_marker_signal()`` gives the 500 ms high / 500 ms low
   sequence.
``powertest_markers.dtsi``
   Marker pins (alias ``marker-test`` = P0.13, ``marker-iter`` = P0.14).
``powertest_modem.c/.h``
   Modem library init and CFUN=0 check.
``Kconfig.powertest``
   Timing settings (start delay, marker timing, loop interval).
