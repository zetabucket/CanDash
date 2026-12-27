# ZombieVerter limit flash

If any watched value goes past the limit the ZombieVerter itself is set to, the whole screen flashes red at 1 Hz. The status bar fault banner names the value and the limit, for example `LIMIT  idc 119.0 A > idcmax 100.0 A`, and shares the banner with ZombieVerter faults (see [faults.md](faults.md)). The tile showing that value (if one is on the page) also switches to its alarm style.

![Limit flash demo](limit_flash_demo.gif)

[Full video](limit_flash_demo.mp4) (43 s, real time; the drive cycle runs 4x).

| Value | Limit setting | Breach when |
|---|---|---|
| udc | udclim | above |
| udc | udcmin | below |
| idc | idcmax | above |
| idc | idcmin | below (regen; taken as negative whichever sign it's stored with) |
| speed (motor rpm) | revlim | above |
| tmphs | tmphsmax | above |
| tmpm | tmpmmax | above |
| BMS_Vmax | BMS_VmaxLimit | above |
| BMS_Vmin | BMS_VminLimit | below |
| BMS_Tmax | BMS_TmaxLimit | above |
| BMS_Tmin | BMS_TminLimit | below |

## Behaviour
- The limits are read back from the ZombieVerter over SDO every 2 s, so changing them in the web interface takes effect on the dash within a few seconds. Nothing is configured on the dash.
- The values are polled at 2 Hz on every page (pack current at 10 Hz), so a breach shows even when that value isn't on screen.
- To clear, a value has to come back inside by a small margin: 2 V, 5 A, 100 rpm, 2 °C on the inverter and motor, 0.01 V per cell, 1 °C on cells. That stops it chattering on the edge.
- It isn't latched. It stops by itself once everything is back inside.
- A rule is skipped while its value or limit is unknown or stale (value older than 2 s, limit older than 10 s). That makes it fail quiet. In listen-only mode there's no SDO, so nothing is checked.
- The flash sits on top of everything, including Settings and the editor, but never takes touches.

> Indicator only. The ZombieVerter enforces these limits itself, by derating and cutting back. The flash just makes a breach hard to miss. It doesn't replace the BMS or the ZombieVerter's own protection, and nothing may depend on it.

## Demo
The WLTP demo answers these settings with deliberately tight limits (idcmax 100 A, tmphsmax 70 °C), so hard pulls in the Extra High phase, and the inverter heatsink near the end of the cycle, trip it. It also raises the matching RX7 faults: amber POWER REDUCED from 60 °C, and red INVERTER OVERHEATING past 70 °C. To render the video: `./sim/build/dash_sim limits limits.rgb`, then `ffmpeg -f rawvideo -pix_fmt rgb24 -s 800x480 -r 10 -i limits.rgb -c:v libx264 -pix_fmt yuv420p limits.mp4`.
