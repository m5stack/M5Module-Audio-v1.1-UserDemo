cmake_minimum_required(VERSION 3.16)
set(PROJECT_VER "v1.0.0")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
project(audio_deck)

idf_build_get_property(deck_sdkconfig SDKCONFIG_CMAKE)
add_custom_target(check_deck_config ALL
    COMMAND "${CMAKE_COMMAND}" "-DDECK_SDKCONFIG=${deck_sdkconfig}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tools/check_config.cmake"
    COMMENT "Checking Audio Deck hardware and SDK configuration"
    VERBATIM)
idf_component_get_property(deck_main main COMPONENT_LIB)
add_dependencies(${deck_main} check_deck_config)

set(asset_dir "${CMAKE_CURRENT_SOURCE_DIR}/main/assets")
partition_table_get_partition_info(asset_capacity "--partition-name assets" "size")
idf_build_get_property(python PYTHON)
add_custom_target(check_assets ALL
    COMMAND "${python}" "${asset_dir}/check_assets.py" "${asset_capacity}"
    COMMENT "Checking Audio Deck artwork and glyphs"
    VERBATIM)

idf_component_get_property(flash_args esptool_py FLASH_ARGS)
idf_component_get_property(flash_sub_args esptool_py FLASH_SUB_ARGS)
esptool_py_flash_target(assets-flash "${flash_args}" "${flash_sub_args}")
foreach(target flash assets-flash)
    esptool_py_flash_to_partition(${target} assets "${asset_dir}/assets.bin")
    add_dependencies(${target} check_assets check_deck_config)
endforeach()
add_dependencies(app-flash check_assets)
