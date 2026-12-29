get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

therion_copy_files(thconfig thconfig.corrected cave.th)

# The list of suspect shots is a part of the log file.
add_custom_command(
    OUTPUT suspect-shots.txt
    DEPENDS therion thconfig cave.th
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion>
            --reproducible-output -l therion.log thconfig
    COMMAND sed -n "/# suspect shots #/,/# end of suspect shots #/p" therion.log > suspect-shots.txt
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

# The same data with the first hint of each group of loops applied: the loops
# have to close with the errors the hints gave.
add_custom_command(
    OUTPUT loop-errors-corrected.txt
    DEPENDS therion thconfig.corrected cave.th
    COMMAND sed -e "s/^    1 2 7.57 123 -7/    1 2 7.57 213 -7/"
                -e "s/^    6 7 8.13 290 -22/    6 7 8.13 290 22/"
                -e "s/^    9 10 82.1 297 -4/    9 10 8.21 297 -4/" cave.th > cave-corrected.th
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion>
            --reproducible-output -l corrected.log thconfig.corrected
    COMMAND sed -n "/# loop errors #/,/# end of loop errors #/p" corrected.log > loop-errors-corrected.txt
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_custom_target(_samples-verify-ref-${SAMPLE_NAME}--suspect-shots.txt
    DEPENDS suspect-shots.txt loop-errors-corrected.txt
    COMMAND diff -ub suspect-shots.txt ${CMAKE_CURRENT_SOURCE_DIR}/suspect-shots.txt.ref
    COMMAND ${CMAKE_COMMAND} -DHINTS=suspect-shots.txt -DERRORS=loop-errors-corrected.txt
            -P ${CMAKE_CURRENT_SOURCE_DIR}/compare.cmake
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_dependencies(samples-verify-ref
    _samples-verify-ref-${SAMPLE_NAME}--suspect-shots.txt)
