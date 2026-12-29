get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

set(SOURCES thconfig cave.th drawing.th2)
therion_copy_files(${SOURCES})

# The tested report is a part of the log file.
add_custom_command(
    OUTPUT distortion.txt
    DEPENDS therion ${SOURCES} extract-report.cmake
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion>
            --reproducible-output thconfig
    COMMAND ${CMAKE_COMMAND} -DLOG=therion.log -DREPORT=distortion.txt
            -P ${CMAKE_CURRENT_SOURCE_DIR}/extract-report.cmake
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    VERBATIM
)

add_custom_target(_samples-verify-ref-${SAMPLE_NAME}--distortion.txt
    DEPENDS distortion.txt
    COMMAND diff -ub distortion.txt ${CMAKE_CURRENT_SOURCE_DIR}/distortion.txt.ref
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_dependencies(samples-verify-ref
    _samples-verify-ref-${SAMPLE_NAME}--distortion.txt)
