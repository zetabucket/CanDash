# Desktop build of the dash: unit tests + simulator. Needs LVGL v8.4.0 checked out next to this
# folder or passed with -DLVGL_DIR=...:
#   git clone -b v8.4.0 --depth 1 https://github.com/lvgl/lvgl.git ../third_party/lvgl
#   cmake -S . -B build && cmake --build build -j && ./build/test_core && ./build/dash_sim shots
cmake_minimum_required(VERSION 3.16)
project(dash_sim C CXX)
set(CMAKE_CXX_STANDARD 17)
set(LVGL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/lvgl" CACHE PATH "LVGL v8.4.0 source")
set(FW "${CMAKE_CURRENT_SOURCE_DIR}/../firmware/components")

file(GLOB_RECURSE LVGL_SRCS "${LVGL_DIR}/src/*.c")
add_library(lvgl STATIC ${LVGL_SRCS})
target_include_directories(lvgl PUBLIC ${LVGL_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
# -DDASH_COLOR8=ON builds the 8 bpp (RGB332) variant used for QSPI panels
option(DASH_COLOR8 "8 bpp RGB332 build" OFF)
if(DASH_COLOR8)
  target_compile_definitions(lvgl PUBLIC LV_COLOR_DEPTH=8)
endif()

file(GLOB CORE_SRCS "${FW}/dashcore/src/*.cpp")
add_library(dashcore STATIC ${CORE_SRCS})
target_include_directories(dashcore PUBLIC ${FW}/dashcore/include)
target_compile_options(dashcore PRIVATE -Wall -Wextra -Werror)

file(GLOB FONT_SRCS "${FW}/dashui/fonts/*.c")
add_library(dashui STATIC ${FW}/dashui/src/dash_ui.cpp ${FONT_SRCS})
target_include_directories(dashui PUBLIC ${FW}/dashui/include)
target_link_libraries(dashui PUBLIC dashcore lvgl)
set_source_files_properties(${FW}/dashui/src/dash_ui.cpp PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra")

add_executable(test_core ../test/test_core.cpp)
target_link_libraries(test_core dashcore)
add_executable(dash_sim main.cpp)
target_link_libraries(dash_sim dashui)
