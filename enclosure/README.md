# Dash display enclosure

![front](images/views/01_front.png)

| | |
|---|---|
| ![iso](images/views/02_iso_front.png) | ![bottom connector](images/views/05_bottom_connector.png) |
| ![internals](images/views/06_internals_iso.png) | ![ribs](images/views/08_housing_ribs.png) |

One ASA housing, printed back-down on its 4 insert pads (thin support under the outside ribs): a 208 x 126 mm glass frame with a centred 173 x 105 mm tub behind it, 31.1 mm deep overall. A Pololu D30V30F5 5 V buck sits inside the tub, so there is no rear pod. Power and CAN come in through a Micro-Fit 3.0 4-pin connector inset 9 mm into the bottom, pointing down, with zip-tie anchors along the bottom for its cable. The display is mounted rotated 180 deg so its driver board clears the Micro-Fit; one side window on the left wall lines up with the board's two USB-C ports for flashing. Hex ribs on the outside of the back wall stiffen it and keep the inside smooth for the harness. Mounts with 4 M5 screws into McMaster 94180A363 brass heat-set inserts in pads that stand 1 mm proud of the ribs (157 x 89 mm pattern, each insert concentric with a tub corner radius). The buck's USB-C pigtail needs a sideways-angled plug.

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
