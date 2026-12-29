/**
 * @file thscrapfit.cxx
 * How the stations of a scrap fit the survey.
 */

#include "thscrapfit.h"

#include <algorithm>
#include <cmath>
#include <complex>

// Probability that a station is reported in a drawing without mistakes, if the
// errors of all the stations are normally distributed and equally large.
static constexpr double station_level = 0.01;

// A drawing is reported as mirrored if the likelihood ratio of the drawing as it
// is and the mirrored one is below this limit. As it is easily reached with many
// stations, the misfit must also drop to less than the given part.
static constexpr double mirrored_likelihood = 0.001;
static constexpr double mirrored_part = 0.5;

// Smaller misfits (in metres) are never reported.
static constexpr double min_misfit = 1.0;

std::optional<thscrapfit_hint> thscrapfit_check(const std::vector<thscrapfit_station> & stations)
{
  using point = std::complex<double>;

  if (stations.size() < 4)
    return {};
  const double n = double(stations.size());

  point mean_d, mean_s;
  for (const auto & st : stations) {
    mean_d += point(st.drawn.m_x, st.drawn.m_y) / n;
    mean_s += point(st.surveyed.m_x, st.surveyed.m_y) / n;
  }

  double sum_dd = 0.0, sum_ss = 0.0;
  point sum_ds, sum_ds_mirrored;
  for (const auto & st : stations) {
    const point d = point(st.drawn.m_x, st.drawn.m_y) - mean_d;
    const point s = point(st.surveyed.m_x, st.surveyed.m_y) - mean_s;
    sum_dd += std::norm(d);
    sum_ss += std::norm(s);
    sum_ds += std::conj(d) * s;
    sum_ds_mirrored += d * s;
  }
  if (!(sum_dd > 0.0) || !(sum_ss > 0.0))
    return {};

  // Shift, rotation and scale is a linear function of complex numbers. If a
  // station is left out of the fit, its misfit grows from r to r / (1 - h) and
  // the sum of squares of the others drops by r^2 / (1 - h), where h is the
  // leverage of the station. So there is no need to repeat the fit.
  const point trans = sum_ds / sum_dd;
  double sum_rr = 0.0, max_drop = 0.0;
  thscrapfit_hint worst = {};
  for (size_t i = 0; i < stations.size(); i++) {
    const point d = point(stations[i].drawn.m_x, stations[i].drawn.m_y) - mean_d;
    const point s = point(stations[i].surveyed.m_x, stations[i].surveyed.m_y) - mean_s;
    const double r = std::abs(s - trans * d);
    sum_rr += r * r;
    const double rest = 1.0 - 1.0 / n - std::norm(d) / sum_dd;
    // rest is zero if all the other stations are drawn on the same place
    if ((rest > 1e-9) && (r * r / rest > max_drop)) {
      max_drop = r * r / rest;
      worst.index = i;
      worst.misfit = r / rest;
    }
  }

  // Each fit has 4 parameters, so n stations leave 2 n - 4 degrees of freedom.
  const double sum_mirrored = std::max(sum_ss - std::norm(sum_ds_mirrored) / sum_dd, 0.0);
  const double misfit = std::sqrt(sum_rr / (n - 2.0));
  const double misfit_mirrored = std::sqrt(sum_mirrored / (n - 2.0));
  if ((misfit >= min_misfit) && (misfit_mirrored < mirrored_part * misfit) &&
      (std::pow(sum_mirrored / sum_rr, n - 2.0) < mirrored_likelihood))
    return thscrapfit_hint{true, 0, misfit, misfit_mirrored};

  // F-test of the worst station: with 2 and 2 (n - 3) degrees of freedom the
  // probability is a power. It is multiplied by n, because the worst of n
  // stations was chosen.
  const double sum_others = std::max(sum_rr - max_drop, 0.0);
  worst.others = std::sqrt(sum_others / (n - 3.0));
  if ((worst.misfit >= min_misfit) && (n * std::pow(sum_others / sum_rr, n - 3.0) < station_level))
    return worst;
  return {};
}
