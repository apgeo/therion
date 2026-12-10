get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

therion_copy_files(thconfig)

# an overlong UTF-8 form in a title must be reported, not decoded
add_test(NAME sample-${SAMPLE_NAME}
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output thconfig
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
set_tests_properties(sample-${SAMPLE_NAME} PROPERTIES
    PASS_REGULAR_EXPRESSION "invalid UTF-8 string")
