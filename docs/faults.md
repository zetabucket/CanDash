# Fault display

The bottom status bar shows faults from the ZombieVerter's RX7 fault manager. The dash stays read-only: it reads the fault values over SDO the same way it reads every other value, or decodes them from a CAN-map frame in listen-only mode.

| | |
|---|---|
| ![Red fault](screenshots/16_fault_banner.png) | ![Next message](screenshots/18_fault_banner_next.png) |
| Red: CONTWELD, during its 5 s flash. "1/2" means there's a second message | Tap the banner for the next one (amber ISOLOW) |
| ![Info](screenshots/19_fault_info.png) | ![Demo](screenshots/20_demo_invhot_banner.png) |
| Info: HV discharging, plus a check switched off | WLTP demo: POWER REDUCED as the inverter nears its limit |

## Interface (version 3, agreed with the ZombieVerter side; the masks moved from 2307-2310 to 2400-2403 in v3)
| Param id | Name | Meaning |
|---|---|---|
| 2306 | ContStat | 0 Off, 1 Closed, 2 Bleeding, 3 Ok, 4 NoSense, 5 Welded, 6 BusLost |
| 2400 | FltRed | Active red faults, 14 bits |
| 2401 | FltAmber | Active amber faults, 10 bits |
| 2402 | FltRedEn | Red checks switched on |
| 2403 | FltAmbEn | Amber checks switched on |

The bit table and texts are in `dashcore/faults.cpp`, and they match `rx7_fault_frame.md` in the project files.
- **Red bits 0 to 13:** CONTWELD, BUSLOST, PRECHARGE, OVERVOLT, HVIL, BMSLOST, CELLHIGH, CELLLOW, BATTHOT, MOTORHOT, INVHOT, LVFAIL, ISOFAULT, SOCCRIT.
- **Amber bits 0 to 9:** BATTCOLD, IMBALANCE, SOCLOW, HOTDERATE, LVLOW, SHUNTLOST, CONTNOSENSE, KEYPADLOST, INVCANLOST, ISOLOW.

The masks and ContStat are polled at 4 Hz on every page, and the enable masks every 2 s.

## What it shows
- **Order:** red, then amber, then info. ZombieVerter red faults come first, then limit breaches (see [limits.md](limits.md)), then amber, then info.
- **Colours:** a red banner with white text, an amber banner with black text, or a blue banner for info.
- **Text:** the headline and the action line alternate every 2.5 s, because they don't fit side by side.
- **Several messages:** the banner shows "1/3", and a tap moves to the next one. After 10 s without a tap it goes back to the top message. Long-pressing the status bar still opens Settings.
- **Flash:** a new red fault flashes the whole screen red at 1 Hz for 5 s. A limit breach flashes for as long as it lasts.
- **Clearing:** the dash doesn't latch anything. CONTWELD and BUSLOST stay set until a power cycle because the ZombieVerter latches them. Everything else clears when the ZombieVerter clears it, 2 s after the condition goes away.
- **Unknown bits** (from a newer ZombieVerter) still show, as "VCU FAULT Rn" in red or "VCU WARNING An" in amber.
- **Checks switched off** in the ZombieVerter config show as an info line, for example "2 FAULT CHECKS OFF".

## Stale data
- **No reply for 1 s:** the banner shows NO DATA FROM VCU, in red if the last known opmode was Run, Precharge, Charge or Preheat, otherwise amber. The last known faults stay listed after it. A stale clear never looks healthy.
- **Stock ZombieVerter firmware** (no fault manager): the ZombieVerter answers "no such parameter", so the banner shows a steady amber NO FAULT DATA FROM VCU. It stays until the RX7 fork is flashed.
- **Listen-only mode:** map ContStat (2306) and 2400 to 2403 into a CAN-map frame on the ZombieVerter. Otherwise the banner shows NO DATA.

> Indicator only. The ZombieVerter acts on these faults itself. The banner doesn't replace the hard-wired BMS fault, IMD fault and HV-on lamps, and nothing may depend on the dash.
