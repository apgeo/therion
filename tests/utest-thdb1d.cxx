#include "thdb1d.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <cmath>

TEST_CASE("thdb1d_misclosure")
{
    SECTION("ratio of the misclosure to the expected one")
    {
        const thdb1d_misclosure m(0.3, -0.4, -1.2, 0.03, 0.01, 0.12);
        CHECK(std::fabs(m.E - 1.3 / 0.4) < 1e-9);
        CHECK(std::fabs(m.H - 0.5 / 0.2) < 1e-9);
        CHECK(std::fabs(m.V - 1.2 / std::sqrt(0.12)) < 1e-9);
    }
    SECTION("no misclosure where none is expected")
    {
        const thdb1d_misclosure m(1e-15, 0.0, 0.1, 0.0, 0.0, 0.01);
        CHECK(m.H == 0.0);
        CHECK(std::fabs(m.E - 1.0) < 1e-9);
        CHECK(std::fabs(m.V - 1.0) < 1e-9);
    }
}
