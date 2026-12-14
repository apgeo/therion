/**
 * @file thexpgeojson.cxx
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

#include "thexpgeojson.h"
#include "thexpmodel.h"
#include "thexpmap.h"
#include "thexpuni.h"
#include "thdatabase.h"
#include "thdb1d.h"
#include "thdb2d.h"
#include "thdb2dmi.h"
#include "thdb2dxm.h"
#include "thdb2dxs.h"
#include "thmap.h"
#include "thscrap.h"
#include "thpoint.h"
#include "thline.h"
#include "tharea.h"
#include "thsurvey.h"
#include "thconfig.h"
#include "thcsdata.h"
#include "thproj.h"
#include "thlayout.h"
#include "thparse.h"
#include "thobjectname.h"
#include "therion.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <set>


std::string thgeojson_string(std::string_view text)
{
  std::string res;
  res.reserve(text.size() + 2);
  res += '"';
  size_t i = 0, n = text.size();
  while (i < n) {
    unsigned char c = static_cast<unsigned char>(text[i]);
    if (c < 0x80) {
      switch (c) {
        case '"': res += "\\\""; break;
        case '\\': res += "\\\\"; break;
        case '\b': res += "\\b"; break;
        case '\f': res += "\\f"; break;
        case '\n': res += "\\n"; break;
        case '\r': res += "\\r"; break;
        case '\t': res += "\\t"; break;
        default:
          if (c < 0x20)
            res += std::format("\\u{:04x}", static_cast<unsigned>(c));
          else
            res += static_cast<char>(c);
          break;
      }
      i++;
      continue;
    }
    // multi-byte UTF-8 sequence: copy it if valid, otherwise replace the lead byte
    size_t len = 0;
    unsigned cp = 0;
    if ((c >= 0xC2) && (c <= 0xDF)) {
      len = 2;
      cp = c & 0x1F;
    } else if ((c >= 0xE0) && (c <= 0xEF)) {
      len = 3;
      cp = c & 0x0F;
    } else if ((c >= 0xF0) && (c <= 0xF4)) {
      len = 4;
      cp = c & 0x07;
    }
    bool valid = (len > 0) && (i + len <= n);
    for (size_t k = 1; valid && (k < len); k++) {
      unsigned char cc = static_cast<unsigned char>(text[i + k]);
      if ((cc & 0xC0) != 0x80)
        valid = false;
      else
        cp = (cp << 6) | (cc & 0x3F);
    }
    if (valid && (len == 3) && ((cp < 0x800) || ((cp >= 0xD800) && (cp <= 0xDFFF))))
      valid = false;
    if (valid && (len == 4) && ((cp < 0x10000) || (cp > 0x10FFFF)))
      valid = false;
    if (valid) {
      res.append(text.substr(i, len));
      i += len;
    } else {
      res += "\xEF\xBF\xBD";
      i++;
    }
  }
  res += '"';
  return res;
}


std::string thgeojson_number(double value, int decimals)
{
  if (!std::isfinite(value))
    return "null";
  std::string res = std::format("{:.{}f}", value, decimals);
  // avoid "-0.00" for small negative values
  if ((res[0] == '-') && (res.find_first_not_of("-0.") == std::string::npos))
    res.erase(0, 1);
  return res;
}


double thgeojson_ring_area(const thgeojson_coords & ring)
{
  // relative to the first position: products of absolute degrees would
  // cancel out the area of small rings
  double area = 0.0;
  size_t n = ring.size();
  if (n == 0)
    return area;
  const thgeojson_pos & o = ring[0];
  for (size_t i = 0; i < n; i++) {
    const thgeojson_pos & p = ring[i], & q = ring[(i + 1) % n];
    area += (p.lon - o.lon) * (q.lat - o.lat) - (q.lon - o.lon) * (p.lat - o.lat);
  }
  return area;
}


bool thgeojson_ring_contains(const thgeojson_coords & ring, const thgeojson_pos & p)
{
  bool inside = false;
  size_t n = ring.size();
  for (size_t i = 0, j = n - 1; i < n; j = i++) {
    const thgeojson_pos & a = ring[i], & b = ring[j];
    if (((a.lat > p.lat) != (b.lat > p.lat)) &&
        (p.lon < (b.lon - a.lon) * (p.lat - a.lat) / (b.lat - a.lat) + a.lon))
      inside = !inside;
  }
  return inside;
}


std::vector<thgeojson_polygon> thgeojson_make_polygons(
  const std::vector<std::pair<bool, thgeojson_coords>> & rings)
{
  std::vector<thgeojson_polygon> res;
  std::vector<std::pair<thgeojson_coords, size_t>> holes;  // ring and number of outer rings before it
  for (const auto & [outer, src] : rings) {
    thgeojson_coords ring;
    for (const thgeojson_pos & p : src) {
      if (ring.empty() || (ring.back().lon != p.lon) || (ring.back().lat != p.lat))
        ring.push_back(p);
    }
    while ((ring.size() > 1) && (ring.back().lon == ring.front().lon) && (ring.back().lat == ring.front().lat))
      ring.pop_back();
    if (ring.size() < 3)
      continue;
    double area = thgeojson_ring_area(ring);
    if (area == 0.0)
      continue;
    if ((area > 0.0) != outer)
      std::reverse(ring.begin(), ring.end());
    ring.push_back(ring.front());
    if (outer)
      res.push_back(thgeojson_polygon(1, ring));
    else
      holes.emplace_back(ring, res.size());
  }
  // each hole goes to the smallest outer ring that contains it
  std::vector<double> outer_area;
  for (const thgeojson_polygon & poly : res)
    outer_area.push_back(thgeojson_ring_area(poly.front()));
  for (auto & [ring, nouter] : holes) {
    size_t target = nouter;
    double target_area = 0.0;
    for (size_t i = 0; i < res.size(); i++) {
      if (thgeojson_ring_contains(res[i].front(), ring.front()) &&
          ((target_area == 0.0) || (outer_area[i] < target_area))) {
        target = i + 1;
        target_area = outer_area[i];
      }
    }
    if (target > 0)
      res[target - 1].push_back(ring);
  }
  return res;
}


// Therion text as plain text: <br> and <thsp> become a space; alignment,
// font and size keywords are removed.
static std::string thgeojson_plain_text(std::string_view src)
{
  static const std::string_view spaces[] = {"<br>", "<thsp>"};
  static const std::string_view switches[] = {"<center>", "<centre>", "<left>", "<right>",
    "<rm>", "<it>", "<bf>", "<ss>", "<si>", "<rtl>", "</rtl>"};
  auto is_size = [](std::string_view v) {
    if ((v == "xs") || (v == "s") || (v == "m") || (v == "l") || (v == "xl"))
      return true;
    if (!v.empty() && (v.back() == '%'))
      v.remove_suffix(1);
    return (!v.empty()) && (v.length() <= 3) &&
      std::ranges::all_of(v, [](const char d){ return (d >= '0') && (d <= '9'); });
  };

  std::string res;
  res.reserve(src.length());
  size_t i = 0;
  while (i < src.length()) {
    if (src[i] == '<') {
      const std::string_view rest = src.substr(i);
      size_t skip = 0;
      bool space = false;
      for (const std::string_view t : spaces) {
        if (rest.starts_with(t)) {
          skip = t.length();
          space = true;
        }
      }
      for (const std::string_view t : switches) {
        if (rest.starts_with(t))
          skip = t.length();
      }
      if ((skip == 0) && rest.starts_with("<size:")) {
        const size_t e = rest.find('>');
        if ((e != std::string_view::npos) && is_size(rest.substr(6, e - 6)))
          skip = e + 1;
      }
      if (skip > 0) {
        i += skip;
        if (space) {
          if (!res.empty() && (res.back() != ' '))
            res += ' ';
          while ((i < src.length()) && (src[i] == ' '))
            i++;
        }
        continue;
      }
    }
    res += src[i++];
  }
  while (!res.empty() && (res.back() == ' '))
    res.pop_back();
  return res;
}


// Text in the layout language, as plain text.
static std::string thgeojson_text(const char * src, int lang)
{
  return thgeojson_plain_text(ths2txt(src, lang));
}


thgeojson_writer::thgeojson_writer(FILE * out, bool altitude) :
  m_out(out), m_altitude(altitude)
{}


thgeojson_pos thgeojson_writer::convert(double x, double y, double z)
{
  thgeojson_pos p;
  thcs2cs(thcfg.outcs, TTCS_LONG_LAT, x, y, z, p.lon, p.lat, p.alt);
  p.lon = p.lon / THPI * 180.0;
  p.lat = p.lat / THPI * 180.0;
  return p;
}


void thgeojson_writer::start(const std::string & name)
{
  fprintf(this->m_out, "{\n\"type\": \"FeatureCollection\",\n");
  if (!name.empty())
    fprintf(this->m_out, "\"name\": %s,\n", thgeojson_string(name).c_str());
  fprintf(this->m_out, "\"features\": [\n");
}


void thgeojson_writer::finish()
{
  if (this->m_nfeatures > 0)
    fprintf(this->m_out, "\n");
  fprintf(this->m_out, "]\n}\n");
}


void thgeojson_writer::check_position(const thgeojson_pos & p)
{
  if (!std::isfinite(p.lon) || !std::isfinite(p.lat) || (this->m_altitude && !std::isfinite(p.alt)))
    this->m_finite = false;
}


void thgeojson_writer::append_position(std::string & dst, const thgeojson_pos & p) const
{
  dst += '[';
  dst += thgeojson_number(p.lon, 8);
  dst += ", ";
  dst += thgeojson_number(p.lat, 8);
  if (this->m_altitude) {
    dst += ", ";
    dst += thgeojson_number(p.alt, 2);
  }
  dst += ']';
}


void thgeojson_writer::append_coords(std::string & dst, const thgeojson_coords & coords) const
{
  dst += '[';
  for (size_t i = 0; i < coords.size(); i++) {
    if (i > 0)
      dst += ", ";
    this->append_position(dst, coords[i]);
  }
  dst += ']';
}


void thgeojson_writer::point(const thgeojson_pos & p)
{
  this->check_position(p);
  this->m_geometry = "{\"type\": \"Point\", \"coordinates\": ";
  this->append_position(this->m_geometry, p);
  this->m_geometry += '}';
}


void thgeojson_writer::line_string(const thgeojson_coords & line)
{
  for (const thgeojson_pos & p : line)
    this->check_position(p);
  this->m_geometry = "{\"type\": \"LineString\", \"coordinates\": ";
  this->append_coords(this->m_geometry, line);
  this->m_geometry += '}';
}


void thgeojson_writer::polygons(const std::vector<thgeojson_polygon> & polys)
{
  this->m_geometry.clear();
  if (polys.empty())
    return;
  for (const thgeojson_polygon & poly : polys)
    for (const thgeojson_coords & ring : poly)
      for (const thgeojson_pos & p : ring)
        this->check_position(p);
  bool multi = (polys.size() > 1);
  this->m_geometry = multi ? "{\"type\": \"MultiPolygon\", \"coordinates\": [" : "{\"type\": \"Polygon\", \"coordinates\": ";
  for (size_t i = 0; i < polys.size(); i++) {
    if (i > 0)
      this->m_geometry += ", ";
    this->m_geometry += '[';
    for (size_t j = 0; j < polys[i].size(); j++) {
      if (j > 0)
        this->m_geometry += ", ";
      this->append_coords(this->m_geometry, polys[i][j]);
    }
    this->m_geometry += ']';
  }
  if (multi)
    this->m_geometry += ']';
  this->m_geometry += '}';
}


void thgeojson_writer::append_key(const char * key)
{
  if (!this->m_properties.empty())
    this->m_properties += ", ";
  this->m_properties += thgeojson_string(key);
  this->m_properties += ": ";
}


void thgeojson_writer::property_str(const char * key, const char * value)
{
  this->append_key(key);
  if ((value == NULL) || (strlen(value) == 0))
    this->m_properties += "null";
  else
    this->m_properties += thgeojson_string(value);
}


void thgeojson_writer::property_str(const char * key, const std::string & value)
{
  this->property_str(key, value.c_str());
}


void thgeojson_writer::property_bool(const char * key, bool value)
{
  this->append_key(key);
  this->m_properties += (value ? "true" : "false");
}


void thgeojson_writer::write_feature()
{
  if (!this->m_geometry.empty() && !this->m_finite) {
    this->m_nskipped++;
  } else if (!this->m_geometry.empty()) {
    if (this->m_nfeatures > 0)
      fprintf(this->m_out, ",\n");
    fprintf(this->m_out, "{\"type\": \"Feature\", \"properties\": {%s}, \"geometry\": %s}",
      this->m_properties.c_str(), this->m_geometry.c_str());
    this->m_nfeatures++;
  }
  this->m_geometry.clear();
  this->m_properties.clear();
  this->m_finite = true;
}


// Warn once about features that were left out.
static void thgeojson_warn_skipped(const thgeojson_writer & gj)
{
  if (gj.skipped_count() > 0)
    thwarning(std::format("unable to convert coordinates of {} object(s) -- not written to GeoJSON file", gj.skipped_count()));
}


// Name of the cave: title of the first survey below the root, as in KML.
static std::string thgeojson_cave_name(thdatabase * dbp, int lang)
{
  thsurvey * mainsrv = dbp->fsurveyptr;
  thdataobject * obj;
  for(obj = mainsrv->foptr; obj != NULL; obj = obj->nsptr)
    if (obj->get_class_id() == TT_SURVEY_CMD) {
      mainsrv = dynamic_cast<thsurvey*>(obj);
      break;
    }
  return thgeojson_text((strlen(mainsrv->title) > 0) ? mainsrv->title : mainsrv->name, lang);
}


void thexpmodel::export_geojson_file(class thdatabase * dbp)
{
  if (thcfg.outcs == TTCS_LOCAL) {
    thwarning("data not georeferenced -- unable to export GeoJSON file");
    return;
  }

  const char * fnm = this->get_output("cave.geojson");
  FILE * out = fopen(fnm, "wb");
  if (out == NULL) {
    thwarning(std::format("can't open {} for output",fnm));
    return;
  }
  this->register_output(fnm);

#ifdef THDEBUG
  thprint(std::format("\n\nwriting {}\n", fnm));
#else
  thprint(std::format("writing {} ... ", fnm));
  thtext_inline = true;
#endif

  thgeojson_writer gj(out, true);
  gj.start(thgeojson_cave_name(dbp, this->layout->lang));

  size_t nst = dbp->db1d.station_vec.size(), nleg = dbp->db1d.leg_vec.size(), i;
  thdb1ds * st, * st2;
  thdb1dl * lg;

  // stations at the ends of exported shots, entrances and fixed stations
  std::vector<bool> st_exp(nst, false);
  for(i = 0; i < nleg; i++) {
    lg = &(dbp->db1d.leg_vec[i]);
    if (this->is_leg_exported(lg)) {
      st_exp[lg->leg->from.id - 1] = true;
      st_exp[lg->leg->to.id - 1] = true;
    }
  }

  for(i = 0; i < nst; i++) {
    st = &(dbp->db1d.station_vec[i]);
    if (st->is_temporary())
      continue;
    bool is_entrance = ((st->flags & TT_STATIONFLAG_ENTRANCE) != 0);
    bool is_fixed = ((st->flags & TT_STATIONFLAG_FIXED) != 0) && ((st->flags & TT_STATIONFLAG_NOTFIXED) == 0);
    if (!st_exp[i]) {
      if (!st->survey->is_selected())
        continue;
      if (!(is_fixed || (is_entrance && ((this->items & TT_EXPMODEL_ITEM_ENTRANCES) != 0))))
        continue;
    }
    st2 = &(dbp->db1d.station_vec[st->uid - 1]);
    gj.point(thgeojson_writer::convert(st2->x, st2->y, st2->z));
    gj.property_str("kind", "station");
    gj.property_str("name", st->name);
    gj.property_str("survey", st->survey->get_full_name());
    gj.property_str("comment", thgeojson_text(st->comment, this->layout->lang));
    gj.property_bool("entrance", is_entrance);
    gj.property_bool("fixed", is_fixed);
    gj.property_bool("continuation", (st->flags & TT_STATIONFLAG_CONT) != 0);
    gj.property_bool("surface", (st->flags & TT_STATIONFLAG_UNDERGROUND) == 0);
    gj.write_feature();
  }

  // shots
  thgeojson_coords line(2);
  std::string from_name, to_name;
  for(i = 0; i < nleg; i++) {
    lg = &(dbp->db1d.leg_vec[i]);
    if (!this->is_leg_exported(lg))
      continue;
    st = &(dbp->db1d.station_vec[lg->leg->from.id - 1]);
    st2 = &(dbp->db1d.station_vec[lg->leg->to.id - 1]);
    from_name = st->is_temporary() ? std::string() : thobjectname_print_full_name(st->name, st->survey);
    to_name = st2->is_temporary() ? std::string() : thobjectname_print_full_name(st2->name, st2->survey);
    st = &(dbp->db1d.station_vec[st->uid - 1]);
    st2 = &(dbp->db1d.station_vec[st2->uid - 1]);
    line[0] = thgeojson_writer::convert(st->x, st->y, st->z);
    line[1] = thgeojson_writer::convert(st2->x, st2->y, st2->z);
    gj.line_string(line);
    gj.property_str("kind", "shot");
    gj.property_str("survey", lg->survey->get_full_name());
    gj.property_str("from", from_name);
    gj.property_str("to", to_name);
    gj.property_bool("surface", (lg->leg->flags & TT_LEGFLAG_SURFACE) != 0);
    gj.property_bool("duplicate", (lg->leg->flags & TT_LEGFLAG_DUPLICATE) != 0);
    gj.property_bool("approximate", (lg->leg->flags & TT_LEGFLAG_APPROXIMATE) != 0);
    gj.property_bool("splay", (lg->leg->flags & TT_LEGFLAG_SPLAY) != 0);
    gj.property_bool("artificial", (lg->leg->flags & TT_LEGFLAG_ARTIFICIAL) != 0);
    gj.write_feature();
  }

  gj.finish();
  fclose(out);
  thgeojson_warn_skipped(gj);

#ifdef THDEBUG
#else
  thprint("done\n");
  thtext_inline = false;
#endif
}


// One scrap of a map: outline, then its points, lines and areas.
static void thgeojson_export_scrap(thgeojson_writer & gj, thscrap * scrap, thmap * map, int lang)
{
  thdb2dprj * prj = scrap->proj;
  double z = thisnan(scrap->z) ? 0.0 : scrap->z + prj->rshift_z;
  std::string map_title = thgeojson_text(map->title, lang), scrap_title = thgeojson_text(scrap->title, lang);
  thexpuni xu;
  xu.resol = 0.1;  // as in the shapefile and DXF exports
  std::vector<std::pair<bool, thgeojson_coords>> rings;
  thgeojson_coords coords;

  // outline
  xu.parse_scrap(scrap);
  for (const thexpuni_part & part : xu.m_part_list) {
    coords.clear();
    for (const thexpuni_data & d : part.m_point_list)
      coords.push_back(thgeojson_writer::convert(d.m_x, d.m_y, z));
    rings.emplace_back(part.m_outer, coords);
  }
  gj.polygons(thgeojson_make_polygons(rings));
  gj.property_str("kind", "scrap");
  gj.property_str("name", scrap->name);
  gj.property_str("title", scrap_title);
  gj.property_str("survey", (scrap->fsptr != NULL) ? scrap->fsptr->get_full_name() : NULL);
  gj.property_str("map", map->name);
  gj.property_str("map_title", map_title);
  gj.write_feature();

  // objects
  th2ddataobject * obj;
  thpoint * ppt;
  thline * pln;
  tharea * parea;
  for (obj = scrap->fs2doptr; obj != NULL; obj = obj->nscrapoptr) {
    switch (obj->get_class_id()) {

      case TT_POINT_CMD: {
        ppt = dynamic_cast<thpoint*>(obj);
        gj.point(thgeojson_writer::convert(ppt->point->xt + prj->rshift_x, ppt->point->yt + prj->rshift_y, z));
        gj.property_str("kind", "point");
        gj.property_str("type", thmatch_string(ppt->type, thtt_point_types));
        gj.property_str("subtype", (ppt->type != TT_POINT_TYPE_U) ?
          thmatch_string(ppt->subtype, thtt_point_subtypes) : ppt->m_subtype_str);
        const std::string * text = ppt->get_text();
        gj.property_str("text", (text != nullptr) ? thgeojson_text(text->c_str(), lang) : std::string());
        std::string station;
        if ((ppt->type == TT_POINT_TYPE_STATION) && (ppt->station_name.id > 0)) {
          thdb1ds * st = &(thdb.db1d.station_vec[ppt->station_name.id - 1]);
          station = thobjectname_print_full_name(st->name, st->survey);
        }
        gj.property_str("station", station);
        gj.property_str("scrap", scrap->name);
        gj.property_str("map", map->name);
        gj.write_feature();
        break;
      }

      case TT_LINE_CMD:
        pln = dynamic_cast<thline*>(obj);
        xu.parse_line(pln);
        for (const thexpuni_part & part : xu.m_part_list) {
          coords.clear();
          for (const thexpuni_data & d : part.m_point_list)
            coords.push_back(thgeojson_writer::convert(d.m_x, d.m_y, z));
          if (coords.size() < 2)
            continue;
          gj.line_string(coords);
          gj.property_str("kind", "line");
          gj.property_str("type", thmatch_string(pln->type, thtt_line_types));
          gj.property_str("subtype", (pln->type != TT_LINE_TYPE_U) ?
            thmatch_string(part.m_lp->subtype, thtt_line_subtypes) : pln->m_subtype_str);
          gj.property_str("text", (pln->type == TT_LINE_TYPE_LABEL) ? thgeojson_text(pln->text, lang) : std::string());
          gj.property_str("scrap", scrap->name);
          gj.property_str("map", map->name);
          gj.write_feature();
        }
        break;

      case TT_AREA_CMD:
        parea = dynamic_cast<tharea*>(obj);
        if (parea->m_outline_line == NULL)
          break;
        xu.clear();
        xu.polygon_start_ring(true);
        xu.polygon_insert_line(parea->m_outline_line.get(), false);
        xu.polygon_close_ring();
        rings.clear();
        coords.clear();
        for (const thexpuni_data & d : xu.m_part_list.front().m_point_list)
          coords.push_back(thgeojson_writer::convert(d.m_x, d.m_y, z));
        rings.emplace_back(true, coords);
        gj.polygons(thgeojson_make_polygons(rings));
        gj.property_str("kind", "area");
        gj.property_str("type", thmatch_string(parea->type, thtt_area_types));
        gj.property_str("subtype", parea->m_subtype_str);
        gj.property_str("scrap", scrap->name);
        gj.property_str("map", map->name);
        gj.write_feature();
        break;
    }
  }
}


void thexpmap::export_geojson(class thdb2dxm * maps, class thdb2dprj * prj)
{
  if (prj->type != TT_2DPROJ_PLAN) {
    thwarning("unable to export GeoJSON from non plan projection");
    return;
  }

  if (thcfg.outcs == TTCS_LOCAL) {
    thwarning("data not georeferenced -- unable to export GeoJSON file");
    return;
  }

  if (maps == NULL) {
    thwarning(std::format("{} [{}] -- no selected projection data -- {}",
      this->src.name, this->src.line, this->projstr));
    return;
  }

  thdb.db2d.process_areas_in_projection(prj);

  const char * fnm = this->get_output("cave.geojson");
  FILE * out = fopen(fnm, "wb");
  if (out == NULL) {
    thwarning(std::format("can't open {} for output",fnm));
    return;
  }
  this->register_output(fnm);

#ifdef THDEBUG
  thprint(std::format("\n\nwriting {}\n", fnm));
#else
  thprint(std::format("writing {} ... ", fnm));
  thtext_inline = true;
#endif

  thgeojson_writer gj(out, false);
  gj.start(thgeojson_cave_name(this->db, this->layout->lang));

  // maps and scraps in the same order as in the KML export; a scrap in
  // several selected maps is written once, with the first of them
  thdb2dxm * cmap;
  thdb2dxs * cbm;
  thdb2dmi * cmi;
  thscrap * scrap;
  std::set<thscrap *> done;
  for (cmap = maps; cmap != NULL; cmap = cmap->next_item) {
    for (cbm = cmap->first_bm; cbm != NULL; cbm = cbm->next_item) {
      if (cbm->mode != TT_MAPITEM_NORMAL)
        continue;
      for (cmi = cbm->bm->last_item; cmi != NULL; cmi = cmi->prev_item) {
        if (cmi->type != TT_MAPITEM_NORMAL)
          continue;
        scrap = dynamic_cast<thscrap*>(cmi->object);
        if (done.insert(scrap).second)
          thgeojson_export_scrap(gj, scrap, cbm->bm, this->layout->lang);
      }
    }
  }

  gj.finish();
  fclose(out);
  thgeojson_warn_skipped(gj);
  if (gj.feature_count() == 0)
    thwarning("no scraps with map data in selected maps -- GeoJSON file is empty");

#ifdef THDEBUG
#else
  thprint("done\n");
  thtext_inline = false;
#endif
}
