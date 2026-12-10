#include "thdata.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <string>
#include <vector>

namespace {

std::vector<char *> make_args(std::vector<std::string> & words)
{
    std::vector<char *> args;
    for (auto & w : words)
        args.push_back(w.data());
    return args;
}

void units(thdata & d, std::vector<std::string> words)
{
    auto args = make_args(words);
    d.set_data_units(static_cast<int>(args.size()), args.data());
}

void sd(thdata & d, std::vector<std::string> words)
{
    auto args = make_args(words);
    d.set_data_sd(static_cast<int>(args.size()), args.data());
}

}

TEST_CASE("thdata: units factor applies only to its own units command")
{
    thdata d;

    units(d, {"length", "2", "metres"});
    CHECK(d.dlu_length.transform(10.0) == 20.0);

    units(d, {"length", "metres"});
    CHECK(d.dlu_length.transform(10.0) == 10.0);

    units(d, {"length", "2", "metres"});
    units(d, {"left", "right", "up", "down", "feet"});
    CHECK(d.dlu_left.transform(10.0) == 10.0 * 0.3048);
    CHECK(d.dlu_length.transform(10.0) == 20.0);

    units(d, {"compass", "2", "degrees"});
    CHECK(d.dlu_bearing.transform(10.0) == 20.0);
    units(d, {"clino", "degrees"});
    CHECK(d.dlu_gradient.transform(10.0) == 10.0);
    CHECK(d.dlu_bearing.transform(10.0) == 20.0);
}

TEST_CASE("thdata: sd is not scaled by a previous units factor")
{
    thdata d;

    units(d, {"length", "2", "metres"});
    sd(d, {"length", "0.5", "metres"});
    CHECK(d.dls_length == 0.5);

    units(d, {"compass", "2", "degrees"});
    sd(d, {"compass", "1", "degrees"});
    CHECK(d.dls_bearing == 1.0);
}
