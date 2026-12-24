get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

# warnings and errors must be written to the --diagnostics file with their
# source location and the stations they refer to, together with the results of
# the run (without the group proj, which depends on the PROJ version)
therion_copy_files(data.th error.th results.th results.th2 therion.ini
    thconfig-warnings thconfig-error thconfig-results)

foreach(CASE_NAME warnings error results)
    if (CASE_NAME STREQUAL "results")
        set(RESULTS outputs,coordinates,undated_surveys,loop_closure,loops,surveys,projections,scraps,selection)
    else()
        set(RESULTS none)
    endif()
    if (CASE_NAME STREQUAL "error")
        set(EXPECT_EXIT 1)
    else()
        set(EXPECT_EXIT 0)
    endif()
    add_test(NAME samples-${SAMPLE_NAME}-${CASE_NAME}
        COMMAND ${CMAKE_COMMAND} -E env "THERION=${CMAKE_CURRENT_BINARY_DIR}"
            ${CMAKE_COMMAND}
            "-DEMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR}"
            -DTHERION=$<TARGET_FILE:therion>
            -DTHCONFIG=thconfig-${CASE_NAME}
            -DRESULTS=${RESULTS}
            -DEXPECT_EXIT=${EXPECT_EXIT}
            -DREFERENCE=${CMAKE_CURRENT_SOURCE_DIR}/thconfig-${CASE_NAME}.json.ref
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check-diagnostics.cmake
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endforeach()
