/**
 * @file thsuspect.h
 * Search for the shots that most likely caused bad loop closure errors.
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

#ifndef thsuspect_h
#define thsuspect_h

#include <cstddef>
#include <limits>
#include <string>
#include <vector>


/**
 * A shot as the search sees it.
 */

struct thsuspect_shot {
  double dx = 0.0, dy = 0.0, dz = 0.0;  ///< Shot vector (from -> to) before loop closure.
  bool polar = false;  ///< Measured as length, compass and clino (other shots: bearing only, if any).
  bool backwards = false;  ///< Compass and clino were read from `to' to `from'.
  size_t centreline = 0;  ///< Shots with the same number were measured in one centreline, that is with the same instruments.
  double clino_share = 0.0;  ///< Share of a constant clino error that is in the shot vector: 1 clino read from `from' to `to', -1 read the other way, half of that for the mean of a fore and a back reading, 0 no clino.
  bool digits = false;  ///< The readings below are the numbers as typed (no units conversion, no calibration, no averaged backsight).
  double length = std::numeric_limits<double>::quiet_NaN(),  ///< Length reading [m], NaN if not known.
    bearing = std::numeric_limits<double>::quiet_NaN(),  ///< Compass reading [deg], NaN if not known.
    gradient = std::numeric_limits<double>::quiet_NaN();  ///< Clino reading [deg], NaN if not known.
};


/**
 * A loop: its shots, its misclosure and the misclosure the instruments allow.
 */

struct thsuspect_loop_shot {
  size_t shot = 0;  ///< Index of the shot.
  bool reverse = false;  ///< The loop runs through the shot from `to' to `from'.
};

struct thsuspect_loop {
  std::vector<thsuspect_loop_shot> shots;
  double err_dx = 0.0, err_dy = 0.0, err_dz = 0.0;  ///< What is missing to the sum of the shots to close the loop.
  double var_x = 0.0, var_y = 0.0, var_z = 0.0;  ///< Variance of the misclosure expected from the shots' standard deviations.
  bool open = false;  ///< The loop runs between two fixed stations.
};


/**
 * Kinds of blunder the search tries.
 */

enum {
  THSUSPECT_FROM_TO,  ///< From and to stations swapped.
  THSUSPECT_BEARING_REVERSED,  ///< Compass off by 180 degrees.
  THSUSPECT_GRADIENT_SIGN,  ///< Clino with the wrong sign.
  THSUSPECT_LENGTH_DIV10,  ///< Length ten times too long.
  THSUSPECT_LENGTH_MUL10,  ///< Length ten times too short.
  THSUSPECT_LENGTH_DIGITS,  ///< Two neighbouring digits of the length swapped.
  THSUSPECT_BEARING_DIGITS,  ///< Two neighbouring digits of the compass swapped.
  THSUSPECT_GRADIENT_DIGITS,  ///< Two neighbouring digits of the clino swapped.
  THSUSPECT_LENGTH_VALUE,  ///< Some other length.
  THSUSPECT_BEARING_VALUE,  ///< Some other compass reading.
  THSUSPECT_GRADIENT_VALUE,  ///< Some other clino reading.
  THSUSPECT_LEFT_OUT,  ///< The loops close without the shot, e.g. it or a shot joined to it is tied to a wrong station.
};


/**
 * One change of one shot that would explain a group of bad loops.
 */

struct thsuspect_hint {
  size_t shot = 0;  ///< Index of the shot.
  int kind = THSUSPECT_FROM_TO;  ///< Kind of blunder.
  int also = -1;  ///< Another kind that fits the same shot as well (from/to swapped beside compass reversed on a level shot or clino sign on a plumbed one), -1 if none.
  double old_value = std::numeric_limits<double>::quiet_NaN(),  ///< The reading as it is (NaN if not known).
    new_value = std::numeric_limits<double>::quiet_NaN();  ///< The reading that would close the loops.
  double dx = 0.0, dy = 0.0, dz = 0.0;  ///< Change of the shot vector.
  double length_change = 0.0;  ///< Change of the shot's length, and so of the length of its loops.
  double score = 0.0;  ///< Decrease of the loops' normalised square errors (higher is better).
  double gain = 0.0;  ///< Factor by which the bad loops of the shot improve (root mean square of their errors).
  std::vector<double> err_after;  ///< Absolute error of each loop of the group after the change.
};

struct thsuspect_group {
  std::vector<size_t> loops;  ///< Indices of the bad loops the best hint explains.
  std::vector<thsuspect_hint> hints;  ///< Best first, at most one per shot; each explains all loops of the group.
  size_t more_shots = 0;  ///< Number of further shots that would explain the loops as well.
  bool likely = false;  ///< The best hint is a typical blunder and clearly ahead of any other shot.
  bool open = false;  ///< All loops of the group end at fixed stations, whose coordinates may be wrong instead.
};

struct thsuspect_result {
  std::vector<thsuspect_group> groups;  ///< Strongest evidence first.
  size_t bad_loops = 0;  ///< Number of loops with an error clearly over the expected one.
  bool capped = false;  ///< Only the worst loops were searched.
};


/**
 * Tuning of the search.
 */

struct thsuspect_params {
  double bad_loop = 4.0;  ///< A loop is bad when its error is this many times the expected one.
  double ok_loop = 2.5;  ///< After the change the bad loops of the shot have to be below this (root mean square), and none of its loops bad.
  double instrument = 0.0175;  ///< Constant error the instruments of a centreline are allowed: a compass or a clino off by 1 degree, a tape by 1.75 %.
  size_t min_loops = 5;  ///< With at least this many loops of three or more shots the network's own typical error sets the scale.
  double gain = 3.0, gain_few = 5.0;  ///< The bad loops of the shot have to improve by this factor (network with / without own scale).
  double gain_value = 8.0, gain_value_few = 13.0;  ///< The same when the new reading is a free value.
  double gain_likely = 10.0;  ///< Improvement needed to call the best hint likely.
  double lead = 10.0;  ///< Lead the best hint needs over the best other shot to be called likely, and a reading over leaving its shot out to be named.
  size_t max_loops = 50;  ///< Shots of this many worst bad loops are tried.
  size_t max_hints = 3;  ///< Hints kept per group.
};


/**
 * Find shots which, with one typical blunder corrected, bring bad loops back
 * to the error their instruments allow. A shot the loops close without is
 * reported as such, with no reading named. Nothing is reported when no loop
 * is bad or when no single change explains a bad loop.
 */

thsuspect_result thsuspect_find(const std::vector<thsuspect_shot> & shots,
    const std::vector<thsuspect_loop> & loops, const thsuspect_params & params = {});


/**
 * Describe the hint in words, e.g. "compass 231 -> 213 (digits swapped)".
 */

std::string thsuspect_describe(const thsuspect_hint & hint);


/**
 * Number of decimals (0 to 3) the value was most likely typed with, -1 if more.
 */

int thsuspect_decimals(double value);


/**
 * Values obtained by swapping two neighbouring digits of the value written
 * with given number of decimals and at least given number of integer digits.
 */

std::vector<double> thsuspect_swapped_digits(double value, int decimals, size_t int_digits);


#endif
