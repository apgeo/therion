#include "thcheck.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <set>
#include <string>
#include <string_view>

TEST_CASE("thcheck_names")
{
    // cave with the surveys upper, lower and lower.deep
    const std::set<std::string_view> surveys = {"", "cave", "upper.cave", "lower.cave", "deep.lower.cave"};
    const auto exists = [&](std::string_view name) { return surveys.contains(name); };
    thcheck_names names;

    SECTION("nothing lost")
    {
        REQUIRE_FALSE(names.contains("", THCHECK_ANY));
        REQUIRE_FALSE(names.may_be_lost("upper.cave", THCHECK_ANY, exists));
        REQUIRE_FALSE(names.may_be_lost("nosuch.cave", THCHECK_ANY, exists));
        REQUIRE_FALSE(names.may_be_lost("nosuch", THCHECK_ANY, exists));
    }

    SECTION("names lost in one survey")
    {
        names.add("lower.cave", THCHECK_ANY);
        REQUIRE(names.contains("lower.cave", THCHECK_STATION));
        REQUIRE(names.may_be_lost("lower.cave", THCHECK_STATION, exists));
        // a survey is missing there
        REQUIRE(names.may_be_lost("nosuch.lower.cave", THCHECK_STATION, exists));
        REQUIRE(names.may_be_lost("x.nosuch.lower.cave", THCHECK_STATION, exists));
        // other surveys are complete, also those inside
        REQUIRE_FALSE(names.may_be_lost("deep.lower.cave", THCHECK_ANY, exists));
        REQUIRE_FALSE(names.may_be_lost("nosuch.deep.lower.cave", THCHECK_ANY, exists));
        REQUIRE_FALSE(names.may_be_lost("cave", THCHECK_ANY, exists));
        REQUIRE_FALSE(names.may_be_lost("upper.cave", THCHECK_ANY, exists));
        REQUIRE_FALSE(names.may_be_lost("lower", THCHECK_ANY, exists));
    }

    SECTION("names of some kinds lost")
    {
        // an error in a centreline does not explain a missing scrap
        names.add("cave", THCHECK_STATION);
        REQUIRE(names.may_be_lost("cave", THCHECK_STATION, exists));
        REQUIRE_FALSE(names.may_be_lost("cave", THCHECK_SCRAP | THCHECK_ITEM, exists));
        // a missing survey is not explained by a missing station
        REQUIRE_FALSE(names.may_be_lost("nosuch.cave", THCHECK_STATION, exists));
        names.add("cave", THCHECK_SURVEY);
        REQUIRE(names.may_be_lost("cave", THCHECK_STATION, exists));
        REQUIRE(names.may_be_lost("nosuch.cave", THCHECK_STATION, exists));
        REQUIRE(names.may_be_lost("nosuch.cave", THCHECK_SCRAP, exists));
        REQUIRE_FALSE(names.may_be_lost("cave", THCHECK_SCRAP, exists));
    }

    SECTION("names lost at the top level")
    {
        names.add("", THCHECK_ANY);
        REQUIRE(names.may_be_lost("", THCHECK_MAP, exists));
        REQUIRE(names.may_be_lost("nosuch", THCHECK_MAP, exists));
        REQUIRE(names.may_be_lost("x.nosuch", THCHECK_MAP, exists));
        REQUIRE_FALSE(names.may_be_lost("cave", THCHECK_MAP, exists));
        REQUIRE_FALSE(names.may_be_lost("nosuch.cave", THCHECK_MAP, exists));
    }

    SECTION("names lost anywhere")
    {
        names.add_all(THCHECK_ITEM | THCHECK_SURVEY);
        REQUIRE(names.contains("upper.cave", THCHECK_ITEM));
        REQUIRE_FALSE(names.contains("upper.cave", THCHECK_STATION));
        REQUIRE(names.may_be_lost("deep.lower.cave", THCHECK_ITEM, exists));
        REQUIRE(names.may_be_lost("nosuch.cave", THCHECK_ITEM, exists));
    }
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
