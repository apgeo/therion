# Run therion --check in a new folder. Compare the reported messages with a
# reference and the end of the output with the expected summary, and make sure
# that only the --diagnostics file and check.log (with -l) were created.
# Usage: cmake -DTHERION=<exe> -DINPUT_FILES=<files> -DCASE_NAME=<name> [-DOPTIONS=<options>]
#   -DEXPECT_EXIT=<code> -DSUMMARY=<text> -DREFERENCE=<file> -P check-mode.cmake
set(FOLDER ${CMAKE_CURRENT_BINARY_DIR}/run-${CASE_NAME})
file(REMOVE_RECURSE ${FOLDER})
file(COPY ${INPUT_FILES} DESTINATION ${FOLDER})
execute_process(COMMAND ${EMULATOR} ${THERION} --check -x -L --diagnostics diagnostics.json ${OPTIONS} thconfig-${CASE_NAME}
                WORKING_DIRECTORY ${FOLDER}
                RESULT_VARIABLE EXIT_CODE OUTPUT_VARIABLE OUTPUT ERROR_VARIABLE OUTPUT)
if (NOT EXIT_CODE EQUAL EXPECT_EXIT)
    message(FATAL_ERROR "therion exit code ${EXIT_CODE}, expected ${EXPECT_EXIT}:\n${OUTPUT}")
endif()
string(REPLACE "\r\n" "\n" OUTPUT "${OUTPUT}")
string(LENGTH "${SUMMARY}\n" SUMMARY_LENGTH)
string(LENGTH "${OUTPUT}" OUTPUT_LENGTH)
math(EXPR BEGIN "${OUTPUT_LENGTH} - ${SUMMARY_LENGTH}")
if (BEGIN GREATER_EQUAL 0)
    string(SUBSTRING "${OUTPUT}" ${BEGIN} -1 OUTPUT_END)
endif()
if (NOT OUTPUT_END STREQUAL "${SUMMARY}\n")
    message(FATAL_ERROR "the output does not end with\n${SUMMARY}\n----\n${OUTPUT}")
endif()
file(GLOB_RECURSE CREATED LIST_DIRECTORIES true RELATIVE ${FOLDER} ${FOLDER}/* ${FOLDER}/.xtherion.dat)
list(REMOVE_ITEM CREATED ${INPUT_FILES} diagnostics.json check.log)
if (CREATED)
    message(FATAL_ERROR "created in check mode: ${CREATED}")
endif()
file(READ ${FOLDER}/diagnostics.json JSON)
# the version differs from build to build
string(REGEX REPLACE "\"therion\": \"[^\"]*\"" "\"therion\": \"VERSION\"" JSON "${JSON}")
file(READ ${REFERENCE} REF)
if (NOT JSON STREQUAL REF)
    message(FATAL_ERROR "the diagnostics differ from ${REFERENCE}:\n${JSON}")
endif()
# errors that are not printed are written into the log, too
if (EXISTS ${FOLDER}/check.log)
    file(STRINGS ${FOLDER}/check.log IN_LOG REGEX "^not shown, probably caused by the errors above: error -- ")
    string(REGEX MATCHALL "\"follow_on\": true" IN_JSON "${JSON}")
    list(LENGTH IN_LOG LOG_COUNT)
    list(LENGTH IN_JSON JSON_COUNT)
    if (NOT LOG_COUNT EQUAL JSON_COUNT)
        message(FATAL_ERROR "${LOG_COUNT} not shown errors in the log, ${JSON_COUNT} in the diagnostics")
    endif()
endif()
