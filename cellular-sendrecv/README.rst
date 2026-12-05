MTC2-N9151 Power Test 3: Cellular Send/Receive, 128 Bytes (TagoIO TIP)
#####################################################################

Measures one UDP exchange over LTE-M on the LooUQ MTC2-N9151 (nRF9151 SiP):
a 128-byte TagoIO TIP ``PUSH`` and the server's reply, starting from
registered idle. No RAI is used, so the network's inactivity timer ends the
connection.

Target: nRF Connect SDK **v3.4.2**, board ``mtc2n9151/nrf9151/ns``
(board definition in ``C:/ncs/loouq``).

Sequence
********

Setup, outside the measured window:

#. Boot. P0.13 and P0.14 are configured as outputs, driven low.
#. Checks that need no radio: TagoIO hash and serial are valid (hash: 16 hex characters), payload builds.
#. Modem library init, ``AT+CFUN=0`` (confirmed), then at CFUN=0: PSM off,
   eDRX off, APN ``go.mono`` on the default context (cid 0), LTE-M only.
#. Connect (attach), DNS lookup of the TagoIO server, open the UDP socket.
#. Wait for RRC idle (up to ``CONFIG_POWERTEST_RRC_IDLE_TIMEOUT_S``, 120 s),
   then ``CONFIG_POWERTEST_START_DELAY_S`` (5 s).

If any setup step fails, the modem is set to CFUN=0 and **no marker is
produced**.

Why the test waits for RRC idle before sending
==============================================

The attach and DNS lookup leave an RRC connection up until the network's
inactivity timer releases it. The test waits for that release on purpose:
the exchange then starts from registered idle, as it does for a deployed
device that wakes up to report. The measured cost therefore includes what
every such message pays: getting a connection (random access and RRC
setup), the uplink and downlink, and the release tail.

Sending on the setup connection instead would skip the connection setup and
measure only the first message after an attach. That result would also vary
with how far into the inactivity timer the send happened to land.

The exchange under test:

#. **P0.13:** high 500 ms, low, wait 500 ms.
#. Send the 128-byte TIP ``PUSH``.
#. **P0.14, short pulse #1** (10 ms): the send has been handed to the modem.
#. Receive the reply at once (up to ``CONFIG_POWERTEST_RECV_TIMEOUT_S``, 30 s).
#. **P0.14, short pulse #2** (10 ms): the reply has arrived, or the receive
   timed out.
#. Wait for RRC idle (up to 120 s), so the release tail is in the trace.
#. ``CFUN=0``. The modem detaches from the network, which is a short burst of
   RF activity at the end of the trace. The application then idles with RF off,
   as in test 1.

Reading the trace
*****************

The two short P0.14 pulses split the exchange into three segments:

=============================== ============================================
Segment                         What the radio does
=============================== ============================================
P0.13 + 1000 ms to P0.14 #1     The application builds and hands off the
                                datagram (a few ms).
P0.14 #1 to P0.14 #2            RRC connection setup, uplink, and the server
                                round trip until the reply arrives.
After P0.14 #2                  The release tail: the connection stays up
                                until the network's inactivity timer
                                releases it, then registered idle until
                                CFUN=0 and the detach burst.
=============================== ============================================

* ``send()`` only hands the datagram to the modem, so the RF activity of the
  uplink comes **after** pulse #1.
* Pulse #2 comes right after the modem delivers the reply to the
  application; the downlink RF activity ends just before it. The
  development build prints the time from send to reply.
* If no reply arrives, pulse #2 marks the end of the receive timeout.
* The pulses are 10 ms (``CONFIG_POWERTEST_MARKER_SHORT_MS``), so set the
  logic analyzer's sample rate high enough to catch them.

Payload
*******

A TagoIO TIP ``PUSH``, padded to exactly 128 bytes, the whole UDP payload::

   PUSH|<hash>|<serial>|[tid=CELLSR;pad=0123456789...]

The header must fit in the payload size; the build fails if it does not.

The TagoIO credentials are kept out of git, shared by every test that sends
data. Copy ``../common/secrets.conf.example`` to ``../common/secrets.conf``
and fill in:

* ``CONFIG_TAGO_HASH``: the TagoTiP authorization hash, exactly 16 hex
  characters, from a TagoTiP authorization in TagoIO. Not the device token
  (a 36-character UUID): the server answers ``ACK|ERR|invalid_payload`` to that.
* ``CONFIG_TAGO_SERIAL``: the device's serial in TagoIO.

``CMakeLists.txt`` merges the file into both builds. Without it the build
prints a warning. The test checks both values at boot, prints what is wrong
(never the values) and stops before the marker if either is invalid.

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
   the board. The marker comes after the connect and the RRC release, so
   allow for up to a few minutes after power-on.

Files
*****

``src/main.c``
   The test sequence.
``Kconfig``, ``prj.conf``
   Payload size, test name, timeouts, TagoIO endpoint.
``overlay-power.conf``
   Measurement-build overrides.
``boards/mtc2n9151_nrf9151_ns.overlay``
   Includes the shared marker pin definitions.

Shared with the other tests, in ``../common``: marker helper and pins, LTE
setup (``powertest_lte.c``), TIP payload and socket (``powertest_tip.c``),
``Kconfig.lte``, ``Kconfig.tagoio`` and the TagoIO secrets file.
