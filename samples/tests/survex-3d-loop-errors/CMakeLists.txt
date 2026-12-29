get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

add_executable(sample-list3d EXCLUDE_FROM_ALL list3d.cxx)
target_link_libraries(sample-list3d PRIVATE img)

# Each kind of loop closure is run in its own directory.
function(add_loop_errors_test CLOSURE)
    set(DIR ${CMAKE_CURRENT_BINARY_DIR}/${CLOSURE})
    configure_file(thconfig ${DIR}/thconfig COPYONLY)
    configure_file(therion.ini ${DIR}/therion.ini COPYONLY)

    add_custom_command(
        OUTPUT ${DIR}/loops.txt
        DEPENDS therion sample-list3d ${CMAKE_CURRENT_SOURCE_DIR}/thconfig
        COMMAND ${CMAKE_COMMAND} -E env "THERION=${DIR}"
                ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion> ${ARGN} thconfig
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:sample-list3d> loops.3d loops.txt
        WORKING_DIRECTORY ${DIR}
    )

    add_custom_target(_samples-verify-ref-${SAMPLE_NAME}--${CLOSURE}
        DEPENDS ${DIR}/loops.txt
        COMMAND diff -ub loops.txt ${CMAKE_CURRENT_SOURCE_DIR}/loops-${CLOSURE}.txt.ref
        WORKING_DIRECTORY ${DIR}
    )

    add_dependencies(samples-verify-ref _samples-verify-ref-${SAMPLE_NAME}--${CLOSURE})
endfunction()

# --reproducible-output selects Therion's own loop closure
add_loop_errors_test(therion --reproducible-output)

find_program(CAVERN_EXECUTABLE cavern)
if (CAVERN_EXECUTABLE)
    add_loop_errors_test(survex)
else()
    message(STATUS "cavern not found, skipping the Survex part of sample ${SAMPLE_NAME}")
endif()
