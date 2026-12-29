get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

# therion --check must report the errors of the input with a summary and must
# not create any file or folder; each case is run in a folder of its own
set(INPUT_FILES cave.th reading.th references.th part.th thconfig-ok thconfig-warnings
    thconfig-nosource thconfig-options thconfig-reading thconfig-references)
therion_copy_files(${INPUT_FILES})

function(add_check_test CASE_NAME EXPECT_EXIT SUMMARY)
    add_test(NAME samples-${SAMPLE_NAME}-${CASE_NAME}
        COMMAND ${CMAKE_COMMAND}
            "-DEMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR}"
            -DTHERION=$<TARGET_FILE:therion>
            "-DINPUT_FILES=${INPUT_FILES}"
            -DCASE_NAME=${CASE_NAME}
            "-DOPTIONS=${ARGN}"
            -DEXPECT_EXIT=${EXPECT_EXIT}
            "-DSUMMARY=${SUMMARY}"
            -DREFERENCE=${CMAKE_CURRENT_SOURCE_DIR}/thconfig-${CASE_NAME}.json.ref
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check-mode.cmake
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endfunction()

add_check_test(ok 0 "check done -- 0 errors, 0 warnings" -x)
add_check_test(warnings 0 "check done -- 0 errors, 1 warning" -x -q)
# not a check, but a wrong command line
add_check_test(options 1 "error -- option --check can't be combined with -d, -b or --print options" -x -d)
# an error after which therion can't go on; without -x it must not wait for a key on Windows
set(REST "not completely checked because of the errors above: the rest of the data")
add_check_test(nosource 1 "${REST}\ncheck done -- 1 error, 0 warnings")
# therion goes on after errors while reading and in references
set(REST "not completely checked because of the errors above: survey network, exports")
add_check_test(reading 1 "6 more errors not shown, probably caused by the errors above (see check.log)\n${REST}\ncheck done -- 22 errors, 0 warnings" -x -l check.log)
add_check_test(references 1 "2 more errors not shown, probably caused by the errors above (see the --diagnostics file)\n${REST}\ncheck done -- 8 errors, 0 warnings" -x)
