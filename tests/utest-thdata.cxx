#include "thdata.h"
#include "thinfnan.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

namespace
{
thdataleg & add_leg(thdata & data, unsigned long from, unsigned long to)
{
  data.leg_list.emplace_back();
  thdataleg & leg = data.leg_list.back();
  leg.is_valid = true;
  leg.from.id = from;
  leg.to.id = to;
  return leg;
}
}

TEST_CASE("Completed passage dimensions are not marked as given")
{
  constexpr unsigned all = TT_LEGDIM_LEFT | TT_LEGDIM_RIGHT | TT_LEGDIM_UP | TT_LEGDIM_DOWN;
  thdata data;

  auto & leg1 = add_leg(data, 1, 2);
  leg1.to_left = 1.0;
  leg1.to_right = 2.0;
  leg1.to_up = 3.0;
  leg1.to_down = 4.0;

  auto & leg2 = add_leg(data, 2, 3);
  leg2.to_up = 0.0;

  auto & leg3 = add_leg(data, 4, 5);

  auto & leg4 = add_leg(data, 6, 7);
  thstdims dims;
  dims.station.id = 7;
  dims.left = 5.0;
  data.dims_list.push_back(dims);

  data.complete_dimensions();

  CHECK(leg1.from_dims_given == TT_LEGDIM_NONE);
  CHECK(leg1.from_left == 1.0);
  CHECK(leg1.to_dims_given == all);

  // the dimensions of station 2 were given for the previous shot
  CHECK(leg2.from_dims_given == TT_LEGDIM_NONE);
  CHECK(leg2.from_left == 1.0);
  CHECK(leg2.to_dims_given == TT_LEGDIM_UP);
  CHECK(leg2.to_up == 0.0);
  CHECK(leg2.to_right == 2.0);

  CHECK(leg3.from_dims_given == TT_LEGDIM_NONE);
  CHECK(leg3.to_dims_given == TT_LEGDIM_NONE);
  CHECK(thisnan(leg3.to_up));

  CHECK(leg4.from_dims_given == TT_LEGDIM_NONE);
  CHECK(leg4.to_dims_given == TT_LEGDIM_LEFT);
  CHECK(leg4.to_down == 5.0);
}
