# Safety

> This is an **indicator only**. It does not touch the BMS, contactors, precharge or HV
> isolation, and nothing in the car may depend on it. Keep the hard-wired warnings (BMS fault lamp,
> IMD fault, HV-on lamp) independent of this screen. A dash can freeze, reboot or show stale data.

How it's kept harmless on the bus:

1. **Read-only interlock.** Every outgoing frame passes `sdoTxAllowed()` just before
   `twai_transmit`. It allows exactly one shape of frame: ID 0x603, 8 bytes, command 0x40 (SDO
   upload = read), index 0x21xx (parameter by id), zero payload. SDO writes, CAN-map edits,
   `save`, start/stop commands and any other ID are refused and counted (Settings shows the
   count; it should always be 0). The unit test sends all 256 command bytes through the gate.
2. **Listen-only mode** (Settings switch). The TWAI controller starts in `TWAI_MODE_LISTEN_ONLY`:
   it can't transmit or even ACK. Values then come only from CAN-map frames you set up on the
   ZombieVerter (below).
3. **Bounded bus load.** The page on screen is polled (at most 12 tiles + 4 status values: opmode, lasterr, pack current for the fuse estimate, speed), plus the limit watch's 9 values at 2 Hz and 11 ZombieVerter limit settings every 2 s (about 22 requests/s, see [limits.md](limits.md)), and the fault masks at 4 Hz (about 13 requests/s, see [faults.md](faults.md)),
   one request outstanding at a time, rate-capped (default 100 requests/s, about 5 % of a
   500 kbit/s bus counting replies). If the ZombieVerter stops answering, requests back off to
   2 per second. Bus-off waits 1 s before recovery.
4. **Stale data is shown as stale.** A tile turns to `---` in grey after 3 missed update periods
   plus 0.5 s (0.8 s at 10 Hz, 3.5 s at 1 Hz). The status bar shows `ZV NO RESPONSE` in red.
5. **No editing while moving.** A tile only opens for editing after an 0.8 s hold, and the
   editor is refused while `Veh_Speed` is above 3 km/h (Settings can turn this off).
6. **Watchdogs.** The task watchdog (3 s) reboots the dash if the UI or CAN task hangs, and the
   brown-out reset handles weak 5 V supplies.

