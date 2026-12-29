# run therion, then print its log file, so that the test can check both
execute_process(COMMAND ${EMULATOR} ${THERION} --reproducible-output -q -l ${NAME}.log thconfig-${NAME}
    RESULT_VARIABLE RESULT)
file(READ ${NAME}.log LOG)
message("${LOG}")
if (NOT RESULT EQUAL 0)
    message(FATAL_ERROR "therion exit code: ${RESULT}")
endif()
