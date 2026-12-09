get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

# invalid joins must be reported with their error message
therion_copy_files(data.th join-point-scrap.th join-three-scraps.th thconfig-point-scrap thconfig-three-scraps)

add_test(NAME samples-${SAMPLE_NAME}-point-scrap
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output -q -L thconfig-point-scrap
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(samples-${SAMPLE_NAME}-point-scrap PROPERTIES
    PASS_REGULAR_EXPRESSION "scrap can not follow not scrap -- s1@test")

add_test(NAME samples-${SAMPLE_NAME}-three-scraps
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output -q -L thconfig-three-scraps
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(samples-${SAMPLE_NAME}-three-scraps PROPERTIES
    PASS_REGULAR_EXPRESSION "join of more than 2 scraps not supported -- s1@test")
