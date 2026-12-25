file(GLOB FONT_SRCS "fonts/*.c")
idf_component_register(
    SRCS "src/dash_ui.cpp" ${FONT_SRCS}
    INCLUDE_DIRS "include"
    REQUIRES dashcore lvgl)
