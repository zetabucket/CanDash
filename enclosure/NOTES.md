# Enclosure design notes

## Parts (rev 8: 3 deg draft, hex ribs, flanged brass M5 inserts, 10 W buck, pod 24 mm deep)
Display sizes are from Waveshare's official drawing (touch version). The display hangs on its own 4 rear M3 brass inserts (126.20 x 65.65 mm pattern).
Design rules: one pull direction for every feature (front to back, so a front core and a back cavity would mould it, and both parts print back-down with no supports). About 2 mm walls, 3 deg draft everywhere, no vents, plastite thread-forming screws with counterbored heads, no heat-set inserts except the 4 brass M5 mounting inserts. Zip-tie channels open through the wall behind them (shut-off), so they have no undercut.

| Part | Print | Notes |
|---|---|---|
| Housing: glass frame 198 x 116 x 4.8 mm, tub behind it 173 x 111 mm, 27 mm deep overall | ASA, back face on bed, no supports | Glass drops into the front pocket (0.5 mm gap), rim 1 mm proud, and rests on a 2 mm ledge. The tub hugs the LCD module with a 1.5 mm gap on the sides and bottom (`mod_gap`). The top stays flush with the frame, for the touch flex and because the module's height on the glass isn't on Waveshare's drawing. 4 standoffs to the display inserts. 4 M3 plastite bosses for the pod at +/-58.5, +/-16 mm. Tie anchors: CAN (left), 5 V USB-C (lower right, at 70, -20 mm). Micro-Fit 3.0 4-pin panel-mount plug (Molex 43020-0400) through the left side wall (seen from the front), mating face out sideways, hidden behind the glass frame. A 13 x 15 mm spot face takes the wall to 1.5 mm there, so the flange seats flat. **This cutout and spot face are undercuts (side action), which the owner accepted.** |
| Rear pod, 132 x 66 x 24 mm | ASA, back face on bed, no supports | No flange: 4 full-depth screw tubes, heads 6 mm down a counterbore from the back (M3 x 25 plastite). Solid floor (the connector moved to the housing side wall). 10 W buck flat on the back wall between the AMPS bosses, held by one zip tie through two wall windows with foam tape under it. AMPS 30 x 38 (M5 plastite). Tie anchors: 12 V in, CAN, buck out, USB-C coil. |

## Screws
| Where | Screw | Into |
|---|---|---|
| Display to housing (4) | M3 x 16 socket head machine screw, counterbored 3.2 mm | Display's own brass inserts |
| Pod to housing (4) | McMaster 99397A M3.12 tri-lobe, Torx Plus T10 pan head (5.6 x 2.4 mm), about 25 mm long, at the bottom of 6 mm counterbores (long T10 driver) | 2.65 mm pilot (McMaster No. 37 drill), 7 mm housing bosses, 3.3 mm clearance in the pod |
| Unit to dash (4) | M5 x 0.8 machine screws into McMaster 94180A363 tapered brass heat-set inserts at (77, 40 mm), a 154 x 80 mm pattern, installed flush. The bosses merge into the tub side walls | Tapered hole 7.06 mm at the top, 8 deg included, 12 mm deep, 14 mm bosses |
| AMPS mount (4) | M5 plastite-style from the AMPS plate (McMaster part to be chosen) | 4.2 mm pilot for now, 11 mm bosses |

## Micro-Fit 3.0 pinout (pins chosen here, confirm on your harness drawing)
| Pin | Signal | Goes to |
|---|---|---|
| 1 | +12 V switched (ignition) | Converter red lead (butt splice) |
| 2 | GND | Converter black lead |
| 3 | CAN-H | Board CAN H terminal (CAN1 bus, ZombieVerter pin 44) |
| 4 | CAN-L | Board CAN L terminal (ZombieVerter pin 43) |

- Fuse the +12 V feed at the source: 2 A is plenty (board ~0.45 A at 5 V, so ~0.25 A at 12 V).
## Internal harness (illustrative in the model)

22 AWG TXL. Red/black run from the side connector, behind the driver board and through the housing opening (108 x 58 mm) to the buck in the pod. The CAN pair runs about 20 mm straight to the board's CAN connector:

| Pin | Colour | Goes to |
|---|---|---|
| 1 | Red | Converter +12 V in (fuse 2 A upstream) |
| 2 | Black | Converter GND |
| 3 | Yellow | Board CAN connector, CAN-H |
| 4 | Green | Board CAN connector, CAN-L |

Yellow/green are a twisted pair, about 1 twist per inch (25 mm lay), untwisted only for the last few mm at each end.

- Converter USB-C plugs into the board's UART USB-C port. It needs a **right-angle USB-C plug** with the cable leaving toward the back wall: a straight plug (about 21 mm overmould) no longer fits beside the board in the narrower tub. The lead is 270 mm, so coil it and tie it to the pod wall slots.
- CAN: twisted pair to the connector. Check whether the Waveshare board has a 120 ohm resistor fitted or switched in. It should only be fitted if the display is at the end of the bus.
- To reflash: remove the 4 display screws from behind, lift the display out, unplug the converter's USB-C, and plug in your PC there (switch on UART1).

## Not yet measured (rough, adjustable parameters in the model)
- Converter tab slot spacing (41 mm assumed)
- Display thickness (not on Waveshare's drawing): glass, LCD module, M3 block height and tallest board part. These four set the standoff length and housing depth.

## Micro-Fit 3.0 notes (rev 8)
- Panel side: 43020-0400 plug housing (dual row, 4 circuits, panel mount ears) with 43031 male terminals. Vehicle side: 43025-0400 receptacle with 43030 female terminals. The live +12 V side is the shrouded female.
- The housing envelope, panel thickness range and the 7.9 x 8.4 mm cutout in the model are estimates, because I couldn't get Molex's drawing. Check them against the 43020-0400 drawing before printing or tooling.
- Micro-Fit terminals are rated about 5 A on 20 to 24 AWG, plenty for this 0.25 A load. They take 20 to 30 AWG wire, so 22 AWG TXL still fits.
- It isn't sealed and now faces sideways, behind the glass frame. Keep it out of any drip path in the dash, and leave about 30 mm beside the housing for the mating plug and its wires.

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
