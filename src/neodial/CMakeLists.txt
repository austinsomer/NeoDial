add_library(neodial_window STATIC
    window_entry.c
    window_fonts.c
    ../np_faces/lock_clock.c
    ../np_faces/window_views.c
)
target_include_directories(neodial_window PUBLIC include PRIVATE ../np_faces)
if(CMAKE_CROSSCOMPILING)
    target_compile_definitions(neodial_window
        PUBLIC NEODIAL_WINDOW_SECTIONS
        PRIVATE ECHO_NP_FACES_SECTIONS ECHO_RESIDENT_TABLES
    )
endif()
target_link_libraries(neodial_window
    PUBLIC echo_core echo_gfx echo_ui
    PRIVATE neodial_app echo_options echo_compact echo_lto
)

add_library(neodial_extras STATIC
    bt_menu.c
    clock_setup.c
    library_menu.c
    setup.c
    spoken_lists.c
    station_editor.c
    ../extras/alarm.c
    ../extras/alarm_panel.c
    ../extras/equalizer_panel.c
    ../extras/home_dial.c
    ../extras/panels.c
    ../extras/playlist_file.c
    ../extras/playlist_index.c
    ../extras/playlist_panel.c
    ../extras/sounder.c
    ../extras/utility_panel.c
)
if(NEODIAL_BLUETOOTH_LOG)
    target_sources(neodial_extras PRIVATE bt_log.c)
    add_compile_definitions(NEODIAL_BLUETOOTH_LOG)
endif()
target_link_libraries(neodial_extras PRIVATE neodial_app echo_options echo_compact)
if(CMAKE_CROSSCOMPILING)
    target_sources(neodial_extras PRIVATE ${PROJECT_SOURCE_DIR}/engine/src/engine/equalizer_files.c)
    target_compile_options(neodial_extras PRIVATE -fno-lto -g)
endif()

add_library(neodial_app STATIC
    app.c
    awake.c
    block_view.c
    catalog.c
    dial.c
    chrome.c
    cover.c
    dac_keys.c
    draw.c
    icons.c
    fonts.c
    history_facts.c
    glide.c
    home.c
    home_view.c
    input.c
    meter.c
    motion.c
    now_playing.c
    palette.c
    pointer_list.c
    prefs.c
    row_list.c
    song_favorites.c
    station_player.c
    tuner.c
    unlock.c
    window.c
)
set_target_properties(neodial_app PROPERTIES LINK_INTERFACE_MULTIPLICITY 3)
target_include_directories(neodial_app PUBLIC include)
target_compile_definitions(neodial_app PUBLIC NEODIAL_VERSION="${ECHO_FIRMWARE_VERSION}")
if(CMAKE_CROSSCOMPILING)
    target_compile_definitions(neodial_app PRIVATE ECHO_RESIDENT_TABLES ECHO_STARTUP_SECTIONS)
endif()
target_link_libraries(neodial_app
    PUBLIC neodial_window neodial_extras neodial_radio echo_engine echo_fonts echo_ui echo_gfx echo_hal
    PRIVATE echo_options echo_compact echo_lto
)
