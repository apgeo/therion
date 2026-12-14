#include "thexpgeojson.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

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
