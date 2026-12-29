#include "thexpmodel.h"
#include "thdataleg.h"
#include "thdb1d.h"
#include "img.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

TEST_CASE("Survex export preserves leg styles")
{
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_NORMAL) == img_STYLE_NORMAL);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_DIVING) == img_STYLE_DIVING);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_CARTESIAN) == img_STYLE_CARTESIAN);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_CYLPOLAR) == img_STYLE_CYLPOLAR);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_NOSURVEY) == img_STYLE_NOSURVEY);

  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_DIMS) == img_STYLE_NORMAL);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_UNKNOWN) == img_STYLE_NORMAL);
}

namespace
{
/// Shot between two stations, going north unless given otherwise.
thdataleg make_leg(unsigned long from, unsigned long to, const thexpmodel_dims & from_dims,
  const thexpmodel_dims & to_dims, double dy = 10.0, double dz = 0.0)
{
  thdataleg leg;
  leg.from.id = from;
  leg.to.id = to;
  leg.from_left = from_dims.left;
  leg.from_right = from_dims.right;
  leg.from_up = from_dims.up;
  leg.from_down = from_dims.down;
  leg.to_left = to_dims.left;
  leg.to_right = to_dims.right;
  leg.to_up = to_dims.up;
  leg.to_down = to_dims.down;
  leg.total_dx = 0.0;
  leg.total_dy = dy;
  leg.total_dz = dz;
  return leg;
}

thdb1dl make_shot(thdataleg & leg, bool reverse)
{
  thdb1dl shot(&leg, nullptr, nullptr);
  shot.reverse = reverse;
  return shot;
}
}

TEST_CASE("Passage dimensions follow the direction in which a shot is exported")
{
  const thexpmodel_dims from{1, 2, 3, 4}, to{5, 6, 7, 8};

  auto leg = make_leg(1, 2, from, to);
  CHECK(thexpmodel::get_leg_dims(make_shot(leg, false), false) == from);
  CHECK(thexpmodel::get_leg_dims(make_shot(leg, false), true) == to);
  CHECK(thexpmodel::get_leg_dims(make_shot(leg, true), false) == thexpmodel_dims{6, 5, 7, 8});
  CHECK(thexpmodel::get_leg_dims(make_shot(leg, true), true) == thexpmodel_dims{2, 1, 3, 4});

  auto pitch = make_leg(1, 2, from, to, 0.0, -10.0);
  CHECK(thexpmodel::get_leg_dims(make_shot(pitch, true), false) == to);
  CHECK(thexpmodel::get_leg_dims(make_shot(pitch, true), true) == from);
}

TEST_CASE("Passage tubes continue over connected shots")
{
  const thexpmodel_dims d1{1, 2, 3, 4}, d2{2, 3, 4, 5}, d3{3, 4, 5, 6}, d2_back{3, 2, 4, 5};
  std::vector<thexpmodel_xsect> xsects;

  auto leg1 = make_leg(1, 2, d1, d2);
  const auto shot1 = make_shot(leg1, false);
  thexpmodel::add_leg_xsects(xsects, shot1, 1, 2);
  REQUIRE(xsects.size() == 2);
  CHECK(xsects[0].starts_tube);
  CHECK(xsects[0].station_id == 1);
  CHECK(xsects[0].dims == d1);
  CHECK_FALSE(xsects[1].starts_tube);
  CHECK(xsects[1].station_id == 2);
  CHECK(xsects[1].dims == d2);

  SECTION("shot measured backwards from an equated station")
  {
    auto leg2 = make_leg(4, 3, d3, d2_back);
    const auto shot2 = make_shot(leg2, true);
    thexpmodel::add_leg_xsects(xsects, shot2, 2, 4);
    REQUIRE(xsects.size() == 3);
    CHECK_FALSE(xsects[2].starts_tube);
    CHECK(xsects[2].station_id == 4);
    CHECK(xsects[2].dims == thexpmodel_dims{4, 3, 5, 6});
  }

  SECTION("other dimensions at the same station")
  {
    auto leg2 = make_leg(2, 3, d1, d3);
    const auto shot2 = make_shot(leg2, false);
    thexpmodel::add_leg_xsects(xsects, shot2, 2, 3);
    REQUIRE(xsects.size() == 4);
    CHECK(xsects[2].starts_tube);
    CHECK(xsects[2].station_id == 2);
    CHECK(xsects[2].dims == d1);
    CHECK_FALSE(xsects[3].starts_tube);
  }

  SECTION("shot from another station")
  {
    auto leg2 = make_leg(1, 3, d2, d3);
    const auto shot2 = make_shot(leg2, false);
    thexpmodel::add_leg_xsects(xsects, shot2, 1, 3);
    REQUIRE(xsects.size() == 4);
    CHECK(xsects[2].starts_tube);
    CHECK(xsects[2].station_id == 1);
  }
}
