add_library(neodial_hal_stubs OBJECT hal_stubs.c)
target_link_libraries(neodial_hal_stubs PUBLIC echo_hal PRIVATE echo_options)

foreach(neodial_test palette draw input dac_keys motion awake bt_menu window home home_dial home_view block_view lists tuner setup dial unlock glide sounds alarm equalizer_panel)
    add_executable(test_${neodial_test} test_${neodial_test}.c hal_file_stubs.c)
    target_link_libraries(test_${neodial_test} PRIVATE neodial_app neodial_hal_stubs echo_options)
    add_test(NAME test_${neodial_test} COMMAND test_${neodial_test})
endforeach()

add_executable(test_meter test_meter.c hal_file_stubs.c)
target_link_libraries(test_meter PRIVATE neodial_app neodial_hal_stubs echo_options m)
add_test(NAME test_meter COMMAND test_meter)

add_executable(test_library test_library.c hal_file_stubs.c)
target_link_libraries(test_library PRIVATE neodial_app neodial_hal_stubs echo_library_scan echo_options)
add_test(NAME test_library COMMAND test_library)

add_executable(test_playlists test_playlists.c memory_files.c)
target_link_libraries(test_playlists PRIVATE neodial_app neodial_hal_stubs echo_library_scan echo_options)
add_test(NAME test_playlists COMMAND test_playlists)

add_executable(test_radio test_radio.c)
target_link_libraries(test_radio PRIVATE neodial_radio echo_options)
add_test(NAME test_radio COMMAND test_radio)

add_executable(test_stations test_stations.c memory_files.c)
target_link_libraries(test_stations PRIVATE neodial_radio echo_library_scan echo_options)
add_test(NAME test_stations COMMAND test_stations)

add_executable(test_usb_screen test_usb_screen.c ${PROJECT_SOURCE_DIR}/engine/platform/device/logic/usb_screen.c)
target_include_directories(test_usb_screen PRIVATE ${PROJECT_SOURCE_DIR}/engine/platform/device/logic/include)
target_link_libraries(test_usb_screen PRIVATE neodial_app echo_options)
add_test(NAME test_usb_screen COMMAND test_usb_screen)
