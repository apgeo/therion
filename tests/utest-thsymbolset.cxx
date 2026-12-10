#include "thsymbolset.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <string>

TEST_CASE("thsymbolset_get_id")
{
    REQUIRE(thsymbolset_get_id("line", "wall:sand") == SYML_WALL_SAND);
    REQUIRE(thsymbolset_get_id("line", "wall") == SYMX_LINE_WALL);
    REQUIRE(thsymbolset_get_id("line", "unknown:sand") == -1);
}

TEST_CASE("thsymbolset_get_id: long symbol type")
{
    for (const size_t n : std::initializer_list<size_t>{126, 127, 128, 300, 5000}) {
        const std::string type(n, 'a');
        REQUIRE(thsymbolset_get_id("point", (type + ":x").c_str()) == -1);
        REQUIRE(thsymbolset_get_id("line", (type + ":sand").c_str()) == -1);
        REQUIRE(thsymbolset_get_id("point", type.c_str()) == -1);
    }
    const std::string subtype(300, 'a');
    REQUIRE(thsymbolset_get_id("line", ("wall:" + subtype).c_str()) == -1);
}
