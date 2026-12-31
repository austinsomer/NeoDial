add_library(neodial_radio STATIC
    band.c
    schedule.c
    stations.c
)
target_include_directories(neodial_radio PUBLIC include)
target_link_libraries(neodial_radio
    PUBLIC echo_core echo_library echo_hal
    PRIVATE echo_options echo_compact
)

add_library(neodial_radio_extras STATIC station_file.c)
target_link_libraries(neodial_radio_extras PRIVATE neodial_radio echo_options echo_compact)
target_link_libraries(neodial_radio PUBLIC neodial_radio_extras)

if(CMAKE_CROSSCOMPILING)
    target_compile_definitions(neodial_radio_extras PRIVATE ECHO_STARTUP_SECTIONS)
    target_compile_options(neodial_radio_extras PRIVATE -fno-lto -g)
    target_compile_definitions(neodial_radio PRIVATE ECHO_STARTUP_SECTIONS)
endif()
