/**
 * @file thpdfnames.h
 * Searchable station names, named destinations and bookmarks in PDF maps.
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
 * Groups of bookmarks (bit flags).
 */

enum {
  TT_PDFBOOKMARK_NONE = 0,
  TT_PDFBOOKMARK_ENTRANCES = 1,
  TT_PDFBOOKMARK_CONTINUATIONS = 2,
  TT_PDFBOOKMARK_COMMENTS = 4,
  TT_PDFBOOKMARK_ALL = 7,
};

/**
 * Place in the map: a station or a point with a bookmark.
 */

struct thpdfname {
  std::string name,   ///< Full name of the station, empty for a point.
    dest;             ///< Name of the PDF destination.
  double x = 0.0, y = 0.0;  ///< Position in the coordinates of the whole map (bp).
  bool searchable = true;   ///< Write the name as invisible text.
  unsigned point = 0;       ///< Number of the destination if it isn't a station.
  unsigned bookmarks = TT_PDFBOOKMARK_NONE;  ///< Groups where it is listed.
  std::string text,   ///< Text of the bookmark.
    station;          ///< Destination of the nearest station for a point.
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

  /// The place has its own destination and bookmark, i.e. it isn't listed together with a station.
  bool is_separate(const destination & d) const;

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

  /// Write outline entries.
  void write_bookmarks(std::ostream & out, int lang) const;

  /// Write the font definition.
  void write_resources(std::ostream & out) const;

};

/// Content of a PDF string, protected from both PDF and TeX.
std::string thpdfnames_string(const std::string & str);

/// Text without formatting keywords (<br>, <it>, <size:...>, ...)
std::string thpdfnames_plain_text(const std::string & str);

/**
 * Collects the names from scraps.
 */

class thpdfnames_collector {

  const class thlayout * layout;
  std::map<unsigned long, std::vector<unsigned long>> equates;  // uid -> stations

  void add_station(std::vector<thpdfname> & dest, unsigned long id, double x, double y) const;

  public:

  explicit thpdfnames_collector(const class thlayout * l);

  /// Names from the scrap, shift is the position of the scrap origin in the map.
  std::vector<thpdfname> get_names(class thscrap * scrap, const class thexpmapmpxs * out,
    double shift_x, double shift_y) const;

};

#endif
