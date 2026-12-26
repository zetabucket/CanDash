# WLTP demo

![WLTP demo](wltp_demo.gif)

The whole WLTC Class 3b cycle (1800 s) through the real UI, sped up 30x. Full quality: [wltp_demo.mp4](wltp_demo.mp4).

## On the dash
1. Disconnect CAN, or leave the ZombieVerter off. The demo is refused while a ZombieVerter is answering.
2. Hold the status bar 0.8 s to open Settings, then tap **PLAY WLTP DEMO**.
3. The status bar shows `DEMO  WLTP <phase> <seconds>` in amber for as long as it runs. The cycle runs in real time (30 min) and loops.
4. To stop, open Settings and tap **STOP DEMO**, or power-cycle the dash. The demo is never saved.

While the demo runs, the CAN driver is stopped (no frames in or out). Each poll request goes to an in-process model (`dashcore/src/demo_zv.cpp`) that answers the way the ZombieVerter does, so the demo uses the same poller, decode, alarm and display paths as live data.

## In the simulator
```
./build-sim/dash_sim wltp wltp.rgb 20     # 20 = speed-up
ffmpeg -f rawvideo -pix_fmt rgb24 -s 800x480 -r 15 -i wltp.rgb -c:v libx264 -pix_fmt yuv420p wltp.mp4
```

## Model
- Speed trace: WLTC Class 3b from UN GTR No. 15, checked against its phase distances (3.095 / 4.756 / 7.162 / 8.254 km) in `test_core`.
- Vehicle: 1450 kg, CdA 0.56 m², Crr 0.011, 88 % drive efficiency, 70 % regen capped at 40 kW, 0.6 kW auxiliaries, 96s pack, 40 kWh, 0.1 Ω.
- Result over one cycle: 23.3 km, about 133 Wh/km, SOC 85 to 77 %, motor about 67 °C and inverter about 75 °C at the end. Temperatures come from rough first-order models.

These numbers are for the display only. They are not a range or thermal prediction for the car.
