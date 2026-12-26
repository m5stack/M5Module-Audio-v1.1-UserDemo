set(BOARD_SOURCES
    board/audio_out.cpp
    board/buttons.cpp
    board/display.cpp
    board/lights.cpp
)

set(AUDIO_SOURCES
    audio/fft.cpp
    audio/local_audio.cpp
    media/aac_arena.cpp
    media/decoder.cpp
    storage/tf_card.cpp
)

set(UI_SOURCES
    assets/asset_store.cpp
    ui/controller.cpp
    ui/controls.cpp
    ui/draw.cpp
    ui/input.cpp
    ui/local_refresh.cpp
    ui/menu.cpp
    ui/motion.cpp
    ui/scene.cpp
    ui/settings.cpp
    ui/splash.cpp
    ui/widgets.cpp
)

set(APPS_SOURCES
    apps/bluetooth/bt_music.cpp
    apps/bluetooth/lyrics.cpp
    apps/bluetooth/now_playing.cpp
    apps/bluetooth/screen.cpp
    apps/generator/screen.cpp
    apps/generator/tone.cpp
    apps/loopback/measurement.cpp
    apps/loopback/screen.cpp
    apps/monitor/screen.cpp
    apps/radio/screen.cpp
    apps/radio/stream.cpp
    apps/radio/wifi.cpp
    apps/recorder/screen.cpp
    apps/recorder/wav_writer.cpp
    apps/spectrum/levels.cpp
    apps/spectrum/screen.cpp
    apps/tf_player/browser.cpp
    apps/tf_player/screen.cpp
)

set(FONTS_SOURCES
    fonts/deck_cn.c
    fonts/song_font.cpp
    fonts/ui_body13.c
    fonts/ui_disp20.c
    fonts/ui_disp26.c
    fonts/ui_mono10.c
    fonts/ui_mono9.c
    fonts/ui_num34.c
    fonts/ui_small11.c
    fonts/ui_title15.c
)

idf_component_register(
    SRCS main.cpp
        ${BOARD_SOURCES}
        ${AUDIO_SOURCES}
        ${UI_SOURCES}
        ${APPS_SOURCES}
        ${FONTS_SOURCES}
    INCLUDE_DIRS "."
    EMBED_FILES "assets/vinyl.rgb565"
    PRIV_REQUIRES esp_app_format esp_timer esp_driver_gpio esp_driver_i2c esp_driver_i2s
                  bt nvs_flash esp_ringbuf fatfs sdmmc esp_driver_sdspi esp_wifi
                  esp_event esp_netif esp_http_client
)

# The codec allocator wrappers in media/aac_arena.cpp handle the borrowed DMA buffer.
target_link_options(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=media_lib_module_malloc,--wrap=media_lib_module_calloc,--wrap=media_lib_free")
