/**
 * @file thresults.h
 * Values computed by a run, for the machine-readable --diagnostics file.
 *
 * Each group is filled where therion computes (and mostly also logs) the
 * values. Lengths, coordinates and altitudes are in metres, angles in degrees,
 * and nothing is rounded. A group of a stage which was not reached is not set.
 * Logs of the external programs are kept as they are, and only on request.
 */

#pragma once

#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

/**
 * Value which is not known; written as null.
 */
inline constexpr double thresults_unknown = std::numeric_limits<double>::quiet_NaN();

/**
 * Station, scrap or map.
 */
struct thresults_object {
  std::string name;  ///< Object name without survey.
  std::string survey;  ///< Full name of the survey the object belongs to; empty for the top level.
};

/**
 * One export command.
 */
struct thresults_output {
  std::string export_type;  ///< Export type, as in the export command.
  std::string format;  ///< Output format, as in the -fmt option.
  std::string file;  ///< Output file; empty if the export ended before it was known.
  bool written = false;  ///< File has been written.
  std::optional<bool> crc_ok = {};  ///< Result of the CRC check, if it was asked for.
};

/**
 * Magnetic declination on January 1 of the given year.
 */
struct thresults_declination {
  long year = 0;
  double value = thresults_unknown;
};

/**
 * Output coordinate system.
 */
struct thresults_coordinates {
  std::string output;  ///< Output coordinate system.
  double meridian_convergence = thresults_unknown;
  std::vector<thresults_declination> declinations;
};

/**
 * Coordinate transformation.
 */
struct thresults_transformation {
  std::string from, to;  ///< Coordinate systems.
  bool custom = false;  ///< Preconfigured in therion, not chosen by PROJ.
  std::string description;  ///< Description by PROJ.
  std::string definition;  ///< PROJ definition.
  double accuracy = thresults_unknown;  ///< Accuracy given by PROJ.
  std::vector<double> area_of_use;  ///< West, south, east, north; empty if not used.
};

/**
 * PROJ library and the transformations made with it.
 */
struct thresults_proj {
  std::string version;
  std::vector<thresults_transformation> transformations;
};

/**
 * Station of a loop.
 */
struct thresults_loop_station {
  thresults_object station;
  bool equate = false;  ///< Other name of the previous station; there is no leg between them.
};

/**
 * Loop.
 */
struct thresults_loop {
  std::vector<thresults_loop_station> stations;
  unsigned long legs = 0;
  double length = 0.0, error = 0.0;
  double error_x = 0.0, error_y = 0.0, error_z = 0.0;
};

/**
 * Loop closure.
 */
struct thresults_loop_closure {
  std::string method;  ///< Program which calculated the coordinates: "therion" or "survex".
  double average_relative_error = thresults_unknown;
};

/**
 * Station with altitude.
 */
struct thresults_altitude {
  thresults_object station;
  double z = thresults_unknown;
};

/**
 * Survey statistics.
 */
struct thresults_survey {
  std::string name;  ///< Full survey name; empty for the top level.
  double length = 0.0, length_duplicate = 0.0, length_splay = 0.0,
    length_surface = 0.0, length_approximate = 0.0, length_explored = 0.0;
  unsigned long stations = 0, shots = 0, entrances = 0;
  std::optional<thresults_altitude> top, bottom;
};

/**
 * Distortion of a scrap, in percent.
 */
struct thresults_scrap {
  std::string projection;
  thresults_object scrap;
  double average_distortion = 0.0, maximal_distortion = 0.0;
};

/**
 * Processed projection.
 */
struct thresults_projection {
  std::string projection;
  double average_distortion = 0.0;  ///< Average distortion of its scraps, in percent.
};

/**
 * Map or scrap selected for export.
 */
struct thresults_selected {
  thresults_object object;
  std::string title;
  double z = thresults_unknown;  ///< Average altitude.
};

/**
 * Maps and scraps selected for a map export.
 */
struct thresults_selection {
  std::size_t output = 0;  ///< Index of the export in the list of outputs.
  std::string projection;
  std::vector<thresults_selected> maps, scraps;
};

/**
 * Run of an external program (MetaPost, TeX, cavern).
 */
struct thresults_tool {
  std::string tool;  ///< "metapost", "pdftex" or "cavern".
  bool ok = false;  ///< Program ended without an error.
  std::optional<std::size_t> output;  ///< Index in the list of outputs of the export it was run for.
  std::optional<std::string> log;  ///< Its log file as it is; not set if it can't be read.
  std::string transcription;  ///< Names of the stations and places in the input the cavern log refers to by number.
};

/**
 * Results of a run.
 */
struct thresults {
  std::optional<thresults_coordinates> coordinates;
  std::optional<std::vector<std::string>> undated_surveys;  ///< Surveys calculated with the declination of another year.
  std::optional<thresults_loop_closure> loop_closure;
  std::optional<std::vector<thresults_loop>> loops;
  std::optional<std::vector<thresults_survey>> surveys;
  std::optional<std::vector<thresults_projection>> projections;
  std::optional<std::vector<thresults_scrap>> scraps;
  std::optional<std::vector<thresults_selection>> selection;
  std::optional<std::vector<thresults_output>> outputs;
  std::optional<thresults_proj> proj;
  std::optional<std::vector<thresults_tool>> tools;

  std::optional<std::size_t> current_output;  ///< Index of the export being processed.

  /**
   * Choose the groups to write.
   *
   * @param list Comma separated names of the groups, as in the document, or
   * "default" (all but tools), "all" and "none". Throws if a name is unknown.
   */
  void select_groups(std::string_view list);

  /**
   * Whether the group is to be written.
   */
  bool is_selected(std::string_view group) const;

  /**
   * Return the results as a JSON object, indented as a member of the
   * document, or an empty string if there are none.
   */
  std::string to_json() const;

  private:

  std::optional<std::set<std::string, std::less<>>> groups;  ///< Chosen groups; the default ones if not set.
};

/**
 * Return the shortest JSON number which reads back as x; null if x is not finite.
 */
std::string thresults_json_number(double x);
