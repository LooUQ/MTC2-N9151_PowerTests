MTC2-N9151 Power Test 5: NTN Send/Receive, 128 Bytes (TagoIO TIP)
#################################################################

Same as test 3 (``cellular-sendrecv``) over Skylo NTN (NTN NB-IoT, Monogoto
APN ``go.mono``): one 128-byte TagoIO TIP ``PUSH`` and the server's reply,
starting from registered idle.

**One difference from test 3:** the exchange uses RAI (Release Assistance
Indication), because Skylo needs it to release the connection.

Target: nRF Connect SDK **v3.4.2**, board ``mtc2n9151/nrf9151/ns``
(board definition in ``C:/ncs/loouq``).

Sequence
********

Setup, outside the measured window:

#. Boot. P0.13 and P0.14 are configured as outputs, driven low.
#. Checks that need no radio: TagoIO hash and serial are valid (hash: 16 hex characters), payload builds.
#. Modem library init, ``AT+CFUN=0`` (confirmed), then at CFUN=0: NTN NB-IoT
   only, PSM off, eDRX off, APN ``go.mono`` on cid 0, band lock ``255``,
   fixed device location (no GNSS), RAI enabled (``AT%RAI``).
#. Connect (attach), DNS lookup of the TagoIO server, open the UDP socket.
#. Wait for RRC idle (up to ``CONFIG_POWERTEST_RRC_IDLE_TIMEOUT_S``, 600 s),
   then ``CONFIG_POWERTEST_START_DELAY_S`` (5 s).

If any setup step fails, the modem is set to CFUN=0 and **no marker is
produced**.

Why the test waits for RRC idle before sending
==============================================

As in test 3: the exchange starts from registered idle, as it does for a
deployed device that wakes up to report, so the measured cost includes
getting a connection over the satellite (sync, random access, RRC setup), the
uplink and downlink, and the release tail. Sending on the setup connection
would measure only the first message after an attach.

On Skylo this wait is long: the network held the setup connection about
1.5-2 minutes after registration in bench runs (see `Setup wait: the marker comes minutes
after power-on`_). A deployed device pays that hold only after its first
attach, and avoids it after each message by sending with RAI, as this test
does.

The exchange under test:

#. **P0.13:** high 500 ms, low, wait 500 ms.
#. Set ``RAI_ONE_RESP`` on the socket, then send the 128-byte TIP ``PUSH``.
#. **P0.14, short pulse #1** (10 ms): the send has been handed to the modem.
#. Receive the reply at once (up to ``CONFIG_POWERTEST_RECV_TIMEOUT_S``, 60 s).
#. **P0.14, short pulse #2** (10 ms): the reply has arrived, or the receive
   timed out. Then set ``RAI_NO_DATA``.
#. Wait for RRC idle (up to 600 s), so the release tail is in the trace.
#. ``CFUN=0``. The modem detaches (a short burst of RF activity at the end of
   the trace), then the application idles with RF off.

Reading the trace
*****************

As in test 3, the two short P0.14 pulses split the exchange:

* **P0.13 + 1000 ms to P0.14 #1:** the application hands off the datagram (a
  few ms).
* **P0.14 #1 to P0.14 #2:** connection setup over the satellite link, uplink,
  and the server round trip until the reply arrives. The development build
  prints the time from send to reply.
* **After P0.14 #2:** with ``RAI_ONE_RESP``, the modem releases the connection
  as soon as the reply has arrived, so the release tail is short. If no reply
  came, pulse #2 marks the end of the receive timeout, and ``RAI_NO_DATA``
  then releases the connection.
* The pulses are 10 ms (``CONFIG_POWERTEST_MARKER_SHORT_MS``), so set the
  logic analyzer's sample rate high enough to catch them.

Setup wait: the marker comes minutes after power-on
***************************************************

Skylo keeps the connection from the attach and DNS lookup up until its own
inactivity timer runs out: 92 s and 112 s after registration in two
development runs, about 85 s in a measurement run. P0.13 therefore came 2-3
minutes after power-on. Record for at least
4 minutes.

On the trace, that connection looks like idle paging, about 30 mA every 2 s
on a µA floor, but the period gives it away: 2.048 s is a connected-mode DRX
cycle, while NB-IoT idle paging cycles are 1.28, 2.56, 5.12 or 10.24 s.

Setting ``RAI_NO_DATA`` on the socket in setup did not shorten this: RAI is
signalled with uplink data, and setup sends none. If the 600 s RRC-idle wait
runs out, the test stops before P0.13 with the modem at CFUN=0, and the trace
drops to the RF-off floor.

Bench timings of the exchange (two development runs): about 4.5-5.4 s from
P0.14 #1 to RRC connected, 9.9-11.2 s from send to reply, and 1.74 s from
the reply to RRC idle.

Payload and credentials
***********************

As in test 3: a TIP ``PUSH`` padded to exactly 128 bytes, the whole UDP
payload, with test name ``NTNSR``::

   PUSH|<hash>|<serial>|[tid=NTNSR;pad=0123456789...]

The TagoIO hash and serial come from ``../common/secrets.conf`` (ignored by
git). Copy ``../common/secrets.conf.example`` to ``../common/secrets.conf``
and fill it in. The build fails if the header does not fit in 128 bytes.

Set the device position to where the board actually is
(``CONFIG_POWERTEST_NTN_LATITUDE``, ``_LONGITUDE``, ``_ALTITUDE``).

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
   the board. The marker comes after the attach, the DNS lookup and the RRC
   release: 2-3 minutes after power-on outdoors. Record for at least
   4 minutes.

Files
*****

``src/main.c``
   The test sequence and RAI handling.
``Kconfig``, ``prj.conf``
   Payload size, test name, timeouts, NTN band and location, TagoIO
   endpoint.
``overlay-power.conf``
   Measurement-build overrides.
``boards/mtc2n9151_nrf9151_ns.overlay``
   Includes the shared marker pin definitions.

Shared with the other tests, in ``../common``: marker helper and pins, LTE
setup (``powertest_lte.c``), NTN setup (``powertest_ntn.c``), TIP payload and
socket (``powertest_tip.c``), their Kconfig files and the TagoIO secrets file.
