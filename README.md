# CanDash
A read-only CAN dash for the ZombieVerter VCU on the Waveshare ESP32-S3-Touch-LCD-7 (800 x 480 touch, on-board CAN).

![overview](docs/dash_overview.png)

Tiles show any ZombieVerter value or parameter, assigned from the touchscreen and saved to flash. Bench Stage 1 passed on the real board; CAN is not yet tested in the car.

> **Indicator only.** It never touches the BMS, contactors, precharge or HV isolation, and nothing in the car may depend on it. Keep hard-wired fault lamps independent of it. Outgoing CAN is limited to SDO reads by a TX interlock, or turned off entirely in listen-only mode. Details: [docs/safety.md](docs/safety.md).

## Quick start
1. Set the UART switch to **UART1**, plug into the UART USB-C port.
2. `esptool.py --chip esp32s3 -p COMx write_flash 0x0 bin/rx7_dash_merged.bin`
3. Wire CAN H/L/GND to ZombieVerter CAN1 (pins 44/43, 500 kbit/s). Power from a fused, ignition-switched 12 V to 5 V USB-C converter.

| Touch | Does |
|---|---|
| Swipe left / right | Change page (DRIVE, BATTERY, CHARGE) |
| Hold a tile 0.8 s | Edit the tile (refused above 3 km/h) |
| Hold the status bar 0.8 s | Settings and CAN diagnostics |

## Repo
| Path | What |
|---|---|
| `firmware/` | ESP-IDF 5.3 project, LVGL 8.4 UI |
| `sim/`, `test/` | Desktop simulator and 352 unit checks |
| `enclosure/` | Printed housing CAD ([README](enclosure/README.md)) |
| `bin/` | Prebuilt image |

## Docs
- [Hardware and wiring](docs/hardware.md)
- [Building, flashing, simulator](docs/building.md)
- [Bench bring-up and VERIFY list](docs/bringup.md)
- [Listen-only CAN-map setup](docs/listen-only.md)
- [Frame rate](docs/frame-rate.md)

Alarm limits are placeholders. Set them to your motor, inverter and cell limits before use.
