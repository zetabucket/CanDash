# CanDash
A read-only CAN dash for the ZombieVerter VCU on the Waveshare ESP32-S3-Touch-LCD-7 (800 x 480 touch, on-board CAN).

![overview](docs/dash_overview.png)

Tiles show any ZombieVerter value or parameter, assigned from the touchscreen and saved to flash. Bench Stage 1 passed on the real board; CAN is not yet tested in the car.

> **Indicator only.** It never touches the BMS, contactors, precharge or HV isolation, and nothing in the car may depend on it. Keep hard-wired fault lamps independent of it. Outgoing CAN is limited to SDO reads by a TX interlock, or turned off entirely in listen-only mode. Details: [docs/safety.md](docs/safety.md).

## Quick start
1. Set the UART switch to **UART1**, plug into the UART USB-C port.
2. `esptool.py --chip esp32s3 -p COMx write_flash 0x0 bin/rx7_dash_merged.bin`
3. Wire CAN H/L/GND to ZombieVerter CAN1 (pins 44/43, 500 kbit/s). Power from a fused, ignition-switched 12 V feed through a 5 V buck (the enclosure uses a Pololu D30V30F5).

| Touch | Does |
|---|---|
| Swipe left / right | Change page (DRIVE, BATTERY, CHARGE) |
| Hold a tile 0.8 s | Edit the tile (refused above 3 km/h) |
| Hold the status bar 0.8 s | Settings, CAN diagnostics and the WLTP demo ([docs/demo.md](docs/demo.md)) |

## Repo
| Path | What |
|---|---|
| `firmware/` | ESP-IDF 5.3 project, LVGL 8.4 UI |
| `sim/`, `test/` | Desktop simulator and 571 unit checks |
| `enclosure/` | Printed housing CAD ([README](enclosure/README.md)) |
| `bin/` | Prebuilt image |

## Docs
- [Hardware and wiring](docs/hardware.md)
- [Building, flashing, simulator](docs/building.md)
- [Bench bring-up and VERIFY list](docs/bringup.md)
- [Listen-only CAN-map setup](docs/listen-only.md)
- [Frame rate](docs/frame-rate.md)
- [WLTP demo](docs/demo.md)
- [Fuse I²t strip](docs/fuse.md)
- [Fault display](docs/faults.md)
- [ZombieVerter limit flash](docs/limits.md)
- [Brightness](docs/brightness.md)

Alarm limits are placeholders. Set them to your motor, inverter and cell limits before use.

## Enclosure views

| | | |
|---|---|---|
| ![Front](enclosure/images/views/01_front.png) | ![Iso front](enclosure/images/views/02_iso_front.png) | ![Back](enclosure/images/views/03_back.png) |
| Front | Iso front | Back |
| ![Right side](enclosure/images/views/04_right_side.png) | ![Bottom connector](enclosure/images/views/05_bottom_connector.png) | ![Internals iso](enclosure/images/views/06_internals_iso.png) |
| Right side | Bottom connector | Internals iso |
| ![Harness only](enclosure/images/views/07_harness_only.png) | ![Housing ribs](enclosure/images/views/08_housing_ribs.png) | ![Buck mount](enclosure/images/views/09_buck_mount.png) |
| Harness only | Housing ribs | Buck mount |
| ![Section connector](enclosure/images/views/10_section_connector.png) | ![Section buck](enclosure/images/views/11_section_buck.png) | ![Housing back inserts](enclosure/images/views/12_housing_back_inserts.png) |
| Section connector | Section buck | Housing back inserts |
| ![Section insert](enclosure/images/views/13_section_insert.png) | ![Section display standoffs](enclosure/images/views/14_section_display_standoffs.png) | ![Harness fingers](enclosure/images/views/15_harness_fingers.png) |
| Section insert | Display standoffs | Harness fingers |
| ![Finger sections](enclosure/images/views/16_finger_sections.png) | ![Mating connector section](enclosure/images/views/17_section_mating_connector.png) |  |
| Finger sections | Mating connector section |  |
