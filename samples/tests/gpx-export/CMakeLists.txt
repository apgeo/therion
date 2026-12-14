get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

therion_add_sample_with_ref(${SAMPLE_NAME} thconfig
    DEPENDS_SRC data.th
    OUTPUT model.gpx model-cave.gpx caves.gpx continuations.gpx
)

therion_add_sample_with_ref(${SAMPLE_NAME}-select thconfig.select
    DEPENDS_SRC data.th
    OUTPUT select.gpx
)
