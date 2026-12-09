get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

# Two shapefile exports of different projections in one run:
# each must contain the area of its projection.
# (Shapefiles are binary and differ between shapelib versions, so only
# the number of area records is checked, not the file contents.)
therion_copy_files(thconfig data.th)
add_custom_target(_samples-verify-ref-${SAMPLE_NAME}
    COMMAND ${CMAKE_COMMAND} -E rm -rf plan extended
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output thconfig
    COMMAND ${CMAKE_COMMAND} -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check.cmake
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
add_dependencies(_samples-verify-ref-${SAMPLE_NAME} therion)
add_dependencies(samples-verify-ref _samples-verify-ref-${SAMPLE_NAME})
