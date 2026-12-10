get_filename_component(SAMPLE_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)

therion_add_sample(${SAMPLE_NAME} thconfig
    DEPENDS_SRC surface.png
    OUTPUT surface.lox
)
