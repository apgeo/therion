# The sample needs loop closure by cavern, so it is built without
# --reproducible-output (which selects Therion's own).
find_program(CAVERN_EXECUTABLE cavern)
if (NOT CAVERN_EXECUTABLE)
    message(STATUS "cavern not found, skipping sample survex-closure-names")
    return()
endif()

get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

therion_copy_files(thconfig thconfig.fail data.th therion.ini)

set(RUN_THERION ${CMAKE_COMMAND} -E env "THERION=${CMAKE_CURRENT_BINARY_DIR}"
    ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion>)

# -d keeps the input of cavern
add_custom_command(
    OUTPUT database.sql thTMPDIR/data.svx
    DEPENDS therion thconfig data.th therion.ini
    COMMAND ${RUN_THERION} -d -l ok.log thconfig
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_custom_target(_samples-verify-ref-${SAMPLE_NAME}--ok
    DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/database.sql ${CMAKE_CURRENT_BINARY_DIR}/thTMPDIR/data.svx
    COMMAND diff -ub database.sql ${CMAKE_CURRENT_SOURCE_DIR}/database.sql.ref
    COMMAND diff -ub thTMPDIR/data.svx ${CMAKE_CURRENT_SOURCE_DIR}/data.svx.ref
    COMMAND grep "^loop closure: Survex" ok.log
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_custom_command(
    OUTPUT fail.sql
    DEPENDS therion thconfig.fail data.th therion.ini
    COMMAND ${RUN_THERION} -l fail.log thconfig.fail
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_custom_target(_samples-verify-ref-${SAMPLE_NAME}--fail
    DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/fail.sql
    COMMAND grep "using loop closure of Therion" fail.log
    COMMAND grep "^loop closure: Therion" fail.log
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_dependencies(samples-verify-ref _samples-verify-ref-${SAMPLE_NAME}--ok _samples-verify-ref-${SAMPLE_NAME}--fail)
