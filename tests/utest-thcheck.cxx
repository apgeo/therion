#include "thcheck.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <string>
#include <string_view>

TEST_CASE("thcheck_names")
{
    thcheck_names names;
    REQUIRE_FALSE(names.contains("", THCHECK_ANY));

    names.add("lower.cave", THCHECK_STATION);
    REQUIRE(names.contains("lower.cave", THCHECK_STATION));
    REQUIRE(names.contains("lower.cave", THCHECK_ANY));
    REQUIRE_FALSE(names.contains("lower.cave", THCHECK_SURVEY | THCHECK_SCRAP));
    REQUIRE_FALSE(names.contains("upper.cave", THCHECK_ANY));

    names.add_all(THCHECK_ITEM | THCHECK_SURVEY);
    REQUIRE(names.contains("upper.cave", THCHECK_ITEM));
    REQUIRE_FALSE(names.contains("upper.cave", THCHECK_STATION));
}

TEST_CASE("thcheck_similar")
{
    static const thstok commands[] = {
        {"centerline", 1}, {"centreline", 1}, {"endsurvey", 2}, {"line", 3}, {"map", 4},
        {"scan", 5}, {"scrap", 6}, {"survey", 7}, {nullptr, 0},
    };
    const auto similar = [&](std::string_view word) {
        const char * s = thcheck_similar(word, commands);
        return std::string(s != nullptr ? s : "");
    };

    REQUIRE(similar("centrline") == "centerline");
    REQUIRE(similar("endsurvy") == "endsurvey");
    REQUIRE(similar("surve") == "survey");
    REQUIRE(similar("lnie") == "line");
    REQUIRE(similar("mapp") == "map");
    REQUIRE(similar("scrpa") == "scrap");
    // scan or scrap
    REQUIRE(similar("scap") == "");
    // not misspelled
    REQUIRE(similar("scrap") == "");
    REQUIRE(similar("point") == "");
    REQUIRE(similar("ma") == "");
    REQUIRE(similar("") == "");
    REQUIRE(similar(std::string(1000, 'x')) == "");

    REQUIRE(thcheck_is_keyword("export"));
    REQUIRE(thcheck_is_keyword("map"));
    REQUIRE(thcheck_is_keyword("reverse"));
    REQUIRE(thcheck_is_keyword("scraps"));
    REQUIRE(thcheck_is_keyword("surveys"));
    REQUIRE_FALSE(thcheck_is_keyword("exprt"));
    REQUIRE_FALSE(thcheck_is_keyword("centrline"));

    REQUIRE(thcheck_similar("endcentrline", "endcentreline"));
    REQUIRE_FALSE(thcheck_similar("endscrap", "endcentreline"));
    REQUIRE_FALSE(thcheck_similar("", "endmap"));
}
