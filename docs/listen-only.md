# Listen-only mode: CAN-map frames

If you'd rather the dash never transmits, turn on listen-only in Settings and have the
ZombieVerter broadcast the values instead. These lines match `kDefaultCanMap` in
`components/dashcore/src/canmap_rx.cpp` (IDs 0x5B0 to 0x5B2, free per the ID survey). Set
`CanMapCan 0` so they go out on CAN1, then run them in the terminal (IDs in decimal):

```
can tx power 1456 0 16 10 0
can tx idc 1456 16 16 10 0
can tx udc 1456 32 16 10 0
can tx SOC 1456 48 8 1 0
can tx opmode 1456 56 8 1 0
can tx speed 1457 0 16 1 0
can tx Veh_Speed 1457 16 16 10 0
can tx tmpm 1457 32 8 1 0
can tx tmphs 1457 40 8 1 0
can tx lasterr 1457 48 8 1 0
can tx BMS_Vmin 1458 0 16 1000 0
can tx BMS_Vmax 1458 16 16 1000 0
can tx BMS_Tmax 1458 32 8 1 0
can tx uaux 1458 40 16 10 0
save
```

Only those 14 values are available in listen-only mode. Tiles assigned to anything else show `---`.

