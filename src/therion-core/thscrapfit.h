/**
 * @file thscrapfit.h
 * How the stations of a scrap fit the survey.
 */

#pragma once

#include "thtrans.h"

#include <cstddef>
#include <optional>
#include <vector>

/**
 * Position of one station in the drawing and in the survey.
 */

struct thscrapfit_station {
  thvec2 drawn, surveyed;
};


/**
 * What does not fit in a scrap. The misfits are distances in the survey, for more
 * stations their root mean square.
 */

struct thscrapfit_hint {
  bool mirrored;  ///< The whole drawing fits better if it is mirrored.
  size_t index;  ///< Otherwise, index of the station that does not fit the others.
  double misfit;  ///< Misfit of the station or, if mirrored, of the drawing as it is.
  double others;  ///< Misfit of the other stations or of the mirrored drawing.
};


/**
 * Find a station that does not fit the others, or a mirrored drawing.
 *
 * The drawing is shifted, rotated and scaled to get the best least squares fit
 * to the survey. The misfit of a station is its distance from the place where
 * the fit of all the other stations puts it.
 *
 * All drawings are inaccurate, and the fewer stations, the larger the misfit of
 * the worst one. So a station is returned only if it stands out for the number
 * of stations and the accuracy of the others. At least four stations are needed.
 */

std::optional<thscrapfit_hint> thscrapfit_check(const std::vector<thscrapfit_station> & stations);
