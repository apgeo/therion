get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

# no scraps: the map is built from the centreline, which this format does not export
therion_add_sample_with_ref(${SAMPLE_NAME} thconfig
    OUTPUT centreline-only.geojson
)
