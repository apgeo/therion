/**
 * @file thpdfnames.h
 * Searchable station names and named destinations in PDF maps.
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
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301 USA
 * --------------------------------------------------------------------
 */

#ifndef thpdfnames_h
#define thpdfnames_h

#include <cstddef>
#include <iosfwd>
#include <map>
#include <string>
#include <utility>
#include <vector>

/**
 * Named place in the map.
 */

struct thpdfname {
  std::string name,   ///< Full name.
    dest;             ///< Name of the PDF destination.
  double x = 0.0, y = 0.0;  ///< Position in the coordinates of the whole map (bp).
};

/**
 * Distributes names to the pages of a PDF map or atlas and writes the TeX code.
 *
 * Usage: add all pages in their final order, each one followed by the names
 * from its scraps, then write.
 */

class thpdfnames {

  struct page {
    int id;
    double x, y, w, h, margin;
    std::vector<thpdfname> names;
    std::map<std::string, std::vector<std::pair<double, double>>> used;  // positions of names
  };

  struct destination {
    std::size_t page = 0;
    thpdfname place;
    bool core = false;  // not in the overlap
  };

  std::vector<page> pages;
  std::map<std::string, destination> dests;

  public:

  /**
   * Add a page. (x, y) is its lower left corner in the map coordinates.
   * Positive margin is the part of the page overlapping with its neighbours,
   * negative margin is an additional space around the page.
   */
  void add_page(int id, double x, double y, double w, double h, double margin);

  /// Add a place to the last page. Ignored if it is outside of the page.
  void add_name(const thpdfname & n);

  /// Id of the page with given destination, -1 if there is none.
  int get_page(const std::string & dest) const;

  /// Write invisible names and destinations. Has to be used in a hbox on the page.
  void write_page(std::ostream & out, int id) const;

  /// Write the font definition.
  void write_resources(std::ostream & out) const;

};

/// Content of a PDF string, protected from both PDF and TeX.
std::string thpdfnames_string(const std::string & str);

/**
 * Collects the names from scraps.
 */

class thpdfnames_collector {

  std::map<unsigned long, std::vector<unsigned long>> equates;  // uid -> stations

  void add_station(std::vector<thpdfname> & dest, unsigned long id, double x, double y) const;

  public:

  thpdfnames_collector();

  /// Names from the scrap, shift is the position of the scrap origin in the map.
  std::vector<thpdfname> get_names(class thscrap * scrap, const class thexpmapmpxs * out,
    double shift_x, double shift_y) const;

};

#endif
