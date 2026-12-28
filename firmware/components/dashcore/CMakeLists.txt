# Platform-independent core: parameter table, signal store, read-only SDO client, CAN-map decode,
# layout config. No ESP-IDF or LVGL headers, so the same code runs in the desktop simulator/tests.
idf_component_register(
    SRCS "src/params_table.cpp" "src/params_lookup.cpp" "src/signal_store.cpp" "src/zv_sdo.cpp"
         "src/canmap_rx.cpp" "src/dash_config.cpp" "src/dash_poll.cpp" "src/demo_zv.cpp" "src/wltc3b.cpp" "src/fuse_model.cpp" "src/dimmer.cpp" "src/limit_watch.cpp" "src/faults.cpp"
    INCLUDE_DIRS "include")
