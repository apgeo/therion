/**
 * @file thsvxctrl.cxx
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
 
#include "thsvxctrl.h"
#include "thdatabase.h"
#include "thdataleg.h"
#include "thtmpdir.h"
#include "thdata.h"
#include "thexception.h"
#include "thinfnan.h"
#include "thinit.h"
#include "thconfig.h"
#include "thsurvey.h"
#include "thcsdata.h"
#include "thlogfile.h"
#include "therion.h"
#include "thlog.h"
#include "thparse.h"
#include "img.h"

#include <cstring>
#include <filesystem>
#include <format>
#include <algorithm>
#include <cmath>
#include <math.h>
#include <string>
#include <fstream>

bool thsvx_is_station_name(std::string_view name) noexcept
{
  if (name.empty())
    return false;
  for (const char c : name) {
    const bool ok = ((c >= '0') && (c <= '9')) || ((c >= 'A') && (c <= 'Z')) || ((c >= 'a') && (c <= 'z')) ||
      (c == '_') || (thsvx_extra_name_chars.find(c) != std::string_view::npos);
    if (!ok)
      return false;
  }
  return true;
}


std::string thsvx_replacement_name(std::string_view name, unsigned long id)
{
  std::string res;
  for (const char c : name)
    res += thsvx_is_station_name({&c, 1}) ? c : '_';
  return std::format("{}~{}", res, id);
}


thsvxctrl::thsvxctrl()
{
  this->pdl.clear();
  this->svxf_ln = 1;
}


thsvxctrl::~thsvxctrl()
{
}


void thsvxctrl::write_double(double dd)
{
  if (thisnan(dd)) {
    fprintf(this->svxf,"\t-");
    return;
  }
  switch (thisinf(dd)) {
    case -1:
      fprintf(this->svxf,"\tdown");
      break;
    case 1:
      fprintf(this->svxf,"\tup");
      break;
    default:
      fprintf(this->svxf,"\t%f",dd);
      break;
  }
}



void thsvxctrl::write_survey_leg(thdataleg * legp)
{
  // first let's check infer
  if (this->pdl.infer_plumbs != legp->infer_plumbs) {
    fprintf(this->svxf,"*infer plumbs %s\n",(legp->infer_plumbs ? "on" : "off"));
    this->svxf_ln++;
  }
  if (this->pdl.infer_equates != legp->infer_equates) {
    fprintf(this->svxf,"*infer equates %s\n",(legp->infer_equates ? "on" : "off"));
    this->svxf_ln++;
  }
    
  // let's check standard deviations
  if (
      (((!thisnan(this->pdl.length_sd)) || (!thisnan(legp->length_sd))) &&
      (this->pdl.length_sd != legp->length_sd))
      ||
//      (((!thisnan(this->pdl.counter_sd)) || (!thisnan(legp->counter_sd))) &&
//      (this->pdl.counter_sd != legp->counter_sd)) 
//      ||
      (((!thisnan(this->pdl.depth_sd)) || (!thisnan(legp->depth_sd))) &&
      (this->pdl.depth_sd != legp->depth_sd)) 
      ||
      (((!thisnan(this->pdl.bearing_sd)) || (!thisnan(legp->bearing_sd))) &&
      (this->pdl.bearing_sd != legp->bearing_sd)) 
      ||
      (((!thisnan(this->pdl.gradient_sd)) || (!thisnan(legp->gradient_sd))) &&
      (this->pdl.gradient_sd != legp->gradient_sd)) 
      ||
      (((!thisnan(this->pdl.dx_sd)) || (!thisnan(legp->dx_sd))) &&
      (this->pdl.dx_sd != legp->dx_sd)) 
      ||
      (((!thisnan(this->pdl.dy_sd)) || (!thisnan(legp->dy_sd))) &&
      (this->pdl.dy_sd != legp->dy_sd)) 
      ||
      (((!thisnan(this->pdl.dz_sd)) || (!thisnan(legp->dz_sd))) &&
      (this->pdl.dz_sd != legp->dz_sd))
      ) {
      fprintf(this->svxf,"*sd default\n");
      this->svxf_ln++;
      if (!(thisnan(legp->length_sd))) {
        fprintf(this->svxf,"*sd tape %f metres\n", legp->length_sd);
        this->svxf_ln++;
      }        
//      if (!(thisnan(legp->counter_sd))) {
//        fprintf(this->svxf,"*sd counter %f metres\n", legp->counter_sd);
//        this->svxf_ln++;
//      }
      if (!(thisnan(legp->depth_sd))) {
        fprintf(this->svxf,"*sd depth %f metres\n", legp->depth_sd);
        this->svxf_ln++;
      }        
      if (!(thisnan(legp->bearing_sd))) {
        fprintf(this->svxf,"*sd compass %f degrees\n", legp->bearing_sd);
        this->svxf_ln++;
      } 
      if (!(thisnan(legp->gradient_sd))) {
        fprintf(this->svxf,"*sd clino %f degrees\n", legp->gradient_sd);
        this->svxf_ln++;
      }
      if (!(thisnan(legp->dx_sd))) {
        fprintf(this->svxf,"*sd dx %f metres\n", legp->dx_sd);
        this->svxf_ln++;
      }                
      if (!(thisnan(legp->dy_sd))) {
        fprintf(this->svxf,"*sd dy %f metres\n", legp->dy_sd);
        this->svxf_ln++;
      }
      if (!(thisnan(legp->dz_sd))) {
        fprintf(this->svxf,"*sd dz %f metres\n", legp->dz_sd);
        this->svxf_ln++;
      }
   }
   
  if (this->pdl.data_type != legp->data_type) {
    switch (legp->data_type) {
      case TT_DATATYPE_NORMAL:
        fprintf(this->svxf,"*data\tnormal\tfrom\tto\ttape\tcompass\tclino\n");
        this->svxf_ln++;
        break;
      case TT_DATATYPE_DIVING:
        fprintf(this->svxf,"*data\tdiving");
      	[[fallthrough]];
      case TT_DATATYPE_CYLPOLAR:
        if (legp->data_type != TT_DATATYPE_DIVING)
          fprintf(this->svxf,"*data\tcylpolar");
        fprintf(this->svxf,"\tfrom\tto\ttape\tcompass\tdepthchange\n");
        this->svxf_ln++;
        break;
      case TT_DATATYPE_CARTESIAN:
        fprintf(this->svxf,"*data\tcartesian\tfrom\tto\tnorthing\teasting\taltitude\n");
        this->svxf_ln++;
        break;
      case TT_DATATYPE_NOSURVEY:
        fprintf(this->svxf,"*data\tnosurvey\tfrom\tto\n");
        this->svxf_ln++;
        break;
    }
  }

  double leggridmc;
  leggridmc = 0.0;
  if (legp->gridcs != TTCS_LOCAL) {
    if (legp->gridcs != this->lastleggridmccs) {
      if (legp->gridcs == thcfg.outcs) {
        this->lastleggridmc = this->meridian_convergence;
      } else {
        this->lastleggridmc = thcfg.get_cs_convergence(legp->gridcs);
      }
      this->lastleggridmccs = legp->gridcs;
    }
    leggridmc = this->lastleggridmc;
  }


  // recalculate declination if necessary
  double legp_bearing = legp->bearing;
  double legp_dx = legp->dx;
  double legp_dy = legp->dy;
  double legp_declin = (this->meridian_convergence - leggridmc + (!thisnan(legp->declination) ? legp->declination : legp->implicit_declination));
  if (legp_declin != 0.0) {
    switch (legp->data_type) {
      case TT_DATATYPE_NORMAL:
      case TT_DATATYPE_DIVING:
      case TT_DATATYPE_CYLPOLAR:
        if (!thisnan(legp_bearing)) {
          legp_bearing += legp_declin;
          if (legp_bearing >= 360.0)
            legp_bearing -= 360.0;
          if (legp_bearing < 0.0)
            legp_bearing += 360.0;
        }
        break;
      case TT_DATATYPE_CARTESIAN:
        double cosdecl = cos(legp_declin/180*THPI), 
          sindecl = sin(legp_declin/180*THPI);
        legp_dx = (cosdecl * legp->dx) + (sindecl * legp->dy);
        legp_dy = (cosdecl * legp->dy) - (sindecl * legp->dx);
        break;
    }
  }
  
  if (thsvx_flags_changed(legp->flags, this->pdl.flags)) {
    fprintf(this->svxf,"*flags");
    if ((legp->flags & TT_LEGFLAG_DUPLICATE) == TT_LEGFLAG_NONE) fprintf(this->svxf," not");
    fprintf(this->svxf," duplicate");
    if ((legp->flags & TT_LEGFLAG_SURFACE) == TT_LEGFLAG_NONE) fprintf(this->svxf," not");
    fprintf(this->svxf," surface");
    if ((legp->flags & TT_LEGFLAG_SPLAY) == TT_LEGFLAG_NONE) fprintf(this->svxf," not");
    fprintf(this->svxf," splay");
    fprintf(this->svxf,"\n");
    this->svxf_ln++;
  }

  this->surveyed_ids.insert(this->surveyed_ids.end(), {legp->from.id, legp->to.id});

  // now print the data
  // first stations
  if (legp->direction)
    fprintf(this->svxf, "\t%s\t%s", this->station_name(legp->from.id), this->station_name(legp->to.id));
  else
    fprintf(this->svxf, "\t%s\t%s", this->station_name(legp->to.id), this->station_name(legp->from.id));

  // then data
  switch (legp->data_type) {
    case TT_DATATYPE_NORMAL:
      this->write_double(legp->length);
      if (legp->infer_plumbs && 
          ((legp->gradient == 90.0) || (legp->gradient == -90.0)) &&
          (!thisnan(legp_bearing)))
        fprintf(this->svxf,"\t-");
      else
        this->write_double(legp_bearing);
      this->write_double(legp->gradient);
      break;
    case TT_DATATYPE_DIVING:
    case TT_DATATYPE_CYLPOLAR:
      this->write_double(legp->length);
      this->write_double(legp_bearing);
      if (!thisnan(legp->depthchange))
        this->write_double(legp->depthchange);
      else
        this->write_double(legp->todepth - legp->fromdepth);
      break;
    case TT_DATATYPE_CARTESIAN:
      this->write_double(legp_dy);
      this->write_double(legp_dx);
      this->write_double(legp->dz);
      break;
  }
  this->src_map[this->svxf_ln] = &(legp->srcf);
  fprintf(this->svxf, "\n");
  this->svxf_ln++;
  this->pdl = *legp;

  // cavern averages consecutive readings of the same leg
  if ((legp->data_type != TT_DATATYPE_NOSURVEY) && (legp->from.id != legp->to.id)) {
    const thdataleg * last = this->last_leg;
    if ((last != nullptr) &&
        ((last->direction ? last->from.id : last->to.id) == (legp->direction ? legp->from.id : legp->to.id)) &&
        ((last->direction ? last->to.id : last->from.id) == (legp->direction ? legp->to.id : legp->from.id))) {
      if (this->repeated_legs.count(last) == 0) {
        this->repeated_legs[last] = this->readings.size();
        this->readings.push_back({this->last_leg});
      }
      this->repeated_legs[legp] = this->readings.size() - 1;
      this->readings.back().push_back(legp);
    }
    this->last_leg = legp;
  }
}

void thsvxctrl::write_survey_fix(thdatafix * fixp)
{
  if (!(thisnan(fixp->x))) {
    this->surveyed_ids.push_back(fixp->station.id);
    fprintf(this->svxf,"*fix\t%s\t%f\t%f\t%f",this->station_name(fixp->station.id),
      fixp->x,fixp->y,fixp->z);
    if (!(thisnan(fixp->sdx))) {
      this->last_leg = nullptr;
      fprintf(this->svxf,"\t%f\t%f\t%f",fixp->sdx,fixp->sdy,fixp->sdz);
      if (!(thisnan(fixp->cxy)))
        fprintf(this->svxf,"\t%f\t%f\t%f",fixp->cxy,fixp->cyz,fixp->cxz);
    }
    this->src_map[this->svxf_ln] = &(fixp->srcf);
    fprintf(this->svxf,"\n");
    this->svxf_ln++;
  }
}

const char * thsvxctrl::station_name(unsigned long id) const
{
  return this->station_names[id - 1].c_str();
}


void thsvxctrl::name_stations(class thdatabase * dbp)
{
  const auto & station_vec = dbp->db1d.station_vec;

  this->station_names.clear();
  this->station_ids.clear();
  for (size_t i = 0; i < station_vec.size(); i++) {
    const auto & st = station_vec[i];
    const unsigned long id = (unsigned long)(i + 1);
    std::string survey = st.survey->get_reverse_full_name();
    // import of a .3d file can create surveys with any name
    bool survey_ok = true;
    for (size_t pos = 0; !survey.empty() && survey_ok && (pos != std::string::npos); ) {
      const auto dot = survey.find('.', pos);
      survey_ok = thsvx_is_station_name(std::string_view(survey).substr(pos, dot == std::string::npos ? dot : dot - pos));
      pos = (dot == std::string::npos) ? dot : dot + 1;
    }
    // a replacement name is unique, it does not need the survey
    if (!survey_ok)
      survey.clear();
    if (!survey.empty())
      survey += ".";

    std::string name = survey + st.name;
    if (!survey_ok || (st.temps != TT_TEMPSTATION_NONE) || !thsvx_is_station_name(st.name) ||
        (this->station_ids.count(name) > 0))
      name = survey + thsvx_replacement_name(st.temps != TT_TEMPSTATION_NONE ? "splay" : st.name, id);
    this->station_ids[name] = id;
    this->station_names.push_back(name);
  }
}


/// Where to find the output and input of cavern after an error.
static std::string thsvx_error_hint()
{
  std::string res;
  if (get_thlogfile().get_logging())
    res = std::format("see output of cavern in {}, ", get_thlogfile().get_file_name());
  if (thtmp.get_delete())
    return res + "use option -d to keep its input data.svx";
  return res + std::format("its input is {}", thtmp.get_file_name("data.svx"));
}


void thsvxctrl::process_survey_data(class thdatabase * dbp)
{
#ifdef THDEBUG
    thprint("\n\nprocessing survey data\n");
#else
    thprint("processing survey data ... ");
    thtext_inline = true;
#endif 
  // first check if any survey data
  if (dbp->db1d.station_vec.size() == 0) {
#ifdef THDEBUG
    thprint("no survey data\n");
#else
    thprint("no data.\n");
    thtext_inline = false;
#endif 
    return;
  }
    
  // first create survex file
#ifdef THDEBUG
#else
//   thprint("writing ... ");
#endif
  const char * svxfn = thtmp.get_file_name("data.svx");
  this->svxf = fopen(svxfn,"w");
  if (svxf == NULL)
    throw thexception(std::format("can't open survex file for output -- {}", svxfn));

  this->meridian_convergence = thcfg.get_outcs_convergence();
  this->lastleggridmccs = TTCS_LOCAL;
  this->lastleggridmc = 0.0;


  fprintf(this->svxf,"*units declination clino compass degrees\n");
  fprintf(this->svxf,"*units tape depth counter northing easting altitude metres\n");
  fprintf(this->svxf,"*infer plumbs off\n");
  fprintf(this->svxf,"*infer equates off\n");
  // use the names of stations as they are
  fprintf(this->svxf,"*case preserve\n");
  fprintf(this->svxf,"*set names _%s~\n", std::string(thsvx_extra_name_chars).c_str());
  this->svxf_ln += 6;
  this->name_stations(dbp);
  
  // write data to file
  thdb_object_list_type::iterator obi = dbp->object_list.begin();
  thdataleg_list::iterator lei;
  thdatafix_list::iterator fii;
  //thdatass_list::iterator ssi;
  thdataequate_list::iterator eqi;
  thdata * dp;
  //thdataobject * cx1, * cx2;
  //thdb1ds * tmps;
  
  while (obi != dbp->object_list.end()) {
  
    if ((*obi)->get_class_id() == TT_DATA_CMD) {
      
      dp = dynamic_cast<thdata*>(obi->get());
      
      // scan data shots
      lei = dp->leg_list.begin();
      while(lei != dp->leg_list.end()) {
        if (lei->is_valid)
          this->write_survey_leg(&(*lei));
        lei++;
      }
          
      // scan data fixes
      fii = dp->fix_list.begin();
      while(fii != dp->fix_list.end()) {
        //tmps = &(dbp->db1d.station_vec[fii->station.id - 1]);
        //cx1 = tmps->fixcontext;
        //cx2 = fii->srcf.context;
        //if (((cx1 == NULL) && (cx2 == NULL)) || ((cx1 != NULL) && (cx2 != NULL) && (cx1->id == cx2->id))) {
          this->write_survey_fix(&(*fii));
        //}
        fii++;
      }
  
      // export data equates
      int last_e = 0;
      for(eqi = dp->equate_list.begin(); eqi != dp->equate_list.end(); eqi++) {
        if (last_e != eqi->eqid) {
          if (last_e > 0) {
            fprintf(this->svxf,"\n");
            this->svxf_ln++;
          }
          fprintf(this->svxf,"*equate");
          this->last_leg = nullptr;
          this->src_map[this->svxf_ln] = &(eqi->srcf);
          last_e = eqi->eqid;
        }
        fprintf(this->svxf,"\t%s",this->station_name(eqi->station.id));
      }
      if (last_e > 0) {
        fprintf(this->svxf,"\n");        
        this->svxf_ln++;
      }
        
    }
    obi++;
  }
  
  fclose(svxf);
  
  // run survex
  std::string svxcom;
  int retcode;
  svxcom = "\"";
  svxcom += thini.get_path_cavern();
  svxcom += "\" --quiet --log --output=";
  svxcom += thtmp.get_dir_name();
  svxcom += " ";
  svxcom += svxfn;
  
#ifdef THDEBUG
  thprint("running cavern\n");
#else
//    thprint("processing ... ");
#endif
  // the temporary directory may contain files of the previous run
  for (const char * fn : {"data.log", "data.err", "data.3d"}) {
    std::error_code ec;
    std::filesystem::remove(thtmp.get_file_name(fn), ec);
  }
  retcode = system(svxcom.c_str());

  if (!std::filesystem::exists(thtmp.get_file_name("data.log")))
    throw thexception(std::format("no output from cavern, is Survex installed? -- {}", thini.get_path_cavern()));

  this->transcript_log_file(dbp, thtmp.get_file_name("data.log"));

  if (retcode != EXIT_SUCCESS)
    throw thexception(std::format("cavern exit code -- {} -- {}", retcode, thsvx_error_hint()));


  // read coordinates from 3D file
  img_point imgpt = {};
  int result;
  std::vector<std::pair<unsigned long, std::array<double, 3>>> new_positions;
  const auto & station_vec = dbp->db1d.station_vec;
  std::vector<bool> returned(station_vec.size(), false);
  thsvx_traverse svxt;
  std::vector<thsvx_traverse> traverses;
  img* pimg = img_open(thtmp.get_file_name("data.3d"));
  if (pimg == NULL)
    throw thexception(std::format("can't open cavern output -- {}", thsvx_error_hint()));
  do {
    result = img_read_item(pimg, &imgpt);
    const std::array<double, 3> point = {imgpt.x, imgpt.y, imgpt.z};
    switch (result) {
      case img_MOVE:
        svxt.points = {point};
        break;
      case img_LINE:
        svxt.points.push_back(point);
        break;
      case img_ERROR_INFO:
        svxt.length = pimg->length;
        svxt.E = pimg->E;
        svxt.H = pimg->H;
        svxt.V = pimg->V;
        traverses.push_back(svxt);
        break;
      case img_LABEL:
        if (const auto id = this->station_ids.find(pimg->label); id != this->station_ids.end()) {
          new_positions.push_back({id->second, point});
          returned[id->second - 1] = true;
        }
        break;
      case img_BAD:
        img_close(pimg);
        throw thexception(std::format("error reading cavern output -- {}", thsvx_error_hint()));
        break;
    }
  } while (result != img_STOP);
  img_close(pimg);

  // Do not mix positions from cavern with those from Therion's loop closure.
  // cavern omits only equated stations without any shot or fix.
  std::set<unsigned long> surveyed;  // equated stations have the same uid
  for (const unsigned long id : this->surveyed_ids)
    surveyed.insert(station_vec[id - 1].uid);
  size_t missing = 0, first_missing = 0;
  for (size_t i = 0; i < station_vec.size(); i++) {
    if (!returned[i] && (surveyed.count(station_vec[i].uid) > 0)) {
      if (missing == 0)
        first_missing = i;
      missing++;
    }
  }
  if (missing > 0)
    throw thexception(std::format("{} station(s) missing in cavern output, the first one is {}@{} -- {}", missing,
      station_vec[first_missing].name, station_vec[first_missing].survey->get_full_name(), thsvx_error_hint()));
  for (const auto & [id, point] : new_positions) {
    thdb1ds * stp = &(dbp->db1d.station_vec[id - 1]);
    stp->x = point[0];
    stp->y = point[1];
    stp->z = point[2];
    this->stations[point].insert(stp->uid);
    this->positions[stp->uid] = point;
  }
  std::stable_sort(traverses.begin(), traverses.end(), [](const auto & a, const auto & b) { return a.E < b.E; });
  for (const auto & t : traverses)
    this->load_traverse(dbp, t);

    
//  svxcom = "\"";
//   svxcom += thini.get_path_3dtopos();
//   svxcom += "\" ";
//   svxcom += thtmp.get_file_name("data.3d");
//   svxcom += " ";
//   svxcom += thtmp.get_file_name("data.pos");
// 
// #ifdef THDEBUG
//   thprint("running 3dtopos\n");
// #endif
//   retcode = system(svxcom.c_str());
// 
//   if (retcode != EXIT_SUCCESS)
//     ththrow("3dtopos exit code -- %d", retcode);
// 
// // Let's copy results and log-file to working directory
// // #ifdef THWIN32
// //   svxcom = "copy ";
// // #else
// //   svxcom = "cp ";
// // #endif
// //   svxcom += thtmp.get_file_name("data.*");
// //   svxcom += " ";
// //   svxcom += wdir.c_str();
// // #ifdef THDEBUG
// //   thprint("copying results\n");
// // #endif
// // 
// //   retcode = system(svxcom.c_str());
// // 
// //   if (retcode != EXIT_SUCCESS)
// //     ththrow("cp exit code -- %d", retcode);
//   
//   
// #ifdef THDEBUG
// #else
// //    thprint("reading ... ");
// #endif 
//   // import survex export
//   std::ifstream posf;
//   thdb1ds * stp;
//   double sx, sy, sz;
//   unsigned long ss;
//   size_t lnsize = 4096, pix = 0, ppx = 0, clns;
//   svxcom.resize(lnsize);
//   char * lnbuff = svxcom.data(),
//     * p[4], * cps = lnbuff;
//   posf.open(thtmp.get_file_name("data.pos"));
//   if (!posf.is_open())
//     ththrow("can't open survex output");
//   while (!posf.eof()) {
//     posf.getline(lnbuff, lnsize);
//     clns = strlen(lnbuff);
//     ppx = 0;
//     pix = 0;
//     cps = lnbuff;
//     bool scan_num = true;
//     while ((pix < clns) && (ppx < 4)) {
//       if (scan_num && 
//           (((((unsigned char) *cps) > 47) && 
//           (((unsigned char) *cps) < 58)) || (*cps == 46) || 
//           (*cps == 45) || (*cps == 43))) {
//         p[ppx] = cps;
//         ppx++;
//         scan_num = false;
//       }
//       if (((unsigned char)*cps) < 33)
//         scan_num = true;
//       if ((*cps == ',') || (((unsigned char)*cps) < 33))
//         *cps = 0;
//       cps++;
//       pix++;
//     }
//     if (ppx == 4) {
//       if (sscanf(p[0],"%lf",&sx) == 0)
//         ppx = 0;
//       if (sscanf(p[1],"%lf",&sy) == 0)
//         ppx = 0;
//       if (sscanf(p[2],"%lf",&sz) == 0)
//         ppx = 0;
//       if (sscanf(p[3],"%lu",&ss) == 0)
//         ppx = 0;
//       // if inport OK, write coordinates into database
//       if (ppx == 4) {
//         stp = & (dbp->db1d.station_vec[ss-1]);
//         stp->x = sx;
//         stp->y = sy;
//         stp->z = sz;
//       }
//     }
//   }
//   posf.close();
// 

#ifdef THDEBUG
#else
    thprint("done\n");
    thtext_inline = false;
#endif 
  thlog("loop closure: Survex\n");

//  FILE * ptsf;
//  ptsf = fopen("data.pts","w");  
//  if (ptsf == NULL)
//    ththrow("can't open data.pts for output");
//  unsigned int sid, lsid;
//  lsid = dbp->db1d.station_vec.size();
//  for (sid = 0; sid < lsid; sid++) {
//    stp = & (dbp->db1d.station_vec[sid]);
//    fprintf(ptsf,"%6d -> %s@%s\n",sid+1,stp->name,stp->survey->get_full_name());
//  }
//  fclose(ptsf);

}


enum {THSVXLOGNUM_NONE, THSVXLOGNUM_LINE, THSVXLOGNUM_STATION};

void thsvxctrl::transcript_log_file(class thdatabase * dbp, const char * lfnm)
{
  std::string tsbuff;
  thdb1ds * stp;
  std::string lnbuff;
  std::string numbuff;
  unsigned long lnum = 0;
  thlog("\n####################### cavern log file ########################\n");
  std::ifstream clf(lfnm);
  if (!(clf.is_open()))
    throw thexception("can't open cavern log file for input");
  // let's read line by line and print to log file
  size_t chidx, nchs;
  const char * chch;
  bool onnum, ondig, fonline;
  long csn;
  size_t lsid;
  lsid = dbp->db1d.station_vec.size();
  while (!(clf.eof())) {
    lnum++;
    std::getline(clf, lnbuff);
    thlog(std::format("{:2}> {}\n",lnum,lnbuff));
    // let's scan the line
    chch = lnbuff.c_str();
    nchs = strlen(chch);
    onnum = false;
    fonline = true;
    csn = 0;
    chidx = 0;
    const char * start_ch = NULL; //, * test_ch;
    int num_type;
    thsvxctrl_src_maptype::iterator srcmi;
    const auto prev_char_is = [&lnbuff, &start_ch](const char c) { return (start_ch - 1) >= lnbuff.c_str() && start_ch[-1] == c; };
    const auto follows_file_name = [&lnbuff, &start_ch]() { return std::string_view(lnbuff.c_str(), start_ch).ends_with(".svx:"); };
//    if (*lnbuff == 13) lnbuff++;
//    if (strncmp(lnbuff,"There were",10) == 0)
//      chidx = 2049;
//    else if (strncmp(lnbuff,"There are",9) == 0)
//      chidx = 2049;
//    else if (strncmp(lnbuff,"Survey has",10) == 0)
//      chidx = 2049;
//    else if (strncmp(lnbuff,"Survey contains",15) == 0)
//      chidx = 2049;
//    else if (nchs > 6) {
//      if (strcmp(&(lnbuff[nchs-6]),"nodes.") == 0)
//        chidx = 2049;
//      else if (strcmp(&(lnbuff[nchs-5]),"node.") == 0)
//        chidx = 2049;
//    }
    while ((chidx <= nchs) && (chidx <= 2048)) {
    
      if ((chidx < nchs) && (chidx < 2048) &&
          (((unsigned char) *chch) > 47) && (((unsigned char) *chch) < 58)) {
        if (!onnum)
          start_ch = chch;
        ondig = true;
        onnum = true;
      }
      else
        ondig = false;
        
      if (onnum) {
        if (ondig) {
          csn *= 10;
          csn += ((unsigned char) *chch) - 48;
        }
        else {
          num_type = THSVXLOGNUM_STATION;
          if ((chidx > 0) && (chidx <= nchs)) {
            if (prev_char_is(':') && (*chch == ':'))
              num_type = follows_file_name() ? THSVXLOGNUM_LINE : THSVXLOGNUM_NONE;
          }
          // stations have their names, except of those with ~id
          if ((num_type == THSVXLOGNUM_STATION) && !prev_char_is('~'))
            num_type = THSVXLOGNUM_NONE;
      
          switch (num_type) {
            case THSVXLOGNUM_LINE:
              srcmi = this->src_map.find((unsigned long)csn);
              if (srcmi != this->src_map.end()) {
                if (!fonline) {
                  fonline = true;
                  tsbuff.append("\n");
                }
                numbuff = std::format("{:2d}> input:{} -- {} [{}]\n",lnum,csn,srcmi->second->name,srcmi->second->line);
                tsbuff.append(numbuff.c_str());
              }
              break;
            case THSVXLOGNUM_STATION:
              csn--;
              if ((csn >= 0) && (csn < long(lsid))) {
                if (fonline) {
                  numbuff = std::format("{:2d}> ",lnum);
                  tsbuff.append(numbuff.c_str());
                  fonline = false;
                }
                else {
                  tsbuff.append(" -- ");
                }
                numbuff = std::format("{} : ",(csn+1));
                stp = & (dbp->db1d.station_vec[(unsigned int)csn]);
                tsbuff.append(numbuff.c_str());
                tsbuff.append(stp->name);
                tsbuff.append("@");
                tsbuff.append(stp->survey->get_full_name());
              }
              break;
            default:
              break;
          } // end of switch
          onnum = false;
          csn = 0;
        }
      }
      
      chch++;
      chidx++;
    }
    
    if (!fonline)
        tsbuff.append("\n");

  }
  clf.close();
  thlog(std::format("######################### transcription ########################\n{}",tsbuff.c_str()));
  thlog("#################### end of cavern log file ####################\n");
}

/**
 * Length and misclosure of a leg, cavern averages all its readings.
 */

struct thsvxctrl_leg_error {
  double length = 0.0, E = 0.0;
  thsvxctrl_leg_error() = default;
  thsvxctrl_leg_error(const thdb1d_station_vec_type & station_vec, const std::vector<thdataleg *> & readings)
  {
    const thdb1ds & from = station_vec[readings[0]->from.id - 1], & to = station_vec[readings[0]->to.id - 1];
    const double n = double(readings.size());
    double dx = 0.0, dy = 0.0, dz = 0.0, var_x = 0.0, var_y = 0.0, var_z = 0.0;
    for (const thdataleg * leg : readings) {
      dx += leg->total_dx / n;
      dy += leg->total_dy / n;
      dz += leg->total_dz / n;
      var_x += leg->total_sdx / n;
      var_y += leg->total_sdy / n;
      var_z += leg->total_sdz / n;
    }
    this->length = std::hypot(dx, dy, dz);
    this->E = thdb1d_misclosure(to.x - from.x - dx, to.y - from.y - dy, to.z - from.z - dz, var_x, var_y, var_z).E;
  }
};


void thsvxctrl::load_traverse(class thdatabase * dbp, const thsvx_traverse & svxt)
{
  thdb1d & db1d = dbp->db1d;
  thdb1d_traverse * t = NULL;

  for (size_t i = 1; i < svxt.points.size(); i++) {
    const auto to = this->stations.find(svxt.points[i]);
    if (to == this->stations.end())
      continue;
    // A traverse can start in a fixed point with standard deviations, which is
    // not the position of its station. The closest one is used then.
    const auto & from = svxt.points[i - 1];
    const bool any_from = (i == 1) && (this->stations.count(from) == 0);

    // A leg is only in one traverse, so those already assigned are skipped. If
    // there is still a choice of legs between the same points, each of them is a
    // traverse. Take the one with the length of this traverse. Traverses come
    // sorted by misclosure, so of legs with the same length take the one with
    // the smallest misclosure.
    thdb1d_loop_leg l;
    std::vector<thdataleg *> l_readings;
    double l_dist = 0.0, l_err = 0.0;
    bool l_length = false;
    for (const unsigned long uid : to->second) {
      for (const thdb1d_tree_arrow * ca = db1d.tree_nodes[uid - 1].first_arrow; ca != NULL; ca = ca->next_arrow) {
        thdataleg * leg = ca->leg->leg;
        const auto pos = this->positions.find(ca->end_node->uid);
        if ((leg->traverse != NULL) || (leg->data_type == TT_DATATYPE_NOSURVEY) || (pos == this->positions.end()))
          continue;
        const double dist = std::hypot(pos->second[0] - from[0], pos->second[1] - from[1], pos->second[2] - from[2]);
        if ((dist > 0.0) && !any_from)
          continue;
        std::vector<thdataleg *> leg_readings = {leg};
        const auto rep = this->repeated_legs.find(leg);
        if (rep != this->repeated_legs.end())
          leg_readings = this->readings[rep->second];
        const thsvxctrl_leg_error err(db1d.station_vec, leg_readings);
        const bool length = std::fabs(err.length - svxt.length) < 0.006; // it is rounded to 0.01
        if ((l.leg == NULL) || (dist < l_dist) || ((dist == l_dist) &&
            ((length && !l_length) || ((length == l_length) && (err.E < l_err))))) {
          l.leg = leg;
          l.reverse = (db1d.station_vec[leg->from.id - 1].uid == uid);
          l_readings = leg_readings;
          l_dist = dist;
          l_err = err.E;
          l_length = length;
        }
      }
    }
    if (l.leg == NULL)
      continue;

    if (t == NULL) {
      t = &(*db1d.traverse_list.insert(db1d.traverse_list.end(), thdb1d_traverse{}));
      t->id = db1d.traverse_list.size();
      t->from = &(db1d.station_vec[(l.reverse ? l.leg->to.id : l.leg->from.id) - 1]);
      t->src_length = svxt.length;
      t->E = svxt.E;
      t->H = svxt.H;
      t->V = svxt.V;
    }
    l.prev_leg = t->last_leg;
    thdb1d_loop_leg * cl = &(*db1d.loop_leg_list.insert(db1d.loop_leg_list.end(), l));
    if (t->last_leg == NULL)
      t->first_leg = cl;
    else
      t->last_leg->next_leg = cl;
    t->last_leg = cl;
    t->nlegs++;
    t->to = &(db1d.station_vec[(l.reverse ? l.leg->from.id : l.leg->to.id) - 1]);
    for (thdataleg * leg : l_readings)
      leg->traverse = t;
  }
}
