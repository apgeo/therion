#include "thdb2d.h"
#include "thmap.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <algorithm>
#include <vector>

TEST_CASE("thdb2d_compxm is a strict weak ordering", "[thdb2d]")
{
    thmap m_nan1, m_nan2, m_low, m_high;
    m_low.z = 10.0;
    m_high.z = 20.0;
    thdb2dxm nan1, nan2, low, high;
    nan1.map = &m_nan1;
    nan2.map = &m_nan2;
    low.map = &m_low;
    high.map = &m_high;

    // irreflexive, also for maps of unknown altitude
    REQUIRE_FALSE(thdb2d_compxm(&nan1, &nan1));
    REQUIRE_FALSE(thdb2d_compxm(&low, &low));
    // maps of unknown altitude are equivalent to each other
    REQUIRE_FALSE(thdb2d_compxm(&nan1, &nan2));
    REQUIRE_FALSE(thdb2d_compxm(&nan2, &nan1));
    // maps of unknown altitude come first
    REQUIRE(thdb2d_compxm(&nan1, &low));
    REQUIRE_FALSE(thdb2d_compxm(&low, &nan1));
    REQUIRE(thdb2d_compxm(&nan2, &high));
    REQUIRE_FALSE(thdb2d_compxm(&high, &nan2));
    // known altitudes in ascending order
    REQUIRE(thdb2d_compxm(&low, &high));
    REQUIRE_FALSE(thdb2d_compxm(&high, &low));
}

TEST_CASE("sorting many maps with unknown altitude", "[thdb2d]")
{
    // more than 16 elements, so std::sort does not fall back to insertion sort
    const size_t n = 40;
    std::vector<thmap> maps(n);
    std::vector<thdb2dxm> items(n);
    std::vector<thdb2dxm*> sel(n);
    for (size_t i = 0; i < n; i++) {
        if (i % 3 != 0)
            maps[i].z = double((i * 7) % 11);
        items[i].map = &maps[i];
        sel[i] = &items[i];
    }
    std::sort(sel.begin(), sel.end(), thdb2d_compxm);
    size_t nnan = 0;
    while ((nnan < n) && thisnan(sel[nnan]->map->z))
        nnan++;
    CHECK(nnan == (n + 2) / 3);
    for (size_t i = nnan; i < n; i++) {
        REQUIRE_FALSE(thisnan(sel[i]->map->z));
        if (i > nnan) {
            CHECK(sel[i - 1]->map->z <= sel[i]->map->z);
        }
    }
}
