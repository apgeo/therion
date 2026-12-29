/**
 * @file thsuspect.cxx
 */

/* This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 * --------------------------------------------------------------------
 */

#include "thsuspect.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <map>
#include <numbers>

namespace {

constexpr double deg2rad = std::numbers::pi / 180.0;

// Median of the normalised error of a loop without blunders, if the shots'
// standard deviations describe the survey well.
constexpr double clean_median = 0.89;

// Score handicaps: a swapped pair of digits is one of several values tried
// per reading, a free value always fits its reading best.
constexpr double handicap_digits = 3.0;
constexpr double handicap_value = 12.0;

struct loop_ref {
  size_t loop = 0;
  bool reverse = false;
};

bool is_value_kind(int kind)
{
  return (kind == THSUSPECT_LENGTH_VALUE) || (kind == THSUSPECT_BEARING_VALUE) || (kind == THSUSPECT_GRADIENT_VALUE);
}

bool is_digits_kind(int kind)
{
  return (kind == THSUSPECT_LENGTH_DIGITS) || (kind == THSUSPECT_BEARING_DIGITS) || (kind == THSUSPECT_GRADIENT_DIGITS);
}

// Variance of the misclosure a loop is allowed.
struct loop_var {
  double x = 0.0, y = 0.0, z = 0.0;
};

// Square of the misclosure measured in expected standard deviations. A
// component nothing is expected in (plumbed shots only) is given 1 cm.
double chi2(double ex, double ey, double ez, const loop_var & var)
{
  constexpr double min_var = 1e-4;
  return ex * ex / std::max(var.x, min_var)
    + ey * ey / std::max(var.y, min_var)
    + ez * ez / std::max(var.z, min_var);
}

double handicap(int kind)
{
  if (is_digits_kind(kind))
    return handicap_digits;
  if (is_value_kind(kind))
    return handicap_value;
  return 0.0;
}

double norm_bearing(double b)
{
  b = std::fmod(b, 360.0);
  if (b < 0.0)
    b += 360.0;
  if (b >= 360.0)
    b = 0.0;
  return b;
}

std::string format_value(double value, int decimals)
{
  std::string res = std::format("{:.{}f}", value, decimals);
  // no negative zero
  if (res.find_first_not_of("-0.") == std::string::npos)
    res = std::format("{:.{}f}", 0.0, decimals);
  return res;
}

// The shot vector as total length, bearing and gradient [deg].
struct polar {
  double length, bearing, gradient;

  explicit polar(const thsuspect_shot & s)
    : length(std::hypot(s.dx, s.dy, s.dz)),
      bearing(std::atan2(s.dx, s.dy) / deg2rad),
      gradient(std::atan2(s.dz, std::hypot(s.dx, s.dy)) / deg2rad) {}

  void vector(double b, double g, double & x, double & y, double & z) const
  {
    const double h = this->length * std::cos(g * deg2rad);
    x = h * std::sin(b * deg2rad);
    y = h * std::cos(b * deg2rad);
    z = this->length * std::sin(g * deg2rad);
  }
};

} // namespace


int thsuspect_decimals(double value)
{
  if (!std::isfinite(value))
    return -1;
  double scaled = std::fabs(value);
  for (int d = 0; d <= 3; d++) {
    if (std::fabs(scaled - std::round(scaled)) < 1e-6)
      return d;
    scaled *= 10.0;
  }
  return -1;
}


std::vector<double> thsuspect_swapped_digits(double value, int decimals, size_t int_digits)
{
  std::vector<double> res;
  if (!std::isfinite(value) || (decimals < 0) || (decimals > 6) || (std::fabs(value) >= 1e9))
    return res;
  std::string digits = std::format("{:.{}f}", std::fabs(value), decimals);
  if (decimals > 0)
    digits.erase(digits.size() - decimals - 1, 1);
  const size_t min_digits = int_digits + (size_t) decimals;
  if (digits.size() < min_digits)
    digits.insert(0, min_digits - digits.size(), '0');
  const double scale = std::pow(10.0, decimals);
  for (size_t i = 0; i + 1 < digits.size(); i++) {
    if (digits[i] == digits[i + 1])
      continue;
    std::string swapped = digits;
    std::swap(swapped[i], swapped[i + 1]);
    double v = 0.0;
    for (char c : swapped)
      v = 10.0 * v + (double) (c - '0');
    v /= scale;
    res.push_back(value < 0.0 ? -v : v);
  }
  return res;
}


std::string thsuspect_describe(const thsuspect_hint & hint)
{
  const char * what = "length";
  switch (hint.kind) {
    case THSUSPECT_BEARING_REVERSED:
    case THSUSPECT_BEARING_DIGITS:
    case THSUSPECT_BEARING_VALUE:
      what = "compass";
      break;
    case THSUSPECT_GRADIENT_SIGN:
    case THSUSPECT_GRADIENT_DIGITS:
    case THSUSPECT_GRADIENT_VALUE:
      what = "clino";
      break;
    default:
      break;
  }
  const char * why = "";
  switch (hint.kind) {
    case THSUSPECT_FROM_TO:
      return "from and to swapped";
    case THSUSPECT_LEFT_OUT:
      return "does not fit";
    case THSUSPECT_BEARING_REVERSED:
      why = "reversed";
      break;
    case THSUSPECT_GRADIENT_SIGN:
      why = "sign";
      break;
    case THSUSPECT_LENGTH_DIV10:
      why = "10 times shorter";
      break;
    case THSUSPECT_LENGTH_MUL10:
      why = "10 times longer";
      break;
    case THSUSPECT_LENGTH_DIGITS:
    case THSUSPECT_BEARING_DIGITS:
    case THSUSPECT_GRADIENT_DIGITS:
      why = "digits swapped";
      break;
    default:
      break;
  }
  // on a level or a plumbed shot the reading and the stations can not be told apart
  const char * also = (hint.also == THSUSPECT_FROM_TO) ? " or from and to swapped" : "";
  if (!std::isfinite(hint.old_value) || !std::isfinite(hint.new_value))
    return std::format("{} {}{}", what, why, also);
  const bool is_length = (what[0] == 'l');
  int old_dec = thsuspect_decimals(hint.old_value);
  if (old_dec < 0)
    old_dec = is_length ? 2 : 1;
  if (is_value_kind(hint.kind))
    return std::format("{} {} -> about {}", what, format_value(hint.old_value, old_dec),
      format_value(hint.new_value, is_length ? 1 : 0));
  int new_dec = old_dec;
  if (hint.kind == THSUSPECT_LENGTH_DIV10)
    new_dec = old_dec + 1;
  if (hint.kind == THSUSPECT_LENGTH_MUL10)
    new_dec = std::max(old_dec - 1, 0);
  return std::format("{} {} -> {} ({}){}", what, format_value(hint.old_value, old_dec),
    format_value(hint.new_value, new_dec), why, also);
}


thsuspect_result thsuspect_find(const std::vector<thsuspect_shot> & shots,
    const std::vector<thsuspect_loop> & loops, const thsuspect_params & params)
{
  thsuspect_result res;
  const size_t nloops = loops.size();
  if (nloops == 0)
    return res;

  // What a loop is allowed: the standard deviations of its shots and a
  // constant error of the instruments of each centreline. A compass off by a
  // degree or a tape off by a per cent turns or scales everything measured
  // with it, so the part of a loop measured in one centreline keeps its
  // shape and its end moves by that share of the straight line across the
  // part. In plan a loop measured in one centreline still closes.
  // A clino off by a degree tilts every shot read with it: the far end moves
  // up by that share of the shot's horizontal length and back by that share
  // of its height. This adds up along the shots read in the direction the
  // loop runs, so it opens also a loop inside one centreline, and it adds up
  // over the centrelines when they were measured with the same clino.
  std::vector<loop_var> var(nloops);
  for (size_t k = 0; k < nloops; k++) {
    std::map<size_t, std::array<double, 6>> parts;
    for (const auto & ls : loops[k].shots) {
      if (ls.shot >= shots.size())
        continue;
      const thsuspect_shot & s = shots[ls.shot];
      const double sg = ls.reverse ? -1.0 : 1.0;
      std::array<double, 6> & part = parts[s.centreline];
      part[0] += sg * s.dx;
      part[1] += sg * s.dy;
      part[2] += sg * s.dz;
      const double h = std::hypot(s.dx, s.dy);
      if (h > 0.0) {
        part[3] -= sg * s.clino_share * s.dz * s.dx / h;
        part[4] -= sg * s.clino_share * s.dz * s.dy / h;
        part[5] += sg * s.clino_share * h;
      }
    }
    double eh = 0.0, ez = 0.0;
    std::array<double, 3> tilt = {};
    for (const auto & [centreline, part] : parts) {
      eh += part[0] * part[0] + part[1] * part[1];
      ez += part[2] * part[2];
      for (size_t c = 0; c < 3; c++)
        tilt[c] += std::fabs(part[3 + c]);
    }
    const double a2 = params.instrument * params.instrument;
    std::array<double, 3> add = {a2 * (eh + tilt[0] * tilt[0]), a2 * (eh + tilt[1] * tilt[1]), a2 * (ez + tilt[2] * tilt[2])};
    if (!std::isfinite(add[0]) || !std::isfinite(add[1]) || !std::isfinite(add[2]))
      add = {};
    var[k].x = loops[k].var_x + add[0];
    var[k].y = loops[k].var_y + add[1];
    var[k].z = loops[k].var_z + add[2];
  }

  // normalised error of every loop (1 = as expected)
  std::vector<double> nerr(nloops);
  for (size_t k = 0; k < nloops; k++) {
    nerr[k] = std::sqrt(chi2(loops[k].err_dx, loops[k].err_dy, loops[k].err_dz, var[k]) / 3.0);
    if (!std::isfinite(nerr[k]))
      nerr[k] = 0.0;
  }

  // A survey less precise than its standard deviations say has all its loops
  // over the expected error; its median loop sets the scale then. A shot
  // measured twice makes a loop of two shots in which any constant error
  // cancels, so such loops say nothing about the survey.
  std::vector<double> sorted;
  for (size_t k = 0; k < nloops; k++)
    if (loops[k].shots.size() > 2)
      sorted.push_back(nerr[k]);
  const bool own_scale = (sorted.size() >= params.min_loops);
  double scale = 1.0;
  if (own_scale) {
    std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
    scale = std::max(1.0, sorted[sorted.size() / 2] / clean_median);
  }
  const double t_bad = params.bad_loop * scale;
  const double t_ok = params.ok_loop * scale;

  std::vector<char> is_bad(nloops, 0);
  std::vector<size_t> bad;
  for (size_t k = 0; k < nloops; k++) {
    if (nerr[k] > t_bad) {
      is_bad[k] = 1;
      bad.push_back(k);
    }
  }
  res.bad_loops = bad.size();
  if (bad.empty())
    return res;
  std::sort(bad.begin(), bad.end(), [&nerr](size_t a, size_t b) {
    return (nerr[a] > nerr[b]) || ((nerr[a] == nerr[b]) && (a < b));
  });
  if (bad.size() > params.max_loops)
    res.capped = true;

  // loops of each shot
  std::vector<std::vector<loop_ref>> shot_loops(shots.size());
  for (size_t k = 0; k < nloops; k++)
    for (const auto & ls : loops[k].shots)
      if (ls.shot < shots.size())
        shot_loops[ls.shot].push_back({k, ls.reverse});

  // shots to try: those of the worst bad loops
  std::vector<size_t> tried;
  {
    std::vector<char> seen(shots.size(), 0);
    for (size_t i = 0; (i < bad.size()) && (i < params.max_loops); i++) {
      for (const auto & ls : loops[bad[i]].shots) {
        if ((ls.shot < shots.size()) && !seen[ls.shot]) {
          seen[ls.shot] = 1;
          tried.push_back(ls.shot);
        }
      }
    }
  }
  std::sort(tried.begin(), tried.end());

  std::vector<thsuspect_hint> accepted;

  // try one change of shot j: its vector becomes (nx, ny, nz)
  auto test = [&](size_t j, int kind, double old_value, double new_value, double nx, double ny, double nz) {
    const thsuspect_shot & s = shots[j];
    thsuspect_hint h;
    h.shot = j;
    h.kind = kind;
    h.old_value = old_value;
    h.new_value = new_value;
    h.dx = nx - s.dx;
    h.dy = ny - s.dy;
    h.dz = nz - s.dz;
    h.length_change = std::hypot(nx, ny, nz) - std::hypot(s.dx, s.dy, s.dz);
    if (!std::isfinite(h.dx) || !std::isfinite(h.dy) || !std::isfinite(h.dz))
      return;
    if ((h.dx * h.dx + h.dy * h.dy + h.dz * h.dz) < 1e-12)
      return;
    const double need = is_value_kind(kind) ? (own_scale ? params.gain_value : params.gain_value_few)
      : (own_scale ? params.gain : params.gain_few);
    double score = 0.0, sum_before = 0.0, sum_after = 0.0;
    size_t nbad = 0;
    for (const auto & lr : shot_loops[j]) {
      const thsuspect_loop & lp = loops[lr.loop];
      const double sg = lr.reverse ? -1.0 : 1.0;
      const double x2 = chi2(lp.err_dx - sg * h.dx, lp.err_dy - sg * h.dy, lp.err_dz - sg * h.dz, var[lr.loop]);
      // no loop of the shot may be bad with the change
      if (x2 > 3.0 * t_bad * t_bad)
        return;
      if (is_bad[lr.loop]) {
        sum_before += nerr[lr.loop] * nerr[lr.loop];
        sum_after += x2 / 3.0;
        nbad++;
      }
      score += (3.0 * nerr[lr.loop] * nerr[lr.loop] - x2) / (scale * scale);
    }
    if (nbad == 0)
      return;
    // its bad loops together have to become ordinary and improve enough
    if (sum_after > t_ok * t_ok * (double) nbad)
      return;
    const double gain = std::sqrt(sum_before / std::max(sum_after, 1e-18));
    if (gain < need)
      return;
    h.score = score - handicap(kind);
    h.gain = gain;
    accepted.push_back(h);
  };

  // the changes of the readings of shot j
  auto test_readings = [&](size_t j) {
    const thsuspect_shot & s = shots[j];
    constexpr double no_value = std::numeric_limits<double>::quiet_NaN();
    if (s.polar || std::isfinite(s.bearing))
      test(j, THSUSPECT_BEARING_REVERSED, s.bearing, norm_bearing(s.bearing + 180.0), -s.dx, -s.dy, s.dz);
    test(j, THSUSPECT_FROM_TO, no_value, no_value, -s.dx, -s.dy, -s.dz);
    if (!s.polar)
      return;
    const polar p(s);
    if (p.length <= 0.0)
      return;
    double nx, ny, nz;
    // a clino read from `to' to `from' has the opposite sign of the shot's gradient
    const double gsign = s.backwards ? -1.0 : 1.0;
    test(j, THSUSPECT_GRADIENT_SIGN, s.gradient, -s.gradient, s.dx, s.dy, -s.dz);
    test(j, THSUSPECT_LENGTH_DIV10, s.length, s.length / 10.0, s.dx / 10.0, s.dy / 10.0, s.dz / 10.0);
    test(j, THSUSPECT_LENGTH_MUL10, s.length, s.length * 10.0, s.dx * 10.0, s.dy * 10.0, s.dz * 10.0);
    if (s.digits) {
      int dec = thsuspect_decimals(s.length);
      if ((dec >= 0) && (s.length > 0.0)) {
        for (double v : thsuspect_swapped_digits(s.length, dec, 0)) {
          if (v > 0.0) {
            const double f = v / s.length;
            test(j, THSUSPECT_LENGTH_DIGITS, s.length, v, f * s.dx, f * s.dy, f * s.dz);
          }
        }
      }
      dec = thsuspect_decimals(s.bearing);
      if (dec >= 0) {
        // compass readings are often written with three digits (045)
        std::vector<double> values = thsuspect_swapped_digits(s.bearing, dec, 3);
        for (double v : thsuspect_swapped_digits(s.bearing, dec, 0))
          if (std::find(values.begin(), values.end(), v) == values.end())
            values.push_back(v);
        for (double v : values) {
          if ((v >= 0.0) && (v < 360.0)) {
            p.vector(p.bearing + (v - s.bearing), p.gradient, nx, ny, nz);
            test(j, THSUSPECT_BEARING_DIGITS, s.bearing, v, nx, ny, nz);
          }
        }
      }
      dec = thsuspect_decimals(s.gradient);
      if (dec >= 0) {
        for (double v : thsuspect_swapped_digits(s.gradient, dec, 0)) {
          if ((v >= -90.0) && (v <= 90.0)) {
            p.vector(p.bearing, gsign * v, nx, ny, nz);
            test(j, THSUSPECT_GRADIENT_DIGITS, s.gradient, v, nx, ny, nz);
          }
        }
      }
    }

    // one reading with a free value: what the bad loops of the shot ask for
    double wsum = 0.0, tx = 0.0, ty = 0.0, tz = 0.0;
    for (const auto & lr : shot_loops[j]) {
      if (!is_bad[lr.loop])
        continue;
      const double w = 1.0 / std::max(var[lr.loop].x + var[lr.loop].y + var[lr.loop].z, 1e-4);
      const double sg = lr.reverse ? -1.0 : 1.0;
      wsum += w;
      tx += w * sg * loops[lr.loop].err_dx;
      ty += w * sg * loops[lr.loop].err_dy;
      tz += w * sg * loops[lr.loop].err_dz;
    }
    if (wsum <= 0.0)
      return;
    tx = s.dx + tx / wsum;
    ty = s.dy + ty / wsum;
    tz = s.dz + tz / wsum;
    // length: the target projected on the shot
    const double l2 = (tx * s.dx + ty * s.dy + tz * s.dz) / p.length;
    if (l2 > 0.01) {
      const double f = l2 / p.length;
      test(j, THSUSPECT_LENGTH_VALUE, s.length, s.length * f, f * s.dx, f * s.dy, f * s.dz);
    }
    // compass: the bearing of the target
    if ((std::hypot(tx, ty) > 1e-6) && (std::fabs(p.gradient) < 89.0)) {
      const double b2 = std::atan2(tx, ty) / deg2rad;
      p.vector(b2, p.gradient, nx, ny, nz);
      test(j, THSUSPECT_BEARING_VALUE, s.bearing, norm_bearing(s.bearing + (b2 - p.bearing)), nx, ny, nz);
    }
    // clino: the gradient of the target in the vertical plane of the shot
    const double th = tx * std::sin(p.bearing * deg2rad) + ty * std::cos(p.bearing * deg2rad);
    if (th > 1e-6) {
      const double g2 = std::atan2(tz, th) / deg2rad;
      p.vector(p.bearing, g2, nx, ny, nz);
      test(j, THSUSPECT_GRADIENT_VALUE, s.gradient, gsign * g2, nx, ny, nz);
    }
  };

  for (size_t j : tried) {
    const size_t first = accepted.size();
    // The loops may close without the shot at all: it, or a shot joined to
    // it, is tied to a wrong station. A reading is named only if it explains
    // the loops clearly better than that (a tenth of the length nearly is it).
    constexpr double no_value = std::numeric_limits<double>::quiet_NaN();
    test(j, THSUSPECT_LEFT_OUT, no_value, no_value, 0.0, 0.0, 0.0);
    const bool fits_out = (accepted.size() > first);
    test_readings(j);
    if (fits_out) {
      const double out_score = accepted[first].score;
      size_t kept = first + 1;
      for (size_t i = first + 1; i < accepted.size(); i++)
        if ((accepted[i].score + handicap(accepted[i].kind) - out_score) >= params.lead)
          accepted[kept++] = accepted[i];
      accepted.resize(kept);
      if (kept > first + 1)
        accepted.erase(accepted.begin() + (std::ptrdiff_t) first);
    }
    // On a level shot compass reversed and from/to swapped are the same
    // change, on a plumbed one clino sign and from/to swapped: one hint.
    for (int kind : {THSUSPECT_BEARING_REVERSED, THSUSPECT_GRADIENT_SIGN}) {
      size_t reading = accepted.size(), swapped = accepted.size();
      for (size_t i = first; i < accepted.size(); i++) {
        if ((accepted[i].kind == kind) && std::isfinite(accepted[i].old_value))
          reading = i;
        if (accepted[i].kind == THSUSPECT_FROM_TO)
          swapped = i;
      }
      if ((reading < accepted.size()) && (swapped < accepted.size())
          && (std::fabs(accepted[reading].score - accepted[swapped].score) < params.lead)) {
        accepted[reading].also = THSUSPECT_FROM_TO;
        accepted[reading].score = std::max(accepted[reading].score, accepted[swapped].score);
        accepted[reading].gain = std::max(accepted[reading].gain, accepted[swapped].gain);
        accepted.erase(accepted.begin() + (std::ptrdiff_t) swapped);
        break;
      }
    }
  }

  if (accepted.empty())
    return res;

  std::stable_sort(accepted.begin(), accepted.end(), [](const thsuspect_hint & a, const thsuspect_hint & b) {
    return a.score > b.score;
  });

  // The best hint and the bad loops of its shot make a group; the other hints
  // that touch these loops compete with it, and those that explain all loops
  // of the group are listed as alternatives. Repeat with what is left.
  std::vector<char> used(accepted.size(), 0), explained(nloops, 0), in_group(nloops, 0), shot_in_group(shots.size(), 0);
  auto touched = [&](const thsuspect_hint & h, const std::vector<char> & flags) {
    size_t n = 0;
    for (const auto & lr : shot_loops[h.shot])
      if (is_bad[lr.loop] && flags[lr.loop])
        n++;
    return n;
  };
  for (size_t i = 0; i < accepted.size(); i++) {
    if (used[i])
      continue;
    if (touched(accepted[i], explained) > 0) {
      used[i] = 1;
      continue;
    }
    thsuspect_group grp;
    grp.open = true;
    for (const auto & lr : shot_loops[accepted[i].shot]) {
      if (is_bad[lr.loop]) {
        grp.loops.push_back(lr.loop);
        in_group[lr.loop] = 1;
        if (!loops[lr.loop].open)
          grp.open = false;
      }
    }
    std::sort(grp.loops.begin(), grp.loops.end());
    double second_score = 0.0;
    bool has_second = false;
    std::vector<size_t> group_shots;
    for (size_t m = i; m < accepted.size(); m++) {
      if (used[m])
        continue;
      const size_t shared = touched(accepted[m], in_group);
      if (shared == 0)
        continue;
      used[m] = 1;
      thsuspect_hint & h = accepted[m];
      if (shot_in_group[h.shot])
        continue;
      shot_in_group[h.shot] = 1;
      group_shots.push_back(h.shot);
      if (group_shots.size() == 2) {
        second_score = h.score;
        has_second = true;
      }
      // a shot that leaves a loop of the group bad is no alternative
      if (shared < grp.loops.size())
        continue;
      if (grp.hints.size() >= params.max_hints) {
        grp.more_shots++;
        continue;
      }
      // errors of the group's loops with this change applied
      for (size_t k : grp.loops) {
        double ex = loops[k].err_dx, ey = loops[k].err_dy, ez = loops[k].err_dz;
        for (const auto & lr : shot_loops[h.shot]) {
          if (lr.loop == k) {
            const double sg = lr.reverse ? -1.0 : 1.0;
            ex -= sg * h.dx;
            ey -= sg * h.dy;
            ez -= sg * h.dz;
          }
        }
        h.err_after.push_back(std::hypot(ex, ey, ez));
      }
      grp.hints.push_back(h);
    }
    const thsuspect_hint & best = grp.hints.front();
    // Never likely: a fitted value, a shot that only does not fit, and loops
    // that all end at fixed stations, whose coordinates may be wrong instead.
    grp.likely = !is_value_kind(best.kind) && (best.kind != THSUSPECT_LEFT_OUT) && !grp.open
      && (best.gain >= params.gain_likely)
      && (!has_second || ((best.score - second_score) >= params.lead));
    for (size_t k : grp.loops) {
      in_group[k] = 0;
      explained[k] = 1;
    }
    for (size_t sh : group_shots)
      shot_in_group[sh] = 0;
    res.groups.push_back(std::move(grp));
  }

  // A bad loop that nothing explains and that shares a shot with a group
  // means more than one blunder there; no hint of the group is safe then.
  for (auto & grp : res.groups) {
    for (size_t k : grp.loops)
      in_group[k] = 1;
    for (size_t k : grp.loops)
      for (const auto & ls : loops[k].shots)
        if (ls.shot < shots.size())
          for (const auto & lr : shot_loops[ls.shot])
            if (is_bad[lr.loop] && !explained[lr.loop] && !in_group[lr.loop])
              grp.likely = false;
    for (size_t k : grp.loops)
      in_group[k] = 0;
  }

  return res;
}
