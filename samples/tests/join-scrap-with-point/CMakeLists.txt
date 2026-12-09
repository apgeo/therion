get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

therion_copy_files(data.th join-scrap-point.th join-scraps-lines.th thconfig thconfig-lines)

# therion must reject a point after the first scrap with an error message, not crash
add_test(NAME samples-${SAMPLE_NAME}
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output -q -L thconfig
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(samples-${SAMPLE_NAME} PROPERTIES
    PASS_REGULAR_EXPRESSION "point or line can not follow scrap")

# a scrap join followed by a join of line points stays valid
add_test(NAME samples-${SAMPLE_NAME}-lines
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output -q -L thconfig-lines
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
