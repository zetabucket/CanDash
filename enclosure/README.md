# Dash display enclosure

![front](images/views/01_front.png)

| | |
|---|---|
| ![iso](images/views/02_iso_front.png) | ![side connector](images/views/05_side_connector.png) |
| ![internals](images/views/06_internals_iso.png) | ![ribs](images/views/08_housing_ribs.png) |

Two ASA parts, both printed back-down with no supports: a housing (a 198 x 116 mm glass frame with a 173 x 111 mm tub behind it that hugs the screen, 27 mm deep) holding the display, and a rear pod (132 x 66 x 24 mm) with a 10 W 12 V to 5 V buck. Power and CAN come in through a Micro-Fit 3.0 4-pin connector on the left side of the housing. Mounts with 4 M5 screws into McMaster 94180A363 brass heat-set inserts in the back of the tub (154 x 80 mm pattern). The buck's USB-C lead needs a right-angle plug.

- STEP files: [fab/](fab/)
- CAD: `cad/` (Partdown text), 3D model at https://claude.ai/artifact/6Z8pcXC1U1K4bxSQ2XRaGW
- More views: [images/views](images/views)
- Screws, harness and design notes: [NOTES.md](NOTES.md)

| Micro-Fit pin | Signal | Wire |
|---|---|---|
| 1 | +12 V switched, fused 2 A | Red |
| 2 | GND | Black |
| 3 | CAN-H (ZombieVerter pin 44) | Yellow, twisted with 4 |
| 4 | CAN-L (ZombieVerter pin 43) | Green |

Have someone qualified check this design before it goes in the car.
