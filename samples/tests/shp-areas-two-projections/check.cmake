# Check that both shapefile exports in OUTPUT_DIR contain one area.
foreach(DIR plan extended)
    set(SHX ${OUTPUT_DIR}/${DIR}/areas2d.shx)
    if (NOT EXISTS ${SHX})
        message(FATAL_ERROR "${DIR}/areas2d.shx not written")
    endif()
    # .shx = 100 byte header + 8 bytes per record
    file(SIZE ${SHX} SHX_SIZE)
    if (NOT SHX_SIZE EQUAL 108)
        message(FATAL_ERROR "${DIR}/areas2d.shx: expected 1 area, file size ${SHX_SIZE}")
    endif()
endforeach()
