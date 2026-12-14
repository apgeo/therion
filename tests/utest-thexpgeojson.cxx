#include "thexpgeojson.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

using namespace std::string_literals;

TEST_CASE("thgeojson_string")
{
    REQUIRE(thgeojson_string("") == "\"\"");
    REQUIRE(thgeojson_string("Hall 1") == "\"Hall 1\"");
    REQUIRE(thgeojson_string("say \"hi\"") == "\"say \\\"hi\\\"\"");
    REQUIRE(thgeojson_string("a\\b") == "\"a\\\\b\"");
    REQUIRE(thgeojson_string("a/b") == "\"a/b\"");
    REQUIRE(thgeojson_string("1\n2\r3\t4\b5\f6") == "\"1\\n2\\r3\\t4\\b5\\f6\"");
    REQUIRE(thgeojson_string("\x01\x1f\x7f"s) == "\"\\u0001\\u001f\x7f\"");
    REQUIRE(thgeojson_string("a\0b"s) == "\"a\\u0000b\"");
    // valid UTF-8 is copied unchanged
    REQUIRE(thgeojson_string("\xC5\xA0\x70\x61\x72\x6F\x76\xC3\xA1") == "\"\xC5\xA0\x70\x61\x72\x6F\x76\xC3\xA1\"");
    REQUIRE(thgeojson_string("\xE2\x80\xA8\xEF\xBF\xBF") == "\"\xE2\x80\xA8\xEF\xBF\xBF\"");
    REQUIRE(thgeojson_string("\xF0\x9F\xA6\x87") == "\"\xF0\x9F\xA6\x87\"");
    // invalid bytes are replaced by U+FFFD
    REQUIRE(thgeojson_string("a\xE9z") == "\"a\xEF\xBF\xBDz\"");
    REQUIRE(thgeojson_string("\xC3") == "\"\xEF\xBF\xBD\"");
    REQUIRE(thgeojson_string("\xC0\xAF") == "\"\xEF\xBF\xBD\xEF\xBF\xBD\"");
    REQUIRE(thgeojson_string("\xED\xA0\x80") == "\"\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\"");
    REQUIRE(thgeojson_string("\xF4\x90\x80\x80") == "\"\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\"");
    REQUIRE(thgeojson_string("\xE2\x80" "a") == "\"\xEF\xBF\xBD\xEF\xBF\xBD" "a\"");
}

TEST_CASE("thgeojson_number")
{
    REQUIRE(thgeojson_number(0.0, 2) == "0.00");
    REQUIRE(thgeojson_number(1234.5678, 2) == "1234.57");
    REQUIRE(thgeojson_number(-0.001, 2) == "0.00");
    REQUIRE(thgeojson_number(-0.0, 8) == "0.00000000");
    REQUIRE(thgeojson_number(-12.3456789012, 8) == "-12.34567890");
    REQUIRE(thgeojson_number(17.5, 0) == "18");
    REQUIRE(thgeojson_number(std::numeric_limits<double>::quiet_NaN(), 8) == "null");
    REQUIRE(thgeojson_number(std::numeric_limits<double>::infinity(), 8) == "null");
}

TEST_CASE("thgeojson_writer")
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    FILE * f = std::tmpfile();
    REQUIRE(f != nullptr);
    thgeojson_writer gj(f, true);
    gj.start("cave");
    gj.point({13.5, 45.25, 1000.0});
    gj.property_str("name", "1");
    gj.property_str("comment", "");
    gj.property_bool("entrance", true);
    gj.write_feature();
    // features with a position that is not finite are not written
    gj.point({nan, 45.25, 1000.0});
    gj.property_str("name", "2");
    gj.write_feature();
    gj.line_string({{13.5, 45.25, 1000.0}, {13.5, 45.25, inf}});
    gj.write_feature();
    // nor are features without geometry
    gj.property_str("name", "3");
    gj.write_feature();
    gj.finish();
    REQUIRE(gj.skipped_count() == 2);

    REQUIRE(std::fseek(f, 0, SEEK_SET) == 0);
    std::string text(4096, '\0');
    text.resize(std::fread(text.data(), 1, text.size(), f));
    std::fclose(f);
    REQUIRE(text ==
        "{\n\"type\": \"FeatureCollection\",\n\"name\": \"cave\",\n\"features\": [\n"
        "{\"type\": \"Feature\", \"properties\": {\"name\": \"1\", \"comment\": null, \"entrance\": true}, "
        "\"geometry\": {\"type\": \"Point\", \"coordinates\": [13.50000000, 45.25000000, 1000.00]}}\n"
        "]\n}\n");
}

namespace {
thgeojson_coords square(double x0, double y0, double size, bool ccw)
{
    thgeojson_coords r = {{x0, y0, 0}, {x0 + size, y0, 0}, {x0 + size, y0 + size, 0}, {x0, y0 + size, 0}};
    if (!ccw)
        r = {r[0], r[3], r[2], r[1]};
    return r;
}
}

TEST_CASE("thgeojson_ring")
{
    REQUIRE(thgeojson_ring_area(square(0, 0, 2, true)) == 8.0);
    REQUIRE(thgeojson_ring_area(square(0, 0, 2, false)) == -8.0);
    REQUIRE(thgeojson_ring_contains(square(0, 0, 2, true), {1, 1, 0}));
    REQUIRE(thgeojson_ring_contains(square(0, 0, 2, false), {1, 1, 0}));
    REQUIRE_FALSE(thgeojson_ring_contains(square(0, 0, 2, true), {3, 1, 0}));
    REQUIRE_FALSE(thgeojson_ring_contains(square(0, 0, 2, true), {1, -1, 0}));
}

TEST_CASE("thgeojson_make_polygons")
{
    // outer ring made counter-clockwise, inner clockwise, both closed
    auto p = thgeojson_make_polygons({{true, square(0, 0, 10, false)}, {false, square(2, 2, 2, true)}});
    REQUIRE(p.size() == 1);
    REQUIRE(p[0].size() == 2);
    REQUIRE(p[0][0].size() == 5);
    REQUIRE(p[0][1].size() == 5);
    REQUIRE(thgeojson_ring_area(p[0][0]) > 0.0);
    REQUIRE(thgeojson_ring_area(p[0][1]) < 0.0);
    REQUIRE(p[0][0].front().lon == p[0][0].back().lon);
    REQUIRE(p[0][0].front().lat == p[0][0].back().lat);
    REQUIRE(p[0][1].front().lon == p[0][1].back().lon);
    REQUIRE(p[0][1].front().lat == p[0][1].back().lat);

    // already closed rings with repeated positions are not closed twice
    thgeojson_coords closed = square(0, 0, 1, true);
    closed.insert(closed.begin() + 1, closed[1]);
    closed.push_back(closed.front());
    p = thgeojson_make_polygons({{true, closed}});
    REQUIRE(p.size() == 1);
    REQUIRE(p[0][0].size() == 5);

    // hole goes to the outer ring that contains it, not the last one before it
    p = thgeojson_make_polygons({{true, square(0, 0, 10, true)}, {true, square(20, 0, 10, true)},
        {false, square(2, 2, 2, false)}, {false, square(22, 2, 2, false)}});
    REQUIRE(p.size() == 2);
    REQUIRE(p[0].size() == 2);
    REQUIRE(p[1].size() == 2);
    REQUIRE(p[0][1][0].lon == 2.0);
    REQUIRE(p[1][1][0].lon == 22.0);

    // hole outside every outer ring stays with the last outer ring before it
    p = thgeojson_make_polygons({{true, square(0, 0, 1, true)}, {false, square(5, 5, 1, true)}});
    REQUIRE(p.size() == 1);
    REQUIRE(p[0].size() == 2);

    // a hole inside an outer ring that lies in a hole of another outer ring
    // goes to the innermost one
    p = thgeojson_make_polygons({{true, square(0, 0, 10, true)}, {false, square(1, 1, 8, true)},
        {true, square(2, 2, 6, true)}, {false, square(3, 3, 1, true)}});
    REQUIRE(p.size() == 2);
    REQUIRE(p[0].size() == 2);
    REQUIRE(p[0][1][0].lon == 1.0);
    REQUIRE(p[1].size() == 2);
    REQUIRE(p[1][1][0].lon == 3.0);

    // degenerate rings and holes without any outer ring are left out
    p = thgeojson_make_polygons({{false, square(0, 0, 1, true)}, {true, {{0, 0, 0}, {1, 1, 0}, {0, 0, 0}}},
        {true, {{0, 0, 0}, {1, 1, 0}, {2, 2, 0}}}});
    REQUIRE(p.empty());
}

TEST_CASE("thgeojson_small_rings")
{
    // 3 cm squares at real coordinates keep their area and orientation
    // (about 3e-7 degrees of latitude, less of longitude)
    const double dlat = 0.03 / 111320.0;
    struct place { double lon, lat; };
    for (const place & pl : {place{13.7, 45.1}, place{-178.8, 64.9}, place{-155.4, 19.9}}) {
        const double dlon = dlat / std::cos(pl.lat / 180.0 * 3.14159265358979);
        for (int k = 0; k < 100; k++) {
            const double x = pl.lon + k * 7.3e-6, y = pl.lat + k * 3.1e-6;
            thgeojson_coords ccw = {{x, y, 0}, {x + dlon, y, 0}, {x + dlon, y + dlat, 0}, {x, y + dlat, 0}};
            thgeojson_coords cw = {ccw[0], ccw[3], ccw[2], ccw[1]};
            REQUIRE(thgeojson_ring_area(ccw) > 0.0);
            REQUIRE(thgeojson_ring_area(cw) < 0.0);
            thgeojson_coords outer = {{x - dlon, y - dlat, 0}, {x + 2 * dlon, y - dlat, 0},
                {x + 2 * dlon, y + 2 * dlat, 0}, {x - dlon, y + 2 * dlat, 0}};
            auto p = thgeojson_make_polygons({{true, outer}, {false, ccw}});
            REQUIRE(p.size() == 1);
            REQUIRE(p[0].size() == 2);
            REQUIRE(thgeojson_ring_area(p[0][0]) > 0.0);
            REQUIRE(thgeojson_ring_area(p[0][1]) < 0.0);
        }
    }
}
