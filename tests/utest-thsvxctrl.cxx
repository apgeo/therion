#include "thsvxctrl.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

TEST_CASE("thsvx_flags_changed")
{
    SECTION("flags Survex writes break the block")
    {
        REQUIRE(thsvx_flags_changed(TT_LEGFLAG_NONE, TT_LEGFLAG_SURFACE));
        REQUIRE(thsvx_flags_changed(TT_LEGFLAG_NONE, TT_LEGFLAG_DUPLICATE));
        REQUIRE(thsvx_flags_changed(TT_LEGFLAG_NONE, TT_LEGFLAG_SPLAY));
    }
    SECTION("flags Survex knows nothing about do not")
    {
        REQUIRE_FALSE(thsvx_flags_changed(TT_LEGFLAG_NONE, TT_LEGFLAG_APPROXIMATE));
        REQUIRE_FALSE(thsvx_flags_changed(TT_LEGFLAG_NONE, TT_LEGFLAG_ARTIFICIAL));
        REQUIRE_FALSE(thsvx_flags_changed(TT_LEGFLAG_APPROXIMATE, TT_LEGFLAG_ARTIFICIAL));
    }
    SECTION("a known flag still counts when an unknown one changes with it")
    {
        REQUIRE(thsvx_flags_changed(TT_LEGFLAG_APPROXIMATE,
                                    TT_LEGFLAG_APPROXIMATE | TT_LEGFLAG_SURFACE));
        REQUIRE_FALSE(thsvx_flags_changed(TT_LEGFLAG_SURFACE,
                                          TT_LEGFLAG_SURFACE | TT_LEGFLAG_APPROXIMATE));
        REQUIRE_FALSE(thsvx_flags_changed(TT_LEGFLAG_SURFACE,
                                          TT_LEGFLAG_SURFACE | TT_LEGFLAG_ARTIFICIAL));
    }
}

TEST_CASE("station names in Survex files")
{
    SECTION("names allowed in Survex files")
    {
        for (const char * name : {"1", "001", "A1", "a_1", "x-1", "3'", "4+", "A/3", "-5"})
            CHECK(thsvx_is_station_name(name));
    }
    SECTION("names with a different meaning in Survex files")
    {
        for (const char * name : {"", "2.b", "a,1", "a*1", "a 1", "a;1", "\xc3\xa1", "a~1"})
            CHECK_FALSE(thsvx_is_station_name(name));
    }
    SECTION("replacement names")
    {
        CHECK(thsvx_replacement_name("2.b", 17) == "2_b~17");
        CHECK(thsvx_replacement_name("a*,1", 3) == "a__1~3");
        CHECK(thsvx_replacement_name("", 5) == "~5");
    }
}
