get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

therion_add_sample_with_ref(${SAMPLE_NAME} thconfig
    OUTPUT database.csv
    DEPENDS_SRC data.th
)

therion_copy_files(thconfig.nodecl nodecl.th thconfig.undated undated.th thconfig.late late.th)

# without an explicit declination, the leg needing the model must be reported
add_test(NAME sample-${SAMPLE_NAME}-nodecl
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output thconfig.nodecl
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
set_tests_properties(sample-${SAMPLE_NAME}-nodecl PROPERTIES
    PASS_REGULAR_EXPRESSION "nodecl.th \\[11\\] -- automatic declination calculation before 1900 not supported")

# undated shots take the earliest date, which is out of the range here
add_test(NAME sample-${SAMPLE_NAME}-undated
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output thconfig.undated
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
set_tests_properties(sample-${SAMPLE_NAME}-undated PROPERTIES
    PASS_REGULAR_EXPRESSION "undated.th \\[18\\] -- .*undated.th \\[7\\] -- automatic declination calculation before 1900 not supported")

# after the range of the model, an explicit declination must be accepted too
add_test(NAME sample-${SAMPLE_NAME}-late
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output thconfig.late
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)
set_tests_properties(sample-${SAMPLE_NAME}-late PROPERTIES
    FAIL_REGULAR_EXPRESSION "not supported")
