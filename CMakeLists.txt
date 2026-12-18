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

set(MICKEYLIGHT_VERSION "" CACHE STRING "Firmware SemVer or compact dev timestamp version")
if(NOT MICKEYLIGHT_VERSION)
    set(MICKEYLIGHT_VERSION "dev-unknown")
endif()

set(MICKEYLIGHT_SW_VER "${MICKEYLIGHT_VERSION}")
string(LENGTH "${MICKEYLIGHT_SW_VER}" _sw_ver_len)
if(_sw_ver_len GREATER 16)
    string(REGEX REPLACE "\\+.*$" "" MICKEYLIGHT_SW_VER "${MICKEYLIGHT_SW_VER}")
    string(LENGTH "${MICKEYLIGHT_SW_VER}" _sw_ver_len)
    if(_sw_ver_len GREATER 16)
        string(SUBSTRING "${MICKEYLIGHT_SW_VER}" 0 16 MICKEYLIGHT_SW_VER)
    endif()
endif()

set(MICKEYLIGHT_UF2_NAME "${CONFIG_KERNEL_BIN_NAME}_${MICKEYLIGHT_VERSION}.uf2")

target_compile_definitions(app PRIVATE
    MICKEYLIGHT_VERSION_STR="${MICKEYLIGHT_VERSION}"
    MICKEYLIGHT_SW_VER_STR="${MICKEYLIGHT_SW_VER}"
)

target_include_directories(app PRIVATE src include)

if(CONFIG_BUILD_OUTPUT_UF2)
    add_custom_target(copy_uf2_to_dist ALL
        DEPENDS zephyr_final
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_SOURCE_DIR}/dist"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_BINARY_DIR}/zephyr/${CONFIG_KERNEL_BIN_NAME}.uf2"
            "${CMAKE_CURRENT_SOURCE_DIR}/dist/${MICKEYLIGHT_UF2_NAME}"
        COMMENT "Copying firmware UF2 to dist/${MICKEYLIGHT_UF2_NAME}"
    )
endif()
