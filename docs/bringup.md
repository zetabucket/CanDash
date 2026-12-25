# Bench bring-up

Each stage must pass before the next. Nothing here needs HV.

**Stage 0: simulator.** `test_core` passes; screenshots look right.

**Stage 1: board alone, USB power.**
1. Flash. The log should show `GT911 found` and the DRIVE page with every tile at `---`. The
   status bar should read `ZV NO RESPONSE` within about 0.5 s.
2. Swipe through the pages. Hold a tile, change it, save, power-cycle: the change must persist.
3. Settings: `TX refused by read-only gate: 0`.
4. If the image drifts or flickers, lower `pclk_hz` in `board.cpp` (16 MHz now; Waveshare
   quotes 21 MHz as tested).

**Stage 2: CAN with the CANsub.2 sniffer only** (500k, silent mode **off** so it ACKs).
1. Expect 0x603 frames, all starting with `40 xx 21` and four zero bytes. After 5 unanswered
   requests the rate must fall to 2 per second.
2. Unplug CAN H: the bus state shows an error state and the dash keeps running.

**Stage 3: ZombieVerter on the bench, 12 V only, no HV connected.**
1. Wire to CAN1, sniffer still on. Expect `ZV LINK n ms` and live values.
2. Compare 5 values against `get <name>` in the web UI (udc, uaux, opmode, pot, tmphs). Turn
   the pedal pot with a tile on `pot` and check it follows.
3. Measure bus load on the sniffer with the DRIVE page showing (expect about 5 %).
4. Unplug the dash's CAN lead: every tile must go to `---` within 3.5 s and the link must turn red.
   Check that the ZombieVerter behaves exactly as before (no `CANTIMEOUT` caused by the dash).
5. Listen-only: enter the `can tx` lines above, switch to listen-only and confirm the 14 values
   still update and the sniffer shows **no** 0x603 frames.

**Stage 4: in the car,** after the bench stages pass. Check in direct sun and at night.


## VERIFY list

- [ ] SDO read by id (index 0x2100 | id>>8) answers on your 2.41A rx7 build. Read from source, not yet run.
- [ ] All values arrive as fixed point x32 (libopeninv `FRAC_DIGITS 5`). Compare against the web UI.
- [ ] `lasterr` numbering (0 = none, then the order of `errormessage_prj.h`).
- [ ] CH422G EXIO5 polarity (high = CAN) and CAN pin direction on the real board.
- [ ] GT911 at 0x5D after the reset sequence (some batches answer at 0x14).
- [ ] RGB timing: 16 MHz pclk, porches 8/8/4. Watch for drift during flash writes.
- [ ] Negative values over CAN map (idc, power) sign-extend correctly in listen-only mode.
- [ ] Regenerate the table from the rx7 fork's `param_prj.h`.
- [ ] Replace placeholder alarm limits with real motor, inverter, cell and isolation limits.

