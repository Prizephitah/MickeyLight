cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(mickey_light_tests)

target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
)

target_sources(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/color_math.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/led_effects.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/light_state.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/button_logic.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/zigbee_adapter.c
    src/test_smoke.c
    src/test_color_math.c
    src/test_led_effects.c
    src/test_light_state.c
    src/test_button_logic.c
    src/test_zigbee_adapter.c
)
