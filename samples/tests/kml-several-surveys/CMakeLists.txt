get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

therion_add_sample_with_ref(${SAMPLE_NAME}-all thconfig
    DEPENDS_SRC data.th
    OUTPUT all.kml
)

therion_add_sample_with_ref(${SAMPLE_NAME}-beta thconfig.beta
    DEPENDS_SRC data.th
    OUTPUT beta.kml
)

therion_add_sample_with_ref(${SAMPLE_NAME}-upper thconfig.upper
    DEPENDS_SRC data.th
    OUTPUT upper.kml
)

therion_add_sample_with_ref(${SAMPLE_NAME}-two thconfig.two
    DEPENDS_SRC data.th
    OUTPUT two.kml
)

therion_add_sample_with_ref(${SAMPLE_NAME}-notes thconfig.notes
    DEPENDS_SRC data.th
    OUTPUT notes.kml
)

therion_add_sample_with_ref(${SAMPLE_NAME}-map thconfig.map
    DEPENDS_SRC data.th
    OUTPUT map.kml
)
