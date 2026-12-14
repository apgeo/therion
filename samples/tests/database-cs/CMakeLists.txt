get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

therion_add_sample_with_ref(${SAMPLE_NAME} thconfig
    DEPENDS_SRC data.th
    OUTPUT long-lat.sql lat-long.sql s-merc.sql long-lat.csv
)

# A coordinate system defined in therion.ini that cannot hold the stations.
therion_copy_files(farside/thconfig farside/therion.ini)

add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/farside/farside.sql
    DEPENDS therion ${CMAKE_CURRENT_BINARY_DIR}/data.th farside/thconfig farside/therion.ini
    COMMAND ${CMAKE_COMMAND} -E env "THERION=${CMAKE_CURRENT_BINARY_DIR}/farside"
            ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:therion>
            --reproducible-output thconfig
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/farside
)

add_custom_target(_samples-verify-ref-${SAMPLE_NAME}--farside.sql
    DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/farside/farside.sql
    COMMAND diff -ub farside/farside.sql ${CMAKE_CURRENT_SOURCE_DIR}/farside/farside.sql.ref
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
)

add_dependencies(samples-verify-ref
    _samples-verify-ref-${SAMPLE_NAME}--farside.sql)
