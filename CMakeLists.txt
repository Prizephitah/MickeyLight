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

if(CONFIG_BUILD_OUTPUT_UF2)
    add_custom_target(copy_uf2_to_dist ALL
        DEPENDS zephyr_final
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_SOURCE_DIR}/dist"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_BINARY_DIR}/zephyr/${CONFIG_KERNEL_BIN_NAME}.uf2"
            "${CMAKE_CURRENT_SOURCE_DIR}/dist/${CONFIG_KERNEL_BIN_NAME}.uf2"
        COMMENT "Copying firmware UF2 to dist/${CONFIG_KERNEL_BIN_NAME}.uf2"
    )
endif()
