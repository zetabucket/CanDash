# Hardware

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

