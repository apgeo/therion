/**
 * @file thsvxctrl.h
 * Survex controller.
 */
  
/* Copyright (C) 2000 Stacho Mudrak
 * 
 * $Date: $
 * $RCSfile: $
 * $Revision: $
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
 
#ifndef thsvxctrl_h
#define thsvxctrl_h

#include <stdio.h>
#include "thdataleg.h"
#include "thobjectsrc.h"
#include <array>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>


typedef std::map < unsigned long, thobjectsrc * > thsvxctrl_src_maptype;  ///< Source map type.


/**
 * Does a change of leg flags require a new *flags line in the .svx file?
 *
 * Only the flags Survex understands are written, so a flag it knows nothing
 * about -- approximate, artificial -- must not break the block.
 */

constexpr bool thsvx_flags_changed(int lhs, int rhs) noexcept
{
  constexpr int known =
    TT_LEGFLAG_SURFACE | TT_LEGFLAG_DUPLICATE | TT_LEGFLAG_SPLAY;
  return (lhs & known) != (rhs & known);
}


/// Allowed in names besides letters, digits and _, the rest has a meaning in .svx files.
constexpr std::string_view thsvx_extra_name_chars = "-/+'";


/**
 * Can this name of a station or survey be used in the .svx file?
 */

bool thsvx_is_station_name(std::string_view name) noexcept;


/**
 * Unique name of a station which can not have its own name in the .svx file.
 *
 * It ends with ~id, no name in Therion contains this character.
 */

std::string thsvx_replacement_name(std::string_view name, unsigned long id);


/**
 * Traverse with its misclosure from the .3d file of cavern.
 */

struct thsvx_traverse {
  std::vector<std::array<double, 3>> points;
  double length = 0.0, E = 0.0, H = 0.0, V = 0.0;
};


/**
 * Survex controller.
 */
 
class thsvxctrl {

  thdataleg pdl;

  double meridian_convergence = 0.0, lastleggridmc = 0.0;
  int lastleggridmccs = 0;
  
  unsigned long svxf_ln;
  thsvxctrl_src_maptype src_map;
  
  FILE * svxf = nullptr;

  thdataleg * last_leg = nullptr;  ///< Last leg that cavern can average with the next one.
  std::vector<std::vector<thdataleg *>> readings;  ///< Legs averaged by cavern.
  std::map<const thdataleg *, size_t> repeated_legs;  ///< Index of the leg in readings.

  std::map<std::array<double, 3>, std::set<unsigned long>> stations;  ///< Station uids by position in the .3d file.
  std::map<unsigned long, std::array<double, 3>> positions;  ///< Position by station uid.
  
  std::vector<std::string> station_names;  ///< Names of stations in the .svx file.
  std::unordered_map<std::string, unsigned long> station_ids;  ///< Station id by its name in the .svx file.

  std::vector<unsigned long> surveyed_ids;  ///< Stations of shots and fixes in the .svx file.

  const char * station_name(unsigned long id) const;

  void name_stations(class thdatabase * dbp);

  void write_survey_leg(thdataleg * legp);
  
  void write_survey_fix(thdatafix * fixp);

  void write_double(double dd);
  
  void transcript_log_file(class thdatabase * dbp, const char * lfnm);

  void load_traverse(class thdatabase * dbp, const thsvx_traverse & svxt);

  public:  
  
  /**
   * Standard constructor.
   */
  
  thsvxctrl();
  
  
  /**
   * Destructor.
   */
  
  ~thsvxctrl();
  
  
  /**
   * Process survey data in given database.
   */
   
  void process_survey_data(class thdatabase * dbp);
  
};


#endif


