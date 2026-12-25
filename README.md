# CanDash
A read-only CAN decoding ESP32-S3 digital dash

This repo holds the dash firmware, the desktop simulator and tests, and the enclosure CAD (see [enclosure/](enclosure/README.md)).


A motorsport-style dash on the **Waveshare ESP32-S3-Touch-LCD-7** (800 x 480, capacitive touch,
on-board CAN). It reads any ZombieVerter value or parameter over CAN and shows it in tiles you
assign from the touchscreen. The layout is an original design in the style of a motorsport TFT
dash (black background, segmented bar, big centre readout, framed tiles). It contains no AIM logos or artwork.

![overview](docs/dash_overview.png)

```
firmware/                  ESP-IDF 5.3 project (flash this)
  main/                    board bring-up: RGB panel, GT911 touch, CH422G expander, TWAI, NVS, tasks
  components/dashcore/     plain C++ (no IDF, no LVGL): parameter table, read-only SDO client,
                           CAN-map decoder, layout config, alarm logic
  components/dashui/       LVGL 8.4 UI + fonts (Barlow Condensed, SIL OFL)
sim/                       desktop build of the same core + UI with a fake ZombieVerter -> screenshots
test/test_core.cpp         352 unit checks on the CAN side (TX interlock, scaling, timeouts, decode)
tools/gen_params.py        regenerates the parameter table from the ZombieVerter's param_prj.h
tools/make_fonts.sh        regenerates the LVGL fonts
bin/rx7_dash_merged.bin    prebuilt image, flash at 0x0 (runs on the board, Stage 1)
docs/screenshots/          simulator output, one per scenario
```

## Status

| Item | State |
|---|---|
| Core (SDO client, decode, config) | Built with `-Wall -Wextra -Werror`. 352 unit checks pass. |
| UI | Runs in the desktop simulator against a fake ZombieVerter. All 11 scripted scenarios pass, including touch-driven swipe, long-press edit, save and settings. |
| ESP32 firmware | Compiles with ESP-IDF v5.3.2 (image 786 KB of a 3 MB partition). **Bench Stage 1 passed on the real board (2026-12-24):** flashes, boots, display, touch, pages and editor work. CAN not yet connected. |
| Board pins | Display, touch, IO expander confirmed on hardware (Stage 1). CAN pins still to check in Stage 2. |
| ZombieVerter SDO read | Read from libopeninv source at the commit used by Stm32-vcu 2.41A (`cansdo.cpp`, index 0x2100 = by id). **Not yet checked on your ZombieVerter.** |
| Parameter table | Generated from `vehicle-config/param_prj_snapshot.h` (2.41A, 240 entries). Regenerate from the rx7 fork if it adds parameters (below). |
| Alarm limits | **Placeholders.** Set them to your motor, inverter and cell limits. |

## Frame rate (80 fps target)

The UI only redraws what changed, and both the redraw area and the colours are deliberately cut down:
- Bar segments are restyled one at a time, and only when their colour changes. Before, a change of any segment redrew the whole bar.
- Each value is drawn as one label per character with tabular digits, so a changing number redraws only the digits that moved.
- Style writes are skipped when nothing changed, because every write invalidates the widget.
- Number text is decimated to 20 Hz (`kValuePeriodMs`). Bars, colours and alarms follow every frame. The link time shows at 2 Hz.
- Styling is flat: square corners, 1 px frames, 2 bpp fonts and a 12-colour palette that is exact in RGB332.
- The firmware runs the UI loop and LVGL refresh at 12 ms and logs `ui: N fps redrawn, px/frame, ms render/frame` every 5 s.

Measure it with `./build/dash_sim bench` (drive page, live data, a UI update every 12.5 ms). In the table, "Before" is the code as first merged:

| | Before | Now |
|---|---|---|
| Pixels redrawn per frame | 86,900 (22.6 %) | 7,700 (2.0 %) |
| Panel bus at 80 fps, 16 bpp | 13.9 MB/s | 1.2 MB/s |
| Panel bus at 80 fps, 8 bpp | 7.0 MB/s | 0.6 MB/s |
| LVGL draw CPU per frame (PC, relative) | 102 us | 23 us |

For a QSPI panel (about 40 MB/s at 80 MHz x 4 lines), the typical frame now uses about 3 % of the bus at 80 fps. A full-screen redraw such as a page swipe takes about 19 ms at 16 bpp and about 10 ms at 8 bpp. The 8 bpp build (`CONFIG_LV_COLOR_DEPTH_8`, or `-DDASH_COLOR8=ON` in the simulator) only saves bus bytes if the panel accepts RGB332. On the current Waveshare RGB board, the panel scans at about 39 Hz (16 MHz pixel clock), so it shows at most that many distinct frames, whatever LVGL renders.

## Safety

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
3. **Bounded bus load.** Only the page on screen is polled (at most 12 tiles + 3 status values),
   one request outstanding at a time, rate-capped (default 100 requests/s, about 5 % of a
   500 kbit/s bus counting replies). If the ZombieVerter stops answering, requests back off to
   2 per second. Bus-off waits 1 s before recovery.
4. **Stale data is shown as stale.** A tile turns to `---` in grey after 3 missed update periods
   plus 0.5 s (0.8 s at 10 Hz, 3.5 s at 1 Hz). The status bar shows `ZV NO RESPONSE` in red.
5. **No editing while moving.** A tile only opens for editing after an 0.8 s hold, and the
   editor is refused while `Veh_Speed` is above 3 km/h (Settings can turn this off).
6. **Watchdogs.** The task watchdog (3 s) reboots the dash if the UI or CAN task hangs, and the
   brown-out reset handles weak 5 V supplies.

## Hardware

**Board:** Waveshare ESP32-S3-Touch-LCD-7 (ESP32-S3-N16R8, 8 MB PSRAM, ST7262 RGB panel,
GT911 touch, CH422G IO expander, on-board CAN transceiver and 120 Ω jumper).

**Power: 5 V only, from USB-C** (about 450 mA). Do not feed it 12 V. In the car, use an
automotive 12 V to 5 V converter rated for load dump and reverse battery, fused, on an
ignition-switched feed. A converter with a USB-C output is simplest.

**Environment:** the board is rated 0 to 65 °C and the panel is 345 cd/m². A sun-loaded dash top
can exceed 65 °C and a dedicated motorsport dash is typically around 1000 cd/m². Plan for shade,
a hood and some airflow behind it, and test it in direct sun before relying on it.

**CAN wiring.** The ZombieVerter only answers SDO on **CAN1** (500 kbit/s, node 3: requests 0x603,
replies 0x583). CAN3 (250k, keypads) won't work for this. 0x603/0x583 are already reserved in the
ID survey in `can/test-broadcast/README.md`.

| Waveshare CAN terminal (PH2.0) | ZombieVerter |
|---|---|
| CAN H | pin 44 (CAN1 H) |
| CAN L | pin 43 (CAN1 L) |
| GND | 12 V ground (the board's transceiver is **not isolated**) |

Pins 44/43 are CAN1 per the board designer's ZOM_V1_HEADER_PINOUT.ods and the V1.3 schematic (corrected 2026-12-23; the wiki grid has CAN1/CAN2 swapped).

- **Termination:** the board ships with its 120 Ω jumper fitted. Keep it only if the dash is one
  of the two physical ends of CAN1. On a short stub off the bus, remove it. Check with power off:
  about 60 Ω between H and L.
- GPIO19/20 are shared between native USB and CAN. The firmware drives CH422G EXIO5 high, which
  routes them to CAN. Flash and read logs through the **UART** USB-C port, which is unaffected.
- The web interface must stay on **UART** (as in the test-broadcast notes). In CAN mode it
  becomes a second SDO client on 0x583. The dash ignores replies that don't match its own
  request, but the web UI may not.

## Using it

| Touch | Does |
|---|---|
| Swipe left / right | Next / previous page (DRIVE, BATTERY, CHARGE). Tapping the page name in the corner also works. |
| Hold a tile 0.8 s | Opens the editor for that tile |
| Hold the status bar 0.8 s | Settings and CAN diagnostics |

In the **editor**, pick a value from a category list (live "Values" first, then every settings
category) or type in the search box. Then set a label, decimals (AUTO or 0 to 3), the update rate
(1, 4 or 10 Hz), and up to four limits: warn below/above and alarm below/above. On the top bar you
also set the bar min and max. Saved layouts go to NVS flash and survive power cycles. The flash is
only written when something actually changed.

Colours: green edge = live, amber tile = warning, flashing red tile = alarm (the status bar names
it), grey `---` = stale, `N/A` = the ZombieVerter says the id doesn't exist. Enumerated values show
their names (opmode shows `Run`, `Precharge`, ...; `status` shows its flags, e.g. `UdcLow+EmcyStop`). The
status bar always shows opmode and the ZombieVerter's `lasterr`.

## Building and flashing

ESP-IDF **v5.3.x** (Waveshare tested this board on 5.3). From `firmware/`:

```
idf.py set-target esp32s3
idf.py build
idf.py -p COMx flash monitor          # the UART USB-C port
```

LVGL 8.4.0 is pulled from GitHub on first build (`main/idf_component.yml`).

Without a toolchain, flash the prebuilt image with esptool or the Espressif web flasher:
`esptool.py --chip esp32s3 -p COMx write_flash 0x0 bin/rx7_dash_merged.bin`. If the board
doesn't enter the bootloader, hold BOOT while plugging in USB.

**Set the UART selector switch (next to the UART port) to UART1 before flashing.** On UART2 the
CH343 enumerates fine (VID 0x1a86 / PID 0x55d3) but esptool fails with "Failed to connect".

### Simulator and tests (any PC with CMake and a C++17 compiler)

```
git clone -b v8.4.0 --depth 1 https://github.com/lvgl/lvgl.git third_party/lvgl
cmake -S sim -B build-sim && cmake --build build-sim -j
./build-sim/test_core
./build-sim/dash_sim docs/screenshots      # writes .ppm frames
```

### When the ZombieVerter firmware changes

The table maps names to the unique ids the dash puts on the bus. Regenerate it from the exact
`param_prj.h` in the car's firmware (the rx7 fork adds keypad items):

```
python tools/gen_params.py <Stm32-vcu>/include/param_prj.h <Stm32-vcu>/include/errormessage_prj.h \
    -o firmware/components/dashcore/src/params_table.cpp
```

Ids never change meaning in the ZombieVerter (new ones are appended), so a stale table only
lacks the new values. Unknown ids show `N/A` and are then left alone.

## Listen-only mode: CAN-map frames

If you'd rather the dash never transmits, turn on listen-only in Settings and have the
ZombieVerter broadcast the values instead. These lines match `kDefaultCanMap` in
`components/dashcore/src/canmap_rx.cpp` (IDs 0x5B0 to 0x5B2, free per the ID survey). Set
`CanMapCan 0` so they go out on CAN1, then run them in the terminal (IDs in decimal):

```
can tx power 1456 0 16 10 0
can tx idc 1456 16 16 10 0
can tx udc 1456 32 16 10 0
can tx SOC 1456 48 8 1 0
can tx opmode 1456 56 8 1 0
can tx speed 1457 0 16 1 0
can tx Veh_Speed 1457 16 16 10 0
can tx tmpm 1457 32 8 1 0
can tx tmphs 1457 40 8 1 0
can tx lasterr 1457 48 8 1 0
can tx BMS_Vmin 1458 0 16 1000 0
can tx BMS_Vmax 1458 16 16 1000 0
can tx BMS_Tmax 1458 32 8 1 0
can tx uaux 1458 40 16 10 0
save
```

Only those 14 values are available in listen-only mode. Tiles assigned to anything else show `---`.

## Bench bring-up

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

## Possible next steps

- Decode Orion BMS 2 broadcasts directly. The ZombieVerter's own BMS fields stay empty unless
  its BMS mode is set, and Orion isn't one of its modes.
- Backlight dimming. On this board the backlight is on/off only (CH422G EXIO2). Dimming needs a
  small hardware change.
- Log to the TF card, add an mph option, a night palette, and a shift-light style RPM page.
