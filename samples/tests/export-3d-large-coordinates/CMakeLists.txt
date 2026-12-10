get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

therion_copy_files(thconfig thconfig.select)

add_test(NAME sample-${SAMPLE_NAME}
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output thconfig
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
set_tests_properties(sample-${SAMPLE_NAME} PROPERTIES
    PASS_REGULAR_EXPRESSION "out of range of the Survex 3D format")

add_test(NAME sample-${SAMPLE_NAME}-select
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output thconfig.select
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
set_tests_properties(sample-${SAMPLE_NAME}-select PROPERTIES
    FAIL_REGULAR_EXPRESSION "out of range of the Survex 3D format")
