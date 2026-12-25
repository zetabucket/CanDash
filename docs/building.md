# Building and flashing

ESP-IDF **v5.3.x** (Waveshare tested this board on 5.3). From `firmware/`:

```
idf.py set-target esp32s3
idf.py build
idf.py -p COMx flash monitor          # the UART USB-C port
```

LVGL 8.4.0 is pulled from GitHub on first build (`main/idf_component.yml`).

Without a toolchain, flash the prebuilt image with esptool or the Espressif web flasher:
`esptool.py --chip esp32s3 -p COMx write_flash 0x0 bin/rx7_dash_merged.bin`. If the board
doesn't enter the bootloader, hold BOOT while plugging in USB.

**Set the UART selector switch (next to the UART port) to UART1 before flashing.** On UART2 the
CH343 enumerates fine (VID 0x1a86 / PID 0x55d3) but esptool fails with "Failed to connect".

### Simulator and tests (any PC with CMake and a C++17 compiler)

```
git clone -b v8.4.0 --depth 1 https://github.com/lvgl/lvgl.git third_party/lvgl
cmake -S sim -B build-sim && cmake --build build-sim -j
./build-sim/test_core
./build-sim/dash_sim docs/screenshots      # writes .ppm frames
```

### When the ZombieVerter firmware changes

The table maps names to the unique ids the dash puts on the bus. Regenerate it from the exact
`param_prj.h` in the car's firmware (the rx7 fork adds keypad items):

```
python tools/gen_params.py <Stm32-vcu>/include/param_prj.h <Stm32-vcu>/include/errormessage_prj.h \
    -o firmware/components/dashcore/src/params_table.cpp
```

Ids never change meaning in the ZombieVerter (new ones are appended), so a stale table only
lacks the new values. Unknown ids show `N/A` and are then left alone.

