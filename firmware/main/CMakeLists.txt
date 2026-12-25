idf_component_register(
    SRCS "main.cpp" "board.cpp"
    INCLUDE_DIRS "."
    REQUIRES dashcore dashui lvgl driver esp_lcd esp_timer nvs_flash)
