cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(mickey_light)

target_sources(app PRIVATE
    src/main.c
    src/color_math.c
    src/led_effects.c
    src/light_state.c
    src/button_logic.c
    src/nvs_store.c
    src/led_hw.c
    src/button_hw.c
    src/zigbee_adapter.c
    src/zigbee_app.c
)

target_include_directories(app PRIVATE src include)
