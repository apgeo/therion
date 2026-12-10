#include "thdata.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <string>
#include <vector>

namespace {

void set_style(thdata & d, std::vector<std::string> words)
{
    std::vector<char *> args;
    for (auto & w : words)
        args.push_back(w.data());
    d.set_data_data(static_cast<int>(args.size()), args.data());
}

}

TEST_CASE("thdata: cartesian data need all three components")
{
    thdata d;
    REQUIRE_NOTHROW(set_style(d, {"cartesian", "from", "to", "easting", "northing", "altitude"}));
    REQUIRE_NOTHROW(set_style(d, {"cartesian", "from", "to", "dx", "dy", "dz"}));
    REQUIRE_THROWS(set_style(d, {"cartesian", "from", "to", "easting", "northing"}));
    REQUIRE_THROWS(set_style(d, {"cartesian", "from", "to", "northing", "altitude"}));
    REQUIRE_THROWS(set_style(d, {"cartesian", "from", "to", "altitude"}));
}
