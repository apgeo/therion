get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)
therion_copy_files(cave.th thconfig missing/therion.ini missing/thconfig)

# usage: therion_add_error_test(<name> <directory> <regular expression for the error> <for what must not be there>)
function(therion_add_error_test NAME DIR PASS FAIL)
    add_test(NAME ${NAME}
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> --reproducible-output -q -L thconfig
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${DIR})
    set_tests_properties(${NAME} PROPERTIES
        PASS_REGULAR_EXPRESSION "${PASS}"
        FAIL_REGULAR_EXPRESSION "${FAIL};AddressSanitizer;runtime error:")
endfunction()

# MetaPost does not start: no object may be reported
therion_add_error_test(samples-${SAMPLE_NAME}-missing missing
    "error -- metapost exit code"
    "error while drawing")

# a MetaPost error must be reported with the object being drawn
find_program(MPOST_EXECUTABLE mpost)
if (MPOST_EXECUTABLE)
    therion_add_error_test(samples-${SAMPLE_NAME} .
        "error -- cave.th \\[31\\] -- error while drawing line in scrap s2@test -- metapost exit code"
        "error while drawing[^\n]* scrap s1")
endif()
