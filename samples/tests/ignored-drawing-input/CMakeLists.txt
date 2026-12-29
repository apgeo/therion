get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

# drawing input that can not be used must be reported, correct input must not
therion_copy_files(survey.th)
find_program(MPOST_EXECUTABLE mpost)

# usage: therion_add_warning_test(<name> <regular expression for the warnings> <for no other warning>)
function(therion_add_warning_test NAME PASS FAIL)
    therion_copy_files(${NAME}.th2 thconfig-${NAME})
    add_test(NAME samples-${SAMPLE_NAME}-${NAME}
        COMMAND ${CMAKE_COMMAND} -DEMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR} -DTHERION=$<TARGET_FILE:therion>
            -DNAME=${NAME} -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    set_tests_properties(samples-${SAMPLE_NAME}-${NAME} PROPERTIES
        PASS_REGULAR_EXPRESSION "${PASS}"
        FAIL_REGULAR_EXPRESSION "${FAIL};error --;CMake Error;AddressSanitizer;runtime error:")
endfunction()

therion_add_warning_test(lines
    "\\[10\\] -- line with less than two points ignored \\(and 2 more, see the log file\\).*all 3 warnings:.*\\[10\\].*\\[12\\].*\\[20\\]"
    "lines.th2 \\[(6|22)\\]")

if (MPOST_EXECUTABLE)
    # the drawn map is needed here: MetaPost fails on an area with no border points
    therion_add_warning_test(areas
        "\\[18\\] -- area without border ignored \\(and 1 more, see the log file\\).*all 2 warnings:.*\\[18\\].*\\[21\\]"
        "areas.th2 \\[14\\]")
endif()

therion_add_warning_test(extra
    "\\[15\\] -- extra point ignored, station not in the scrap -- 3@test \\(and 3 more, see the log file\\).*all 4 warnings:.*\\[16\\] -- extra point ignored, no -dist[^\n]* -- 1@test.*\\[17\\] -- extra point ignored, it lies on[^\n]* -- 1@test.*\\[21\\] -- extra point ignored, no station"
    "extra.th2 \\[[7-9]\\]")

if (MPOST_EXECUTABLE)
    therion_add_warning_test(scraps
        "scraps.th2 \\[22\\] -- scrap without stations, placed at its drawing coordinates -- s3"
        "-- s[1245][\r\n]")
endif()

therion_add_warning_test(joins
    "\\[55\\] -- join ignored, its point is already in another join -- a1 \\(and 1 more, see the log file\\).*all 2 warnings:.*\\[55\\].*\\[57\\] -- join ignored, less than two points"
    "\\[(49|5[0-3])\\] -- join")
