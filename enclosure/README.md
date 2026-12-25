# Dash display enclosure (first model)

![front](images/views/01_front.png)

| | |
|---|---|
| ![iso](images/views/02_iso_front.png) | ![connector](images/views/05_bottom_connector.png) |
| Iso front | Bottom: Mini-Fit Jr pointing down |
| ![internals](images/views/06_internals_iso.png) | ![ribs](images/views/08_housing_ribs.png) |
| Internals, display and housing hidden | Housing interior, hex ribs |
| ![section](images/views/10_section_connector.png) | |
| Section through the connector | |

More views (back, side, harness, pod interior, buck section) are in [images/views](images/views). The 3D page also has three saved views: Exploded, Connector cut and See-through.

`cad/` holds the design sources (Partdown text: one `.part.txt` per part, assembled by `main.asm.txt`). The `gui_*` and `wire_*` parts are for illustration only. Export STEP or STL from the 3D design page.

3D model: https://claude.ai/artifact/6Z8pcXC1U1K4bxSQ2XRaGW

Have someone qualified check this design before it goes in the car.

## Parts (rev 8: 3 deg draft, hex ribs, flanged brass M5 inserts, 10 W buck, pod 24 mm deep)
Display sizes are from Waveshare's official drawing (touch version). The display hangs on its own 4 rear M3 brass inserts (126.20 x 65.65 mm pattern).
Design rules: one pull direction for every feature (front to back, so a front core and a back cavity would mould it, and both parts print back-down with no supports). About 2 mm walls, 3 deg draft everywhere, no vents, plastite thread-forming screws with counterbored heads, no heat-set inserts except the 4 brass M5 mounting inserts. Zip-tie channels open through the wall behind them (shut-off), so they have no undercut.

| Part | Print | Notes |
|---|---|---|
| Housing tub, 198 x 116 x 27 mm | ASA, back face on bed, no supports | Glass drops into the front pocket (0.5 mm gap), rim 1 mm proud. 4 standoffs to the display inserts. 4 M3 plastite bosses for the pod at +/-58.5, +/-16 mm. Tie anchors: CAN (left), 5 V USB-C (lower right). |
| Rear pod, 132 x 66 x 24 mm | ASA, back face on bed, no supports | No flange: 4 full-depth screw tubes, heads 6 mm down a counterbore from the back (M3 x 25 plastite). Mini-Fit Jr 4-pin panel-mount plug (Molex 39-01-2046) in the floor, mating face down. It slides into a floor slot that opens toward the housing, and the housing closes the slot, so no side action is needed. 10 W buck flat on the back wall between the AMPS bosses, held by one zip tie through two wall windows with foam tape under it. AMPS 30 x 38 (M5 plastite). Tie anchors: 12 V in, CAN, buck out, USB-C coil. |

## Screws
| Where | Screw | Into |
|---|---|---|
| Display to housing (4) | M3 x 16 socket head machine screw, counterbored 3.2 mm | Display's own brass inserts |
| Pod to housing (4) | M3 x 25 plastite, socket head, at the bottom of 6 mm counterbores (long hex key) | 2.5 mm pilot, 7 mm housing bosses |
| Unit to dash (4) | M5 machine screws into flanged brass heat-set inserts at the housing back corners (88, 47 mm) | 6.4 mm insert hole, 11 deep, 10 x 1 mm flange recess, 12 mm bosses. Check against the insert you buy |
| AMPS mount (4) | M5 plastite from the AMPS plate | 4.2 mm pilot, 11 mm bosses |

## Mini-Fit Jr pinout (pins chosen here, confirm on your harness drawing)
| Pin | Signal | Goes to |
|---|---|---|
| 1 | +12 V switched (ignition) | Converter red lead (butt splice) |
| 2 | GND | Converter black lead |
| 3 | CAN-H | Board CAN H terminal (CAN1 bus, ZombieVerter pin 44) |
| 4 | CAN-L | Board CAN L terminal (ZombieVerter pin 43) |

- Fuse the +12 V feed at the source: 2 A is plenty (board ~0.45 A at 5 V, so ~0.25 A at 12 V).
## Internal harness (illustrative in the model)

22 AWG TXL, shown routed through the pod tie points and the housing opening (108 x 58 mm):

| Pin | Colour | Goes to |
|---|---|---|
| 1 | Red | Converter +12 V in (fuse 2 A upstream) |
| 2 | Black | Converter GND |
| 3 | Yellow | Board CAN connector, CAN-H |
| 4 | Green | Board CAN connector, CAN-L |

Yellow/green are a twisted pair, about 1 twist per inch (25 mm lay), untwisted only for the last few mm at each end.

- Converter USB-C plugs into the board's UART USB-C port. The lead is 270 mm, so coil it and tie it to the pod wall slots.
- CAN: twisted pair to the connector. Check whether the Waveshare board has a 120 ohm resistor fitted or switched in. It should only be fitted if the display is at the end of the bus.
- To reflash: remove the 4 display screws from behind, lift the display out, unplug the converter's USB-C, and plug in your PC there (switch on UART1).

## Not yet measured (rough, adjustable parameters in the model)
- Converter tab slot spacing (41 mm assumed)
- Display thickness (not on Waveshare's drawing): glass, LCD module, M3 block height and tallest board part. These four set the standoff length and housing depth.

## Mini-Fit Jr notes (rev 6)
- Panel side: 39-01-2046 plug housing (5559) with 5558 male terminals. Vehicle side: 39-01-2040 receptacle (5557) with 5556 female terminals. The live +12 V side is the shrouded female.
- Molex lists a 0.8 to 2.0 mm panel. The pod floor is 2.0 mm nominal, which is at the top of that range. Check the fit on the first print.
- The panel cutout and housing envelope were taken from Molex drawings and are approximate. Check them against the 39-01-2046 sales drawing.
- It isn't sealed. Pointing it down is meant to stop water collecting in the mating face.

## Rev 7 notes
- Buck: a generic 10 W (5 V 2 A) potted USB-C module, modelled at about 40 x 25 x 12 mm. Measure the one you buy. 
- Ribs: 3 mm tall and 1.4 mm thick at the root, on the inside of the housing back wall (the driver board sits about 4 mm off the wall) and on the free half of the pod back wall.
- Natural frequencies are hand estimates; no FE was run. Assumptions: ASA at 2.0 GPa, and 1.4 GPa hot. The bracket is rigid. The whole unit (about 0.43 kg) hangs on the corner inserts, and only the top and bottom walls carry it, as beams.
  - Whole unit on the corner inserts: about 83 Hz cold, 69 Hz hot. This is the lowest mode.
  - Pod back wall with the buck on it: about 150 to 175 Hz.
  - Pod swaying on its 4 tubes: about 290 Hz or higher.
  - The largest unribbed panel is well above 1 kHz.
  - All of these are above 20 Hz. In the car, the lowest mode will probably be set by your dash bracket, so make the bracket stiffer than the unit.

## Rev 8 notes
- Ribs are now a hex grid: 22 mm cells, 1.4 mm thick, 3 mm tall, on the inside of the housing back wall and the pod back wall. The grid runs out to the side walls and merges into them at the floor, but does not climb the walls, so nothing undercuts the front-to-back pull. The grid stops around the display opening, the insert bosses, the screw bosses, the tie points, the buck and the USB-C lead path.
- The 4 corner M5 inserts are modelled as flanged brass heat-set inserts (body 6.4 mm, flange 9.5 mm, 8.5 mm long, M5 thread). They sit in 12 mm bosses at (88, 47 mm), with a 10 x 1 mm flange recess so the flange ends flush. Check the dimensions against the insert you buy.
- Checks in the model: no undercuts on the housing or pod, both print back-down with no supports, no parts overlap in the assembly. These are model checks, not a substitute for a qualified review.
