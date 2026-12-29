#include "thsuspect.h"

#include <cmath>
#include <numbers>

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
using Catch::Approx;
#else
#include <catch2/catch.hpp>
#endif

namespace {

constexpr double d2r = std::numbers::pi / 180.0;

// a shot given by its readings, typed in metres and degrees and read from `from' to `to'
thsuspect_shot shot(double length, double bearing, double gradient)
{
  thsuspect_shot s;
  s.polar = true;
  s.clino_share = 1.0;
  s.digits = true;
  s.length = length;
  s.bearing = bearing;
  s.gradient = gradient;
  s.dx = length * std::cos(gradient * d2r) * std::sin(bearing * d2r);
  s.dy = length * std::cos(gradient * d2r) * std::cos(bearing * d2r);
  s.dz = length * std::sin(gradient * d2r);
  return s;
}

// the shot that closes a traverse exactly (its readings are not round numbers)
thsuspect_shot closing(const std::vector<thsuspect_shot> & traverse, const std::vector<bool> & reverse)
{
  double x = 0.0, y = 0.0, z = 0.0;
  for (size_t i = 0; i < traverse.size(); i++) {
    const double sg = reverse[i] ? -1.0 : 1.0;
    x += sg * traverse[i].dx;
    y += sg * traverse[i].dy;
    z += sg * traverse[i].dz;
  }
  thsuspect_shot s;
  s.polar = true;
  s.clino_share = 1.0;
  s.dx = -x;
  s.dy = -y;
  s.dz = -z;
  s.length = std::hypot(x, y, z);
  s.bearing = std::fmod(std::atan2(-x, -y) / d2r + 360.0, 360.0);
  s.gradient = std::atan2(-z, std::hypot(x, y)) / d2r;
  return s;
}

// a loop with the misclosure of its shots; 0.1 m and 1 degree standard deviations
thsuspect_loop loop(const std::vector<thsuspect_shot> & shots, const std::vector<thsuspect_loop_shot> & members)
{
  thsuspect_loop lp;
  lp.shots = members;
  for (const auto & m : members) {
    const thsuspect_shot & s = shots[m.shot];
    const double sg = m.reverse ? -1.0 : 1.0;
    lp.err_dx -= sg * s.dx;
    lp.err_dy -= sg * s.dy;
    lp.err_dz -= sg * s.dz;
    const double var = 0.01 + std::pow(std::hypot(s.dx, s.dy, s.dz) * d2r, 2.0);
    lp.var_x += var;
    lp.var_y += var;
    lp.var_z += var;
  }
  return lp;
}

// five shots round one loop; the last one closes it exactly
std::vector<thsuspect_shot> one_loop()
{
  std::vector<thsuspect_shot> shots = {shot(8.42, 67, 5), shot(9.15, 13, -9), shot(7.88, 294, 14), shot(9.6, 213, 3)};
  shots.push_back(closing(shots, {false, false, false, false}));
  return shots;
}

const std::vector<thsuspect_loop_shot> one_loop_members = {{0, false}, {1, false}, {2, false}, {3, false}, {4, false}};

// Every second shot read from its far end: a clino that reads too high then
// lifts one shot and lowers the next, and can not open the loop.
void read_in_turns(std::vector<thsuspect_shot> & shots)
{
  for (size_t i = 1; i < shots.size(); i += 2)
    shots[i].clino_share = -1.0;
}

double total_length(const std::vector<thsuspect_shot> & shots, const std::vector<thsuspect_loop_shot> & members)
{
  double sum = 0.0;
  for (const auto & m : members)
    sum += std::hypot(shots[m.shot].dx, shots[m.shot].dy, shots[m.shot].dz);
  return sum;
}

// Apply the hint to its shot and work the loop out again: it has to have the
// error and the length the hint promised.
void check_applied(std::vector<thsuspect_shot> shots, const std::vector<thsuspect_loop_shot> & members, const thsuspect_hint & h)
{
  const double length_before = total_length(shots, members);
  shots[h.shot].dx += h.dx;
  shots[h.shot].dy += h.dy;
  shots[h.shot].dz += h.dz;
  const thsuspect_loop lp = loop(shots, members);
  REQUIRE(h.err_after.size() == 1);
  CHECK(std::hypot(lp.err_dx, lp.err_dy, lp.err_dz) == Approx(h.err_after[0]).margin(1e-9));
  CHECK(total_length(shots, members) - length_before == Approx(h.length_change).margin(1e-9));
}

} // namespace


TEST_CASE("thsuspect: digits of a reading")
{
  CHECK(thsuspect_decimals(12.0) == 0);
  CHECK(thsuspect_decimals(231.4) == 1);
  CHECK(thsuspect_decimals(-7.25) == 2);
  CHECK(thsuspect_decimals(12.345) == 3);
  CHECK(thsuspect_decimals(12.3456) == -1);
  CHECK(thsuspect_decimals(std::nan("")) == -1);

  CHECK(thsuspect_swapped_digits(231.0, 0, 0) == std::vector<double>{321.0, 213.0});
  CHECK(thsuspect_swapped_digits(45.0, 0, 3) == std::vector<double>{405.0, 54.0});
  CHECK(thsuspect_swapped_digits(-17.0, 0, 0) == std::vector<double>{-71.0});
  CHECK(thsuspect_swapped_digits(11.0, 0, 0).empty());
  const std::vector<double> len = thsuspect_swapped_digits(12.3, 1, 0);
  REQUIRE(len.size() == 2);
  CHECK(len[0] == Approx(21.3));
  CHECK(len[1] == Approx(13.2));
}


TEST_CASE("thsuspect: hint texts")
{
  thsuspect_hint h;
  h.kind = THSUSPECT_FROM_TO;
  CHECK(thsuspect_describe(h) == "from and to swapped");
  h.kind = THSUSPECT_BEARING_REVERSED;
  CHECK(thsuspect_describe(h) == "compass reversed");
  h.old_value = 231.0;
  h.new_value = 51.0;
  CHECK(thsuspect_describe(h) == "compass 231 -> 51 (reversed)");
  h.also = THSUSPECT_FROM_TO;
  CHECK(thsuspect_describe(h) == "compass 231 -> 51 (reversed) or from and to swapped");
  h.also = -1;
  h.kind = THSUSPECT_BEARING_DIGITS;
  h.new_value = 213.0;
  CHECK(thsuspect_describe(h) == "compass 231 -> 213 (digits swapped)");
  h.kind = THSUSPECT_GRADIENT_SIGN;
  h.old_value = -12.5;
  h.new_value = 12.5;
  CHECK(thsuspect_describe(h) == "clino -12.5 -> 12.5 (sign)");
  h.kind = THSUSPECT_LENGTH_DIV10;
  h.old_value = 53.0;
  h.new_value = 5.3;
  CHECK(thsuspect_describe(h) == "length 53 -> 5.3 (10 times shorter)");
  h.kind = THSUSPECT_LENGTH_MUL10;
  h.old_value = 1.23;
  h.new_value = 12.3;
  CHECK(thsuspect_describe(h) == "length 1.23 -> 12.3 (10 times longer)");
  h.kind = THSUSPECT_LENGTH_VALUE;
  h.old_value = 12.3;
  h.new_value = 8.1234;
  CHECK(thsuspect_describe(h) == "length 12.3 -> about 8.1");
  h.kind = THSUSPECT_GRADIENT_VALUE;
  h.old_value = 3.14159;
  h.new_value = -0.2;
  CHECK(thsuspect_describe(h) == "clino 3.1 -> about 0");
  h.kind = THSUSPECT_LENGTH_MUL10;
  h.old_value = 0.696;
  h.new_value = 6.96;
  CHECK(thsuspect_describe(h) == "length 0.696 -> 6.96 (10 times longer)");
  h.kind = THSUSPECT_LEFT_OUT;
  CHECK(thsuspect_describe(h) == "does not fit");
}


TEST_CASE("thsuspect: loops within their expected error give nothing")
{
  std::vector<thsuspect_shot> shots = one_loop();
  // ordinary reading errors
  shots[1] = shot(9.21, 14, -8);
  shots[2] = shot(7.83, 293, 15);
  const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
  CHECK(res.bad_loops == 0);
  CHECK(res.groups.empty());
  CHECK(thsuspect_find({}, {}).groups.empty());
}


TEST_CASE("thsuspect: one blunder in one loop")
{
  std::vector<thsuspect_shot> shots = one_loop();

  SECTION("compass reversed")
  {
    shots[1] = shot(9.15, 193, -9);
    const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
    REQUIRE(res.bad_loops == 1);
    REQUIRE(res.groups.size() == 1);
    const thsuspect_group & g = res.groups[0];
    CHECK(g.loops == std::vector<size_t>{0});
    CHECK(g.likely);
    REQUIRE_FALSE(g.hints.empty());
    CHECK(g.hints[0].shot == 1);
    CHECK(g.hints[0].kind == THSUSPECT_BEARING_REVERSED);
    CHECK(g.hints[0].new_value == Approx(13.0));
    REQUIRE(g.hints[0].err_after.size() == 1);
    CHECK(g.hints[0].err_after[0] == Approx(0.0).margin(1e-9));
    CHECK(g.hints[0].length_change == Approx(0.0).margin(1e-9));
    check_applied(shots, one_loop_members, g.hints[0]);
  }

  SECTION("compass digits swapped")
  {
    shots[3] = shot(9.6, 123, 3);
    const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
    REQUIRE(res.groups.size() == 1);
    CHECK(res.groups[0].likely);
    CHECK(res.groups[0].hints[0].shot == 3);
    CHECK(res.groups[0].hints[0].kind == THSUSPECT_BEARING_DIGITS);
    CHECK(thsuspect_describe(res.groups[0].hints[0]) == "compass 123 -> 213 (digits swapped)");
    check_applied(shots, one_loop_members, res.groups[0].hints[0]);
  }

  SECTION("readings that are not the typed numbers get no digit hint")
  {
    shots[3] = shot(9.6, 123, 3);
    shots[3].digits = false;
    const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
    REQUIRE(res.groups.size() == 1);
    CHECK_FALSE(res.groups[0].likely);
    CHECK(res.groups[0].hints[0].shot == 3);
    CHECK(res.groups[0].hints[0].kind == THSUSPECT_BEARING_VALUE);
    CHECK(res.groups[0].hints[0].new_value == Approx(213.0).margin(0.01));
  }

  SECTION("clino sign")
  {
    shots[2] = shot(7.88, 294, -14);
    // with every shot read the way the loop runs, a clino a few degrees off would do the same
    CHECK(thsuspect_find(shots, {loop(shots, one_loop_members)}).bad_loops == 0);
    read_in_turns(shots);
    const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
    REQUIRE(res.groups.size() == 1);
    CHECK(res.groups[0].hints[0].shot == 2);
    CHECK(res.groups[0].hints[0].kind == THSUSPECT_GRADIENT_SIGN);
    CHECK(thsuspect_describe(res.groups[0].hints[0]) == "clino -14 -> 14 (sign)");
  }

  SECTION("length ten times too long")
  {
    shots[0] = shot(84.2, 67, 5);
    const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
    REQUIRE(res.groups.size() == 1);
    CHECK(res.groups[0].likely);
    CHECK(res.groups[0].hints[0].shot == 0);
    CHECK(res.groups[0].hints[0].kind == THSUSPECT_LENGTH_DIV10);
    CHECK(thsuspect_describe(res.groups[0].hints[0]) == "length 84.2 -> 8.42 (10 times shorter)");
    // the loop gets shorter with the shot: its relative error is taken of the new length
    CHECK(res.groups[0].hints[0].length_change == Approx(8.42 - 84.2));
    check_applied(shots, one_loop_members, res.groups[0].hints[0]);
  }

  SECTION("a length with two digits swapped")
  {
    shots = {shot(8.42, 67, 5), shot(9.15, 13, -9), shot(7.88, 294, 14), shot(17.3, 213, 3)};
    shots.push_back(closing(shots, {false, false, false, false}));
    shots[3] = shot(71.3, 213, 3);
    const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
    REQUIRE(res.groups.size() == 1);
    CHECK(res.groups[0].hints[0].shot == 3);
    CHECK(thsuspect_describe(res.groups[0].hints[0]) == "length 71.3 -> 17.3 (digits swapped)");
    CHECK(res.groups[0].hints[0].length_change == Approx(-54.0));
    check_applied(shots, one_loop_members, res.groups[0].hints[0]);
  }

  SECTION("from and to swapped, also for a shot that is not length, compass and clino")
  {
    shots[2].dx = -shots[2].dx;
    shots[2].dy = -shots[2].dy;
    shots[2].dz = -shots[2].dz;
    shots[2].polar = false;
    const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
    REQUIRE(res.groups.size() == 1);
    CHECK(res.groups[0].hints[0].shot == 2);
    CHECK(res.groups[0].hints[0].kind == THSUSPECT_FROM_TO);
  }

  SECTION("a backsight reading: the clino hint is in the terms of the reading")
  {
    // read from `to' to `from': compass 114, clino -14 is the same shot as 294, 14
    read_in_turns(shots);
    shots[2].backwards = true;
    shots[2].clino_share = -1.0;
    shots[2].bearing = 114;
    shots[2].gradient = -41;
    thsuspect_shot wrong = shot(7.88, 294, 41);
    shots[2].dx = wrong.dx;
    shots[2].dy = wrong.dy;
    shots[2].dz = wrong.dz;
    const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
    REQUIRE(res.groups.size() == 1);
    CHECK(res.groups[0].hints[0].shot == 2);
    CHECK(thsuspect_describe(res.groups[0].hints[0]) == "clino -41 -> -14 (digits swapped)");
  }
}


TEST_CASE("thsuspect: a shot the loop closes without gets no reading named")
{
  // a sixth shot that does not belong there: tied to the wrong station
  std::vector<thsuspect_shot> shots = one_loop();
  shots.push_back(shot(6.0, 150, 4));
  std::vector<thsuspect_loop_shot> members = one_loop_members;
  members.push_back({5, false});
  const thsuspect_result res = thsuspect_find(shots, {loop(shots, members)});
  REQUIRE(res.groups.size() == 1);
  const thsuspect_group & g = res.groups[0];
  CHECK_FALSE(g.likely);
  CHECK(g.hints[0].shot == 5);
  CHECK(g.hints[0].kind == THSUSPECT_LEFT_OUT);
  CHECK(g.hints[0].length_change == Approx(-6.0));
  check_applied(shots, members, g.hints[0]);
  // a tenth of its length or any short length would close the loop nearly as well: not said
  for (const auto & h : g.hints)
    CHECK(((h.shot != 5) || (h.kind == THSUSPECT_LEFT_OUT)));
}


TEST_CASE("thsuspect: compass reversed and from/to swapped are one hint on a level shot")
{
  std::vector<thsuspect_shot> shots = {shot(8.42, 67, 5), shot(9.15, 13, 0), shot(7.88, 294, 14), shot(9.6, 213, 3)};
  shots.push_back(closing(shots, {false, false, false, false}));
  shots[1] = shot(9.15, 193, 0);
  const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
  REQUIRE(res.groups.size() == 1);
  const thsuspect_group & g = res.groups[0];
  REQUIRE_FALSE(g.hints.empty());
  CHECK(g.hints[0].shot == 1);
  CHECK(g.hints[0].kind == THSUSPECT_BEARING_REVERSED);
  CHECK(g.hints[0].also == THSUSPECT_FROM_TO);
  for (size_t i = 1; i < g.hints.size(); i++)
    CHECK(g.hints[i].shot != 1);
  CHECK(thsuspect_describe(g.hints[0]) == "compass 193 -> 13 (reversed) or from and to swapped");
}


TEST_CASE("thsuspect: clino sign and from/to swapped are one hint on a plumbed shot")
{
  std::vector<thsuspect_shot> shots = {shot(8.42, 67, 5), shot(9.15, 0, -90), shot(7.88, 294, 14), shot(9.6, 213, 3)};
  shots.push_back(closing(shots, {false, false, false, false}));
  shots[1] = shot(9.15, 0, 90);
  const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
  REQUIRE(res.groups.size() == 1);
  const thsuspect_group & g = res.groups[0];
  REQUIRE_FALSE(g.hints.empty());
  CHECK(g.hints[0].shot == 1);
  CHECK(g.hints[0].kind == THSUSPECT_GRADIENT_SIGN);
  CHECK(g.hints[0].also == THSUSPECT_FROM_TO);
  for (size_t i = 1; i < g.hints.size(); i++)
    CHECK(g.hints[i].shot != 1);
  CHECK(thsuspect_describe(g.hints[0]) == "clino 90 -> -90 (sign) or from and to swapped");
}


TEST_CASE("thsuspect: a constant instrument error is not a blunder")
{
  // 40 shots of 8 m round a circle; half of it is a centreline of its own, measured with a compass 6 degrees off
  std::vector<thsuspect_shot> shots;
  std::vector<thsuspect_loop_shot> members;
  for (size_t i = 0; i < 40; i++) {
    shots.push_back(shot(8.0, 9.0 * (double) i + (i < 20 ? 6.0 : 0.0), 0));
    shots.back().centreline = (i < 20) ? 1 : 0;
    members.push_back({i, false});
  }
  const thsuspect_loop lp = loop(shots, members);
  CHECK(std::hypot(lp.err_dx, lp.err_dy) > 10.0);
  const thsuspect_result res = thsuspect_find(shots, {lp});
  CHECK(res.bad_loops == 0);
  CHECK(res.groups.empty());
  // the standard deviations of the shots alone do not allow it
  thsuspect_params params;
  params.instrument = 0.0;
  CHECK(thsuspect_find(shots, {lp}, params).bad_loops == 1);
  // and neither does a loop measured in one centreline: one compass can not open it
  for (thsuspect_shot & s : shots)
    s.centreline = 0;
  CHECK(thsuspect_find(shots, {lp}).bad_loops == 1);
}


TEST_CASE("thsuspect: a clino that reads too high is not a blunder")
{
  // 40 level shots of 8 m round a circle in one centreline, every one read the way the loop runs
  // with a clino 3 degrees too high: the loop ends 17 m above its start
  std::vector<thsuspect_shot> shots;
  std::vector<thsuspect_loop_shot> members;
  for (size_t i = 0; i < 40; i++) {
    shots.push_back(shot(8.0, 9.0 * (double) i, 3));
    members.push_back({i, false});
  }
  thsuspect_loop lp = loop(shots, members);
  CHECK(std::fabs(lp.err_dz) > 16.0);
  CHECK(thsuspect_find(shots, {lp}).bad_loops == 0);
  thsuspect_params params;
  params.instrument = 0.0;
  CHECK(thsuspect_find(shots, {lp}, params).bad_loops == 1);

  SECTION("shots read in turns from either end: no clino can do that")
  {
    read_in_turns(shots);
    CHECK(thsuspect_find(shots, {lp}).bad_loops == 1);
  }

  SECTION("fore and back clino on every shot: half of it")
  {
    for (thsuspect_shot & s : shots)
      s.clino_share = 0.5;
    CHECK(thsuspect_find(shots, {lp}).bad_loops == 0);
    lp.err_dz *= 3.0;
    CHECK(thsuspect_find(shots, {lp}).bad_loops == 1);
  }

  SECTION("the loop in twenty centrelines read with the same clino: it adds up over them")
  {
    for (size_t i = 0; i < 40; i++)
      shots[i].centreline = i / 2;
    CHECK(thsuspect_find(shots, {lp}).bad_loops == 0);
  }

  SECTION("no clino read at all, as in diving data")
  {
    for (thsuspect_shot & s : shots)
      s.clino_share = 0.0;
    CHECK(thsuspect_find(shots, {lp}).bad_loops == 1);
  }
}


TEST_CASE("thsuspect: a wrong clino on steep shots moves the loop in plan too")
{
  // ten shots up a slope of 45 degrees to the north and ten down again to the south, clino 4 degrees too high:
  // the way up gets steeper and shorter in plan, the way down flatter and longer
  std::vector<thsuspect_shot> shots;
  std::vector<thsuspect_loop_shot> members;
  for (size_t i = 0; i < 20; i++) {
    shots.push_back(shot(8.0, i < 10 ? 0 : 180, i < 10 ? 49 : -41));
    members.push_back({i, false});
  }
  thsuspect_loop lp = loop(shots, members);
  CHECK(std::fabs(lp.err_dy) > 7.0);
  CHECK(std::fabs(lp.err_dz) > 7.0);
  CHECK(thsuspect_find(shots, {lp}).bad_loops == 0);
  // the error in plan alone is still what the clino explains
  lp.err_dz = 0.0;
  CHECK(thsuspect_find(shots, {lp}).bad_loops == 0);
  // but not across the slope
  std::swap(lp.err_dx, lp.err_dy);
  CHECK(thsuspect_find(shots, {lp}).bad_loops == 1);
}


TEST_CASE("thsuspect: a long loop measured in one centreline is not allowed more than a short one")
{
  // 80 shots of 8 m round a circle, the compass of one reversed: 16 m, 2.5 % of the length of the loop
  std::vector<thsuspect_shot> shots;
  std::vector<thsuspect_loop_shot> members;
  for (size_t i = 0; i < 80; i++) {
    shots.push_back(shot(8.0, 4.5 * (double) i, 0));
    members.push_back({i, false});
  }
  shots[30] = shot(8.0, 4.5 * 30.0 + 180.0, 0);
  thsuspect_result res = thsuspect_find(shots, {loop(shots, members)});
  REQUIRE(res.groups.size() == 1);
  CHECK(res.groups[0].hints[0].shot == 30);
  CHECK(res.groups[0].hints[0].kind == THSUSPECT_BEARING_REVERSED);
  // with the loop in four centrelines the same error may come from their instruments
  for (size_t i = 0; i < 80; i++)
    shots[i].centreline = i / 20;
  res = thsuspect_find(shots, {loop(shots, members)});
  CHECK(res.bad_loops == 0);
}


TEST_CASE("thsuspect: shots measured twice do not set the scale of the survey")
{
  // five triangles of a sloppy survey, all closing about as badly, and six shots measured twice
  std::vector<thsuspect_shot> shots;
  std::vector<thsuspect_loop> loops;
  for (size_t i = 0; i < 5; i++) {
    const size_t n = shots.size();
    shots.push_back(shot(8.0, 10.0 * (double) i, 0));
    shots.push_back(shot(8.0, 120.0 + 10.0 * (double) i, 0));
    shots.push_back(closing({shots[n], shots[n + 1]}, {false, false}));
    shots[n + 2].dx += 2.4;
    shots[n + 2].dy += 2.4;
    loops.push_back(loop(shots, {{n, false}, {n + 1, false}, {n + 2, false}}));
  }
  thsuspect_params none;
  none.min_loops = 100;
  CHECK(thsuspect_find(shots, loops, none).bad_loops == 5);
  CHECK(thsuspect_find(shots, loops).bad_loops == 0);
  for (size_t i = 0; i < 6; i++) {
    const size_t n = shots.size();
    shots.push_back(shot(5.0, 40.0, 0));
    shots.push_back(shot(5.0, 40.0, 0));
    loops.push_back(loop(shots, {{n, false}, {n + 1, true}}));
  }
  CHECK(thsuspect_find(shots, loops).bad_loops == 0);
}


TEST_CASE("thsuspect: a loop between fixed stations is never likely")
{
  std::vector<thsuspect_shot> shots = one_loop();
  shots[1] = shot(9.15, 193, -9);
  thsuspect_loop lp = loop(shots, one_loop_members);
  CHECK(thsuspect_find(shots, {lp}).groups.at(0).likely);
  lp.open = true;
  const thsuspect_result res = thsuspect_find(shots, {lp});
  REQUIRE(res.groups.size() == 1);
  CHECK(res.groups[0].open);
  CHECK_FALSE(res.groups[0].likely);
  CHECK(res.groups[0].hints[0].shot == 1);
}


TEST_CASE("thsuspect: a hint has to improve the loops ten times to be likely")
{
  std::vector<thsuspect_shot> shots = one_loop();
  // ordinary reading errors and one blunder
  shots[1] = shot(9.21, 14, -8);
  shots[2] = shot(7.83, 293, 15);
  shots[0] = shot(84.2, 67, 5);
  thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
  REQUIRE(res.groups.size() == 1);
  CHECK(res.groups[0].hints[0].shot == 0);
  CHECK(res.groups[0].likely);
  thsuspect_params strict;
  CHECK(res.groups[0].hints[0].gain >= 10.0);
  strict.gain_likely = 1.1 * res.groups[0].hints[0].gain;
  res = thsuspect_find(shots, {loop(shots, one_loop_members)}, strict);
  REQUIRE(res.groups.size() == 1);
  CHECK(res.groups[0].hints[0].shot == 0);
  CHECK_FALSE(res.groups[0].likely);
}


TEST_CASE("thsuspect: two shots with the same readings in one loop cannot be told apart")
{
  // shot 1 should read 120; shot 2 goes back and rightly reads 300
  std::vector<thsuspect_shot> shots = {shot(8.42, 67, 5), shot(6.5, 120, 2), shot(6.5, 300, 2), shot(7.88, 294, 14)};
  shots.push_back(closing(shots, {false, false, false, false}));
  shots[1] = shot(6.5, 300, 2);
  const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
  REQUIRE(res.groups.size() == 1);
  const thsuspect_group & g = res.groups[0];
  CHECK_FALSE(g.likely);
  REQUIRE(g.hints.size() >= 2);
  CHECK(g.hints[0].kind == THSUSPECT_BEARING_REVERSED);
  CHECK(g.hints[1].kind == THSUSPECT_BEARING_REVERSED);
  CHECK(g.hints[0].shot + g.hints[1].shot == 3);
}


TEST_CASE("thsuspect: a shot shared by two loops")
{
  // loop 0: shots 0 1 2, loop 1: shots 1 (backwards) 3 4
  std::vector<thsuspect_shot> shots = {shot(8.42, 67, 5), shot(9.15, 13, -9)};
  shots.push_back(closing(shots, {false, false}));
  shots.push_back(shot(6.3, 251, 11));
  shots.push_back(closing({shots[1], shots[3]}, {true, false}));
  // shots 2 and 3 read from their far ends: a wrong clino does not add up round either loop
  shots[2].clino_share = shots[3].clino_share = -1.0;
  const std::vector<thsuspect_loop_shot> m0 = {{0, false}, {1, false}, {2, false}}, m1 = {{1, true}, {3, false}, {4, false}};

  SECTION("the blunder is in the shared shot: both loops are bad and one hint explains both")
  {
    shots[1] = shot(9.15, 13, 9);
    const thsuspect_result res = thsuspect_find(shots, {loop(shots, m0), loop(shots, m1)});
    CHECK(res.bad_loops == 2);
    REQUIRE(res.groups.size() == 1);
    CHECK(res.groups[0].loops == std::vector<size_t>{0, 1});
    CHECK(res.groups[0].likely);
    REQUIRE_FALSE(res.groups[0].hints.empty());
    CHECK(res.groups[0].hints[0].shot == 1);
    CHECK(res.groups[0].hints[0].kind == THSUSPECT_GRADIENT_SIGN);
    CHECK(res.groups[0].hints[0].err_after.size() == 2);
    // shots of one of the two loops only are no alternatives: they leave the other loop bad
    for (const auto & h : res.groups[0].hints)
      CHECK(h.shot == 1);
    CHECK(res.groups[0].more_shots == 0);
  }

  SECTION("the blunder is in a shot of one loop only: the shared shot is not blamed")
  {
    shots[3] = shot(6.3, 71, 11);
    const thsuspect_result res = thsuspect_find(shots, {loop(shots, m0), loop(shots, m1)});
    CHECK(res.bad_loops == 1);
    REQUIRE(res.groups.size() == 1);
    CHECK(res.groups[0].loops == std::vector<size_t>{1});
    for (const auto & h : res.groups[0].hints)
      CHECK(h.shot != 1);
    CHECK(res.groups[0].hints[0].shot == 3);
  }
}


TEST_CASE("thsuspect: a second blunder nearby takes the confidence away")
{
  // loop 0: shots 0 and 1 between the same two stations; loop 1: shots 1 2 3
  std::vector<thsuspect_shot> shots = {shot(7.57, 213, -7), shot(7.5, 213, -7), shot(8.3, 251, -12)};
  shots.push_back(closing({shots[1], shots[2]}, {false, false}));
  const std::vector<thsuspect_loop_shot> m0 = {{0, false}, {1, true}}, m1 = {{1, false}, {2, false}, {3, false}};
  // shot 1 has its compass reversed and shot 2 is ten times too long: nothing
  // explains loop 1, so shot 1 is not found, and reversing shot 0 instead
  // would close loop 0 just as well
  shots[1] = shot(7.5, 33, -7);
  shots[2] = shot(83.0, 251, -12);
  const thsuspect_result res = thsuspect_find(shots, {loop(shots, m0), loop(shots, m1)});
  CHECK(res.bad_loops == 2);
  REQUIRE(res.groups.size() == 1);
  CHECK(res.groups[0].loops == std::vector<size_t>{0});
  CHECK(res.groups[0].hints[0].shot == 0);
  CHECK(res.groups[0].hints[0].kind == THSUSPECT_BEARING_REVERSED);
  CHECK_FALSE(res.groups[0].likely);

  // with shot 2 right, the reversed compass of shot 1 explains both loops
  shots[2] = shot(8.3, 251, -12);
  const thsuspect_result res1 = thsuspect_find(shots, {loop(shots, m0), loop(shots, m1)});
  REQUIRE(res1.groups.size() == 1);
  CHECK(res1.groups[0].loops == std::vector<size_t>{0, 1});
  CHECK(res1.groups[0].hints[0].shot == 1);
  CHECK(res1.groups[0].likely);
}


TEST_CASE("thsuspect: a shot with a compass reading only (diving data)")
{
  std::vector<thsuspect_shot> shots = one_loop();
  shots[1] = shot(9.15, 193, -9);
  shots[1].polar = false;
  shots[1].digits = false;
  shots[1].length = shots[1].gradient = std::nan("");
  const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)});
  REQUIRE(res.groups.size() == 1);
  CHECK(res.groups[0].hints[0].shot == 1);
  CHECK(thsuspect_describe(res.groups[0].hints[0]) == "compass 193 -> 13 (reversed)");
}


TEST_CASE("thsuspect: limits")
{
  std::vector<thsuspect_shot> shots = one_loop();
  shots[1] = shot(9.15, 193, -9);
  thsuspect_params params;
  params.max_loops = 0;
  const thsuspect_result res = thsuspect_find(shots, {loop(shots, one_loop_members)}, params);
  CHECK(res.bad_loops == 1);
  CHECK(res.capped);
  CHECK(res.groups.empty());
}
