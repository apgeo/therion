#include "thscrapfit.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
using Catch::Approx;
#else
#include <catch2/catch.hpp>
#endif

// Survey stations and their drawing, which is rotated by 90 degrees, shifted
// and four times smaller.
static std::vector<thscrapfit_station> drawing(const std::vector<thvec2> & surveyed)
{
    std::vector<thscrapfit_station> rv;
    for (const auto & s : surveyed)
        rv.push_back({thvec2(-s.m_y / 4.0 + 100.0, s.m_x / 4.0 - 30.0), s});
    return rv;
}

// Misfit is negative if there is no hint.
static thscrapfit_hint check(const std::vector<thscrapfit_station> & stations)
{
    return thscrapfit_check(stations).value_or(thscrapfit_hint{false, stations.size(), -1.0, -1.0});
}

static const std::vector<thvec2> passage = {{0.0, 0.0}, {12.0, 3.0}, {20.0, 11.0}, {31.0, 9.0}, {40.0, 20.0}};

TEST_CASE("the misplaced station is found", "[thscrapfit]")
{
    // four stations are the least number that can tell which one is wrong
    for (size_t n = 4; n <= passage.size(); n++) {
        for (size_t i = 0; i < n; i++) {
            auto stations = drawing({passage.data(), passage.data() + n});
            // 5 m in the survey
            stations[i].drawn += thvec2(0.75, 1.0);
            const auto hint = check(stations);
            CHECK_FALSE(hint.mirrored);
            CHECK(hint.index == i);
            CHECK(hint.misfit == Approx(5.0));
            CHECK(hint.others == Approx(0.0).margin(1e-6));
        }
    }
}

TEST_CASE("an inaccurate drawing has no hint", "[thscrapfit]")
{
    CHECK_FALSE(thscrapfit_check(drawing(passage)).has_value());

    // 1.2 m to different sides; the worst station of the first four has a
    // misfit several times larger than the others
    for (size_t n = 4; n <= passage.size(); n++) {
        auto stations = drawing({passage.data(), passage.data() + n});
        stations[0].drawn += thvec2(0.3, 0.0);
        stations[1].drawn += thvec2(0.0, -0.3);
        stations[2].drawn += thvec2(0.0, 0.3);
        CHECK_FALSE(thscrapfit_check(stations).has_value());
    }

    // small misfits are not worth a hint
    auto stations = drawing(passage);
    stations[2].drawn += thvec2(0.0, 0.2);
    CHECK_FALSE(thscrapfit_check(stations).has_value());
}

TEST_CASE("the misplaced station is found in an inaccurate drawing", "[thscrapfit]")
{
    for (size_t i = 0; i < passage.size(); i++) {
        auto stations = drawing(passage);
        // up to 0.2 m in the survey
        stations[0].drawn += thvec2(0.05, 0.0);
        stations[1].drawn += thvec2(0.0, -0.04);
        stations[3].drawn += thvec2(-0.03, 0.03);
        stations[4].drawn += thvec2(0.0, 0.05);
        stations[i].drawn += thvec2(-1.6, 1.2);
        const auto hint = check(stations);
        CHECK(hint.index == i);
        CHECK(hint.misfit > 7.0);
        CHECK(hint.others < 0.5);
    }
}

TEST_CASE("a mirrored drawing is found", "[thscrapfit]")
{
    for (size_t n = 4; n <= passage.size(); n++) {
        auto stations = drawing({passage.data(), passage.data() + n});
        for (auto & st : stations)
            st.drawn.m_x = -st.drawn.m_x;
        const auto hint = check(stations);
        CHECK(hint.mirrored);
        CHECK(hint.misfit > 1.0);
        CHECK(hint.others == Approx(0.0).margin(1e-6));
    }

    // Many stations in a drawing which is so bad that it fits a little better if
    // it is mirrored: the points of a long passage with side steps of 5 m, drawn
    // to random sides.
    std::vector<thscrapfit_station> bad;
    for (int i = 0; i < 100; i++) {
        const double x = 3.0 * i;
        const double y = (i % 2 == 0) ? 5.0 : -5.0;
        bad.push_back({thvec2(x, (i % 5 < 2) ? y : -y), thvec2(x, y)});
    }
    CHECK_FALSE(check(bad).mirrored);

    // a straight passage is the same if it is mirrored
    CHECK_FALSE(thscrapfit_check(drawing({{0.0, 0.0}, {10.0, 0.0}, {25.0, 0.0}, {30.0, 0.0}})).has_value());
}

TEST_CASE("the misplaced station can not be told", "[thscrapfit]")
{
    CHECK_FALSE(thscrapfit_check({}).has_value());
    auto stations = drawing({{0.0, 0.0}, {10.0, 0.0}, {10.0, 5.0}});
    stations[1].drawn += thvec2(5.0, 5.0);
    CHECK_FALSE(thscrapfit_check(stations).has_value());
    // all stations surveyed or drawn on the same place
    CHECK_FALSE(thscrapfit_check(drawing(std::vector<thvec2>(5, thvec2(3.0, 4.0)))).has_value());
    stations = drawing(passage);
    for (auto & st : stations)
        st.drawn = thvec2(7.0, 7.0);
    CHECK_FALSE(thscrapfit_check(stations).has_value());
}
