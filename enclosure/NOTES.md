# Enclosure design notes

## Parts (rev 9: one housing, no rear pod, Pololu buck inside)
Display sizes are from Waveshare's official drawing (touch version). The display hangs on its own 4 rear M3 brass inserts (126.20 x 65.65 mm pattern).
Design rules: one pull direction (front to back) for every feature except the side connector cutout, about 2 mm walls, 3 deg draft everywhere, no vents, thread-forming screws for internal joints, and the 4 brass M5 mounting inserts.

| Part | Print | Notes |
|---|---|---|
| Housing: glass frame 198 x 116 x 4.8 mm, tub behind it 173 x 111 mm, 27 mm deep overall | ASA, back face on bed, no supports | Glass drops into the front pocket (0.5 mm gap), rim 1 mm proud, and rests on a 2 mm ledge. The tub hugs the LCD module with a 1.5 mm gap on the sides and bottom (`mod_gap`); the top stays flush with the frame because the module's height on the glass isn't on Waveshare's drawing. 4 standoffs to the display inserts. Closed back wall with a hex rib grid. 2 M2 standoffs for the Pololu buck. Micro-Fit 3.0 panel-mount plug through the left side wall (seen from the front). |
| Buck: Pololu D30V30F5 (item 4892), 5 V 3.4 A, 17.8 x 20.3 x 9 mm | bought | Inside the tub, in the free band above the driver board, at (30, 40 mm). 5 to 45 V in, reverse protected to -40 V. |

## Screws
| Where | Screw | Into |
|---|---|---|
| Display to housing (4) | M3 x 16 socket head machine screw, counterbored 3.2 mm | Display's own brass inserts |
| Pololu to housing (2) | M2 x 8 thread-forming (plastite-style) pan head | 1.6 mm pilots in 6 mm standoffs. Confirm the pilot for the screw you buy |
| Unit to dash (4) | M5 x 0.8 machine screws into McMaster 94180A363 tapered brass heat-set inserts at (77, 40 mm), a 154 x 80 mm pattern, installed flush. The bosses merge into the tub side walls | Tapered hole 7.06 mm at the top, 8 deg included, 12 mm deep, 14 mm bosses |

## Micro-Fit 3.0 pinout (pins chosen here, confirm on your harness drawing)
| Pin | Signal | Wire | Goes to |
|---|---|---|---|
| 1 | +12 V switched (ignition), fused 2 A at the source | Red | Pololu VIN |
| 2 | GND | Black | Pololu GND |
| 3 | CAN-H (CAN1, ZombieVerter pin 44) | Yellow | Board CAN H |
| 4 | CAN-L (ZombieVerter pin 43) | Green | Board CAN L |

## Internal harness (illustrative in the model)
- 22 AWG TXL. Red/black run up from the connector and across the free band above the driver board to the Pololu's pin row. Yellow/green are a short twisted pair (about 20 mm) straight to the board's CAN connector.
- 5 V out: a short USB-C pigtail soldered to the Pololu's VOUT and GND, into the board's UART1 USB-C port. It needs a **sideways-angled USB-C plug, with the cable leaving upward** along the port's wide side. There is no longer room to turn a cable toward the back wall.
- At the Pololu input, add the SMBJ24A TVS (about 39 V clamp, under the 45 V rating) and a 33 to 47 uF low-ESR electrolytic across VIN and GND, to absorb load-dump spikes and the LC ringing from the long 12 V feed.
- Check whether the Waveshare board has a 120 ohm CAN terminator fitted or switched in. It should only be fitted if the display is at the end of the bus.
- To reflash: remove the 4 display screws from behind, lift the display out, unplug the pigtail's USB-C, and plug in your PC there (switch on UART1).

## Micro-Fit 3.0 connector
- Panel side: 43020-0400 plug housing (dual row, 4 circuits, panel mount ears) with 43031 male terminals. Vehicle side: 43025-0400 receptacle with 43030 female terminals, so the live +12 V side is the shrouded female.
- It sits in the left tub wall, mating face out sideways, hidden behind the glass frame. A 13 x 15 mm spot face takes the wall to 1.5 mm, so the flange seats flat. **This cutout and spot face are undercuts (side action), which the owner accepted.**
- The housing envelope, panel thickness range and the 7.9 x 8.4 mm cutout are estimates, because I couldn't get Molex's drawing. Check them against the 43020-0400 drawing before printing or tooling.
- It isn't sealed. Keep it out of any drip path in the dash, and leave about 30 mm beside the housing for the mating plug and its wires.

## Not yet measured (rough, adjustable parameters in the model)
- Display thickness (not on Waveshare's drawing): glass, LCD module, M3 block height and tallest board part. These set the standoff length and housing depth.
- Module height on the glass (sets how far the tub top could come in).
- Pololu mounting hole positions and pin order (estimated from the drawing outline).

## Ribs and stiffness
- Hex grid: 22 mm cells, 1.4 mm thick at the root, 3 mm tall, over the whole inside of the back wall (the driver board sits about 4 mm off the wall). It merges into the side walls at the floor but doesn't climb them.
- Natural frequencies are hand estimates; no FE was run. With the pod gone the unit is lighter and the back wall is closed, so the lowest mode (whole unit on the 4 corner inserts, about 70 to 85 Hz before) should only go up. In the car, the dash bracket will probably set the lowest mode, so make it stiffer than the unit.
- Model checks: the only undercuts are at the side connector, the housing prints back-down with no supports, and no parts overlap apart from the intended insert knurl interference. These are model checks, not a substitute for a qualified review.
