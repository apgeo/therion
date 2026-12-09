#include "thtrans.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <cmath>

// Scrap with station 1 drawn at (0, 0) and placed at (100, 200), and an extra
// point drawn 1 m from it with -dist 2: the point must end up 2 m from the station.
TEST_CASE("thmorph2trans: extra point of a scrap with one station", "[thtrans]")
{
    thmorph2trans m;
    m.insert_point(thvec2(0, 0), thvec2(100, 200), 1);
    m.insert_zoom_point(thvec2(0, 1), 2.0, 1);
    m.init();
    thvec2 p = m.forward(thvec2(0, 1));
    CHECK(std::fabs(p.m_x - 100.0) < 1e-9);
    CHECK(std::fabs(p.m_y - 202.0) < 1e-9);
    // other points scale the same way around the station
    p = m.forward(thvec2(-0.5, 0));
    CHECK(std::fabs(p.m_x - 99.0) < 1e-9);
    CHECK(std::fabs(p.m_y - 200.0) < 1e-9);
    // the station itself does not move
    p = m.forward(thvec2(0, 0));
    CHECK(std::fabs(p.m_x - 100.0) < 1e-9);
    CHECK(std::fabs(p.m_y - 200.0) < 1e-9);
}

// The same extra point with a second station: the point is 2 m from station 1.
TEST_CASE("thmorph2trans: extra point of a scrap with two stations", "[thtrans]")
{
    thmorph2trans m;
    m.insert_point(thvec2(0, 0), thvec2(100, 200), 1);
    m.insert_point(thvec2(10, 0), thvec2(110, 200), 2);
    m.insert_zoom_point(thvec2(0, 1), 2.0, 1);
    m.init();
    thvec2 p = m.forward(thvec2(0, 1));
    CHECK(std::fabs(p.m_x - 100.0) < 1e-9);
    CHECK(std::fabs(p.m_y - 202.0) < 1e-9);
}
