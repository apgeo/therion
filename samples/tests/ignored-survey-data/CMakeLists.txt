get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

# survey data that can not be used must be reported, correct data must not
therion_copy_files(interleaved.th thconfig-interleaved)

add_test(NAME samples-${SAMPLE_NAME}-interleaved
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output -q -L thconfig-interleaved
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
set_tests_properties(samples-${SAMPLE_NAME}-interleaved PROPERTIES
    PASS_REGULAR_EXPRESSION "station 12@test ignored.*station 21@test ignored.*station 22@test ignored.*station 23@test ignored.*station 24@test ignored"
    FAIL_REGULAR_EXPRESSION "station [1-9]@test ignored;error --;AddressSanitizer;runtime error:")
