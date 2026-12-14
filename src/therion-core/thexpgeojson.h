/**
 * @file thexpgeojson.h
 * GeoJSON (RFC 7946) writer shared by the model and map exports.
 *
 * --------------------------------------------------------------------
 * This program is free software; you can redistribute it and/or modify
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
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301 USA
 * --------------------------------------------------------------------
 */

#pragma once

#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/*
 * Coordinates are written as WGS84 longitude and latitude in degrees,
 * optionally with altitude; texts as UTF-8 JSON strings.
 */

/**
 * Return a JSON string literal (with quotes) for a UTF-8 text.
 *
 * Quotation mark, backslash and control characters are escaped as
 * RFC 8259 requires; valid UTF-8 sequences are copied unchanged and
 * invalid bytes are replaced by U+FFFD.
 */
std::string thgeojson_string(std::string_view text);

/**
 * Format a number with a fixed number of decimals.
 *
 * Returns "null" for NaN and infinity, which JSON cannot represent;
 * the writer never uses it for a position (see write_feature()).
 */
std::string thgeojson_number(double value, int decimals);

/**
 * Position in degrees of longitude and latitude, altitude in meters.
 */
struct thgeojson_pos {
  double lon = 0.0, lat = 0.0, alt = 0.0;
};

typedef std::vector<thgeojson_pos> thgeojson_coords;  ///< List of positions.

typedef std::vector<thgeojson_coords> thgeojson_polygon;  ///< Outer ring first, then holes.

/**
 * Twice the signed area of a ring; positive if counter-clockwise.
 */
double thgeojson_ring_area(const thgeojson_coords & ring);

/**
 * Whether a position lies inside a ring (even-odd rule).
 */
bool thgeojson_ring_contains(const thgeojson_coords & ring, const thgeojson_pos & p);

/**
 * Build polygons from rings marked as outer (true) or inner (false).
 *
 * Repeated positions are removed, rings are closed, outer rings made
 * counter-clockwise and inner rings clockwise (RFC 7946, section 3.1.6).
 * Each inner ring goes to the smallest outer ring that contains it, or
 * else to the last outer ring before it. Rings with fewer than three
 * distinct positions or with no area are left out.
 */
std::vector<thgeojson_polygon> thgeojson_make_polygons(
  const std::vector<std::pair<bool, thgeojson_coords>> & rings);

/**
 * Writer of one FeatureCollection.
 *
 * Each feature is collected by the geometry and property calls and
 * written on one line by write_feature().
 */
class thgeojson_writer {

  FILE * m_out;
  bool m_altitude;
  size_t m_nfeatures = 0, m_nskipped = 0;
  bool m_finite = true;
  std::string m_geometry, m_properties;

  void append_position(std::string & dst, const thgeojson_pos & p) const;
  void append_coords(std::string & dst, const thgeojson_coords & coords) const;
  void append_key(const char * key);
  void check_position(const thgeojson_pos & p);

  public:

  /**
   * Writer to an open file; with altitude, positions get a third coordinate.
   */
  thgeojson_writer(FILE * out, bool altitude);

  /**
   * Convert coordinates from the output coordinate system.
   */
  static thgeojson_pos convert(double x, double y, double z);

  void start(const std::string & name);  ///< Write collection header.
  void finish();  ///< Write collection end.

  void point(const thgeojson_pos & p);  ///< Set Point geometry.
  void line_string(const thgeojson_coords & line);  ///< Set LineString geometry.
  void polygons(const std::vector<thgeojson_polygon> & polys);  ///< Set Polygon or MultiPolygon geometry.

  void property_str(const char * key, const char * value);  ///< String property, null if empty.
  void property_str(const char * key, const std::string & value);  ///< String property, null if empty.
  void property_bool(const char * key, bool value);  ///< Boolean property.

  /**
   * Write the collected feature and start a new one.
   *
   * A feature without geometry is not written. Neither is a feature with
   * a position that is not finite (a failed coordinate conversion), as
   * RFC 7946 positions must be numbers; such features are counted
   * (skipped_count()) for the caller to report.
   */
  void write_feature();

  size_t skipped_count() const {return this->m_nskipped;}  ///< Number of features not written.

  size_t feature_count() const {return this->m_nfeatures;}  ///< Number of features written.

};
