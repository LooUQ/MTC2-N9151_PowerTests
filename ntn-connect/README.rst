MTC2-N9151 Power Test 5: NTN Connect (Skylo)
############################################

Same as test 2 (``cellular-connect``) over Skylo NTN (NTN NB-IoT, Monogoto
APN ``go.mono``): one attach from RF off, then the registered-idle current
after the RRC connection is released.

Target: nRF Connect SDK **v3.4.2**, board ``mtc2n9151/nrf9151/ns``
(board definition in ``C:/ncs/loouq``).

Sequence
********

#. Boot. P0.13 and P0.14 are configured as outputs, driven low.
#. Modem library init, ``AT+CFUN=0`` (confirmed), then at CFUN=0:

   * NTN NB-IoT system mode only, PLMN selection optimization off
   * PSM off, eDRX off, APN ``go.mono`` on the default context (cid 0)
   * band lock ``255`` (``AT%XBANDLOCK``)
   * fixed device location (``AT%LOCATION``), no GNSS. Default: LooUQ,
     Traverse City, MI. Later location requests from the modem are answered
     with the same position.

   If any step fails, the test stops and **no marker is produced**.
#. Wait ``CONFIG_POWERTEST_START_DELAY_S`` (5 s) to arm the instruments.
#. **Marker:** P0.13 high for 500 ms, low, then wait 500 ms.
#. **Power test state**, starting 1000 ms after the P0.13 rising edge:

   * connect: ``CFUN=1``, satellite search, NTN attach
   * **P0.14, short pulse** (10 ms, ``CONFIG_POWERTEST_MARKER_SHORT_MS``):
     registered, the attach is done
   * RRC connected until it is released
   * registered idle, in an application loop that wakes every
     ``CONFIG_POWERTEST_LOOP_INTERVAL_MS`` (1000 ms), until reset

If the modem is not registered within ``CONFIG_POWERTEST_CONNECT_TIMEOUT_S``
(600 s), it is set back to CFUN=0 and the trace drops to the RF-off floor,
with no P0.14 pulse.

Reading the trace
*****************

* **P0.13 + 1000 ms to P0.14:** satellite search and attach. On the bench
  run (outdoors, clean start) this took about 50 s: about 30 s to find the
  cell, then about 20 s of attach signalling.
* **After P0.14:** the RRC connection usually stays up after registration.
  In that run it was not released within 2½ minutes. The drop to
  registered-idle current marks the release.
* The pulse is 10 ms, so set the logic analyzer's sample rate high enough to
  catch it.

No data is sent, so RAI is not used. Earlier NTN testing found that Skylo
needs RAI to release the connection, so the RRC connection after the attach
may stay up for a long time before registered idle begins. The development
build prints the RRC transitions with their times.

Set the device position to where the board actually is
(``CONFIG_POWERTEST_NTN_LATITUDE``, ``_LONGITUDE``, ``_ALTITUDE``); the modem
uses it for satellite Doppler and timing pre-compensation.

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
   edge, also capture P0.14), and keep the logic analyzer ground common with
   the board.
#. The connect starts 1000 ms after the P0.13 rising edge.

Files
*****

``src/main.c``
   The test sequence.
``prj.conf``
   Network mode, APN, NTN band and location, timeouts.
``overlay-power.conf``
   Measurement-build overrides.
``boards/mtc2n9151_nrf9151_ns.overlay``
   Includes the shared marker pin definitions.

Shared with the other tests, in ``../common``: marker helper and pins, LTE
setup (``powertest_lte.c``), NTN setup (``powertest_ntn.c``) and their
Kconfig files.
