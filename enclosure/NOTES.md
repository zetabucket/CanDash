# Enclosure design notes

## Parts (rev 9: one housing, no rear pod, Pololu buck inside)
Display sizes are from Waveshare's official drawing (touch version). The display hangs on its own 4 rear M3 brass inserts (126.20 x 65.65 mm pattern).
Design rules: one pull direction (front to back) for every feature except the Micro-Fit pocket and the USB side windows (side actions, both owner requests), about 2 mm walls, 3 deg draft everywhere, 1 mm inside and 2 mm outside radii on edges that run along the pull (the owner's rule; exceptions below), no vents, thread-forming screws for internal joints, and the 4 brass M5 mounting inserts.

| Part | Print | Notes |
|---|---|---|
| Housing: glass frame 208 x 126 x 4.4 mm (12 mm corners), tub behind it 173 x 107 mm with 8 mm corner radii, centred, 27 mm deep overall to the insert pads | ASA, back down on the 4 insert pads, with a 1 mm support layer under the rib tops (the cells bridge about 20 mm) | Glass drops into the front pocket (0.5 mm gap), rim 1 mm proud, and rests on a 2 mm ledge. The tub is centred on the frame and is sized from the whole-number M5 insert pattern so its 8 mm corner radii stay concentric with the inserts, which leaves about 4.1 mm to the LCD module at the sides and bottom and about 6.2 mm spare above it for the touch flex and its unmeasured height on the glass. 4 standoffs to the display inserts. Closed back wall with a hex rib grid. 2 M2 standoffs for the Pololu buck. 4 L-shaped harness fingers. Micro-Fit 3.0 panel-mount plug through the bottom wall, mating face down. |
| Buck: Pololu D30V30F5 (item 4892), 5 V 3.4 A, 17.8 x 20.3 x 9 mm | bought | Inside the tub, in the free band above the driver board, at (30, 37 mm). 5 to 45 V in, reverse protected to -40 V. |

## Screws
| Where | Screw | Into |
|---|---|---|
| Display to housing (4) | M3 x 6 socket head machine screw, seated at the bottom of a 6.2 mm counterbore 11.4 mm deep (long hex key, ball end not needed) | Display's own brass inserts. Thin-walled standoffs: 2 mm seat, wall about 1.7 mm at the root and 1 mm at the tip |
| Pololu to housing (2) | M2 x 8 thread-forming (plastite-style) pan head | 1.6 mm pilots in 6 mm standoffs. Confirm the pilot for the screw you buy |
| Unit to dash (4) | M5 x 0.8 machine screws into McMaster 94180A363 tapered brass heat-set inserts at (77.5, 44.5 mm), a 157 x 91 mm pattern, each centred on a tub corner radius (the body's outer corner is concentric with the insert, the owner's rule), installed flush with 13 mm pads that stand 1 mm proud of the outside ribs, so the unit seats on the pads, not the ribs. The inside bosses merge into the tub corners | Tapered hole 7.06 mm at the top, 8 deg included, 12 mm deep, 13 mm bosses |

## Micro-Fit 3.0 pinout (pins chosen here, confirm on your harness drawing)
| Pin | Signal | Wire | Goes to |
|---|---|---|---|
| 1 | +12 V switched (ignition), fused 2 A at the source | Red | Pololu VIN |
| 2 | GND | Black | Pololu GND |
| 3 | CAN-H (CAN1, ZombieVerter pin 44) | Yellow | Board CAN H |
| 4 | CAN-L (ZombieVerter pin 43) | Green | Board CAN L |

## Internal harness (illustrative in the model)
- 22 AWG TXL. Red/black run straight up from the connector along the back wall at x = -45 (behind the driver board's left edge), then across the free band above the board to the Pololu's pin row. Yellow/green are a twisted pair (about 45 mm, 3 twists) up the same gap to the board's CAN connector.
- 5 V out: a short USB-C pigtail soldered to the Pololu's VOUT and GND, into the board's UART1 USB-C port. It needs a **sideways-angled USB-C plug, with the cable leaving upward** along the port's wide side. There is no longer room to turn a cable toward the back wall.
- At the Pololu input, add the SMBJ24A TVS (about 39 V clamp, under the 45 V rating) and a 33 to 47 uF low-ESR electrolytic across VIN and GND, to absorb load-dump spikes and the LC ringing from the long 12 V feed.
- Check whether the Waveshare board has a 120 ohm CAN terminator fitted or switched in. It should only be fitted if the display is at the end of the bus.
- To reflash: plug a USB-C cable straight in through the side windows in the right-hand wall (seen from the front). The upper window lines up with UART1, which normally carries the Pololu pigtail; reach in and unplug the pigtail first, or move the pigtail to the native USB-C port and keep UART1 free for flashing. **Don't connect a PC while the Pololu is powered**: the PC's 5 V and the Pololu's 5 V would meet on the board's VBUS. The lower window's position for the native USB-C port is an estimate (param `usb2_z`); measure the board and adjust it.

## Harness retention fingers (J-shaped, alternating, drafted)
- There are 4 J-shaped fingers on the inside of the back wall, each 12 mm wide along the wire. Each has a 2 mm post, a 1.5 mm foot parallel to the wall, and a 0.8 mm lip at the tip (1.4 mm long) pointing back at the wall. The wires snap past the lip.
- Each finger faces the opposite way to the one before. One post sits on one side of the bundle and the next post sits on the other side, so the pair holds the bundle from both sides.
- They sit low and clamp the 22 AWG wires down onto the smooth inside of the back wall (the ribs are now outside):
  - **Vertical run at x = -45, straight up from the Micro-Fit (z = -21.15 and 16.96):** the black wire lies on the wall with the red stacked on it. The twisted CAN pair runs beside them. The foot underside is 3.4 mm off the wall, which is the bundle depth plus about 0.6 mm.
  - **Run above the board (x = -35.2 and -13.2, at z = 36):** the 12 V pair lies side by side on the wall. The foot underside is 1.6 mm off the wall.
- The fingers and the outside hex grid moved 10 mm in +x with the Micro-Fit, so the wires come straight up from it.
- Each finger's shut-off window (the opening through the back wall left by the back core) sits inside one outside hex cell, at least 2 mm clear of the rib walls, so no window breaks a rib. The rib grid was placed from the finger positions for this.
- Every face has the 3 deg draft. Each finger starts as a block drafted toward the front, so the post's outer face, the tip and both ends lean in; the front core forms these.
- The cavity under the foot and the gap under the lip are cut from the back through the wall, also with 3 deg draft. This gives the post's inner face, the foot's underside and the lip's inner face their draft the other way; a back core forms these through a shut-off window. No undercut.
- The lip sizes are a first guess. Check the snap-in force on the first print, and trim the lip if a wire is hard to seat.

## Micro-Fit 3.0 connector
- Panel side: 43020-0400 plug housing (dual row, 4 circuits, panel mount ears) with 43031 male terminals. Vehicle side: 43025-0400 receptacle with 43030 female terminals, so the live +12 V side is the shrouded female.
- It sits in the bottom wall at x = -44.1, y = -6.8 mm (left of centre, seen from the front), under the driver board's lower-left corner, mating face down, inset in a pocket about 10 mm deep with 3 deg draft (wider at the mouth), so the pocket walls shroud the mating receptacle and take side loads off the connector. A 1 mm box around the pocket sits inside the tub, behind the driver board, and runs into the back wall on the latch side. **The pocket and cutout are undercuts (side action), which the owner accepted.**
- **Checked against Molex's STEP models** (43020-0400 and 43025-0400, from TraceParts, per the owner's rule). The plug installs from **inside** the housing, mating end first: its stop flange (8.24 mm square) rests on the panel's inside face and its two ear barbs snap out under the panel. The panel is 2 mm (flange to barbs is 2.27 mm on the model; confirm the panel range on the Molex drawing). The cutout is a cross: 7 x 7 mm for the 6.84 mm body, 11.6 x 3.8 mm for the ears, about 0.1 mm preload on each, and a 1.8 mm notch for the polarising key.
- The latch (plug key and receptacle latch arm) faces the back wall. With both STEP models placed fully mated, nothing overlaps the housing, the harness or each other. The pocket clears the latch arm by 0.4 mm, the receptacle body by 0.3 mm and the ear barbs by 0.5 mm. The press tab sits about 1.5 mm below the bottom face, near the back edge, where a thumbnail reaches it. The receptacle's wire end is 3.7 mm below the bottom face. The repo models (`minifit`, `minifit_mate`) are envelopes measured from those STEPs. The STEP files aren't in the repo, because Molex licenses them through TraceParts.
- It isn't sealed; pointing it down keeps water from collecting in the mating face. Leave about 30 mm below the housing for the mating plug and its wires.

## Zip-tie anchors (bottom face)
- Four anchors along the bottom face, at x = -74, -30, 6 and 46 mm, for tying the Micro-Fit's cable to the bottom in either direction. Each is a 12 mm wide block that runs forward to the front face. It ends in a small foot about 1.9 mm below the glass frame's bottom edge. A 6 mm wide, 2.1 mm high tie passage runs front-to-back over a 3 mm long bar near the front. They take ties up to 4.8 mm wide, and the cable sits under the bar.
- No undercuts (the owner's rule). The glass frame overhangs the bottom face by 1.9 mm, so nothing behind it may face forward. Every outside face of the block drafts toward the back. The tie passage is cut from the back face, so a rear core forms it and leaves a groove in the bottom face behind the bar. The space in front of the bar is below the frame edge and is formed from the front.
- The bar is about 1 mm of ASA. Use it to locate the cable, not to carry it: support the cable's weight at the dash too.

## Edge radii (edges that run along the pull)
- Done: the outside corners (7 mm frame, 8 mm tub), the hex cells (1 mm), the finger blocks (2 mm) and their shut-off windows (1 mm), the zip-tie blocks (1.5 mm, the most that fits a 3.1 mm block) and their passages (1 mm), and 1 mm blends where the insert bosses meet the tub corners and the zip-tie blocks meet the bottom face. Round bosses, standoffs and pads need nothing.
- Still sharp, because the feature is smaller than the radius: the 1.4 mm rib ends and the finger hook tips, and the edges of the 0.8 mm tie groove in the bottom face. The Micro-Fit pocket and the USB windows are side-action features, so their edges run across the pull.

## Changes from the owner's test fit
- Rim 0.6 mm proud of the glass (was 1). Bezel 5 mm wider all round (frame 208 x 126 mm). Glass pocket 0.3 mm wider and 0.3 mm shorter than before, with 6.5 mm corners to match the glass.
- Depth: glass + LCD is 1.1 mm and the tallest board part (the UART JST header) is 18.5 mm from the glass front (the owner's measurements). The model's board envelope is 18.5 mm deep everywhere. The owner set the housing to 27 mm overall to the insert pads, which leaves 1.9 mm from that envelope to the back wall, so nothing runs behind the board: the harness and the USB-C lead run in the free band below it. The glass pocket depth stays at the test-fitted 0.6 + 1.8 mm. The display standoffs are about 15 mm long, with 10.6 mm roots so the drafted tip keeps a 1 mm wall.
- Tub wall and M5 inserts brought in 3.5 mm (inserts 155 x 89 mm, corners still concentric) for a wider ledge behind the glass. That leaves about 0.6 mm from the tub wall to the LCD module's sides and bottom on Waveshare's drawing.
- USB: one merged window (no web between the ports), centred 5.9 mm behind the glass front, now 50% taller (43.5 mm) and on the **left** wall (see below). Its front edge stops at the back of the glass frame, so a fat plug overmould may touch the frame there.
- Micro-Fit cutout is Molex's recommended 4-circuit panel cutout: body 7.21 x 7.11, ear slot 10.90 x 4.06, key notch 1.98 wide to 8.71 overall, corners 0.15 (Molex allows 0.18 max; this overrides the 1 mm inside-radius rule). On the model the ear barbs press about 0.4 mm into the slot edges at a 2 mm panel, which is the ears flexing.
- The zip-tie anchors still end below the bezel's bottom edge, which now sits about 7 mm below the tub, so they hang about 8 mm below the tub.
- Heat-set insert holes have a 1 mm x 45 deg lead-in chamfer at the pad face.

- From the owner's second test print: the right-hand tub wall (+X, seen from the front) moved out 2 mm, and that side's two inserts moved with it, so the tub is 173 x 107 mm, 1 mm off centre to the right, with a 157 x 91 mm insert pattern (still concentric with the corners).

- From the second test print (the owner's mark-ups): bottom tub wall 2 mm lower with its inserts (tub 173 x 107 mm, insert pattern 157 x 91 mm, still concentric with the corners); Micro-Fit at y = -6.7 mm, as far back as it goes with a 1 mm wall behind its pocket and nothing standing proud of the back face (the owner first moved it back 1.5 mm, then asked for no bulge); screen opening corner radius 8.5 mm (was 6.5).
- USB-C window realigned to Waveshare's dimension drawing: with the display rotated, UART1 sits at about z = -1.65 mm and the native port at about z = +13.5 mm. The window is 50% taller than the span plus 14 mm. A 1 mm relief channel in the back of the bezel flange, along the plug's path from the wall to the frame edge, lets a plug overmould (about 6.5 mm thick) go in past the flange; it leaves 1 mm behind the glass.

## Display rotated 180 deg
- The owner rotated the display in its face so the driver board no longer lands on the Micro-Fit. The board now sits in the upper part of the tub (about z = -23.6 to 49.8 mm), and the band below it is free.
- The 4 display standoffs and screws follow the rotated insert pattern (now 1.02 mm above centre instead of below).
- The board's USB-C ports are now on the left (-X) edge, so the merged USB window moved to the left wall. UART1 sits at about z = -4.6 mm and the native port at about z = +10.4 mm (param `usb2_z`, still an estimate).
- The USB-C pigtail plugs in with its cable leaving downward, so the native port above it stays usable.
- The Pololu buck moved to the free column right of the board (centre x = 70 mm, pin row at z = 7.3 mm, M2 bosses at (63.1, 24.3) and (76.9, 24.3)).
- Harness: out of the top of the Micro-Fit, then one horizontal run below the board, 12 V pair stacked under the twisted CAN pair, held by 4 alternating fingers (x = -24.2, -2.2, 19.8, 41.8, z = -30.8; each cavity centred in an outside rib cell; the hex grid was shifted 9.65 mm down to line up with them). At the right end the CAN pair turns up into the CAN plug (on the board's right edge); the 12 V pair dips under the lower-right display standoff and rises beside the Pololu to its VIN/GND pins.
- The USB-C pigtail leaves the plug downward, runs down the left side, along the bottom in front of the Micro-Fit, and up the right side to the Pololu.
- With the measured 1.1 mm glass + LCD, the Micro-Fit, its pocket box and the USB plug overmould no longer overlap the display.
- The display's M3 insert faces are 9 mm behind the glass front (the owner's measurement), so the standoffs are 11.4 mm long. Still unmeasured: the thread depth in those inserts. The M3 x 6 screw reaches 4 mm past the seat, so check it does not bottom out.

## Not yet measured (rough, adjustable parameters in the model)
- **Check before printing:** the driver board's real outline and connector positions after the 180 deg rotation. The model's board is a rough block scaled from a photo of the drawing.
- Native USB-C port position on the board (param `usb2_z`), for the left side window.
- Thread depth of the display's M3 inserts (an M3 x 6 screw goes in 4 mm). Glass + LCD (1.1 mm) and the tallest part (18.5 mm) are measured.
- Module height on the glass (the centred tub leaves about 3.5 mm above the module top).
- Pololu mounting hole positions and pin order (estimated from the drawing outline).

## Ribs and stiffness
- Hex grid on the **outside** of the back wall: 22 mm cells, 1.4 mm thick at the root, 3 mm tall, with 3 deg draft and a perimeter rib 5.5 mm in from the back edge. The inside wall is smooth, so the wires don't touch the ribs. Each display screw counterbore has a ring that ties the ribs in and keeps the screw path open. The 4 insert pads stand 1 mm proud of the rib tops.
- Natural frequencies are hand estimates; no FE was run. With the pod gone the unit is lighter and the back wall is closed, so the lowest mode (whole unit on the 4 corner inserts, about 70 to 85 Hz before) should only go up. In the car, the dash bracket will probably set the lowest mode, so make it stiffer than the unit.
- Model checks: the only undercuts are the Micro-Fit pocket and the USB side windows, the housing prints back-down on its 4 pads with a thin support layer under the ribs, and no parts overlap apart from the intended insert knurl interference. These are model checks, not a substitute for a qualified review.
