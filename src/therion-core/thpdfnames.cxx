/**
 * @file thpdfnames.cxx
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

#include "thpdfnames.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <ostream>
#include <string_view>
#include <utility>

#include "thdatabase.h"
#include "thdataleg.h"
#include "thdouble.h"
#include "therion.h"
#include "thexpmap.h"
#include "thobjectname.h"
#include "thpoint.h"
#include "thscrap.h"
#include "thscraplp.h"

namespace {

// Size and glyph width of the invisible names (bp). Viewers based on Poppler
// ignore glyphs narrower than 3 bp if there are more than 50000 of them on a page.
const double NAME_SIZE = 4.0;
const double NAME_ADVANCE = 3.1;
const double VIEW_SIZE = 227.0;  // size of the area displayed after a jump, 8 cm (bp)
const std::size_t NAMES_IN_BOX = 5000;  // boxes with more names need too much memory in TeX
const std::size_t TEX_MEMORY = 4000000;  // words available for destinations on a page in pdfTeX (of 5000000)
const int prec_xy = 2;

std::string bp(double x) {
  return std::format("{}", thdouble(x, prec_xy));
}

}

std::string thpdfnames_string(const std::string & str) {
  static constexpr std::string_view safe = " _@.,*+'/:-";
  std::string res;
  for (const char c : str) {
    if (((c >= '0') && (c <= '9')) || ((c >= 'A') && (c <= 'Z')) || ((c >= 'a') && (c <= 'z')) ||
        (safe.find(c) != safe.npos))
      res += c;
    else
      res += std::format("\\ne\\{:03o}", static_cast<unsigned>(static_cast<unsigned char>(c)));
  }
  return res;
}

void thpdfnames::add_page(int id, double x, double y, double w, double h, double margin) {
  this->pages.push_back({id, x, y, w, h, margin, {}, {}});
}

void thpdfnames::add_name(const thpdfname & n) {
  if (this->pages.empty()) return;
  auto & p = this->pages.back();
  const double x = n.x - p.x, y = n.y - p.y;
  const double extra = std::max(-p.margin, 0.0) + 0.01, core = std::max(p.margin, 0.0);
  // negated to refuse also undefined coordinates
  if (!((x >= -extra) && (x <= p.w + extra) && (y >= -extra) && (y <= p.h + extra)))
    return;

  // a station is usually used in several neighbouring scraps
  auto & used = p.used[n.name];
  if (std::none_of(used.begin(), used.end(),
      [x, y](const auto & u) { return (std::abs(u.first - x) < 1.0) && (std::abs(u.second - y) < 1.0); })) {
    used.emplace_back(x, y);
    p.names.push_back(n);
  }

  // the destination is on the first page where it is not in the overlap
  const bool is_core = (x >= core) && (x < p.w - core) && (y >= core) && (y < p.h - core);
  const auto it = this->dests.find(n.dest);
  if (it == this->dests.end())
    this->dests.emplace(n.dest, destination{this->pages.size() - 1, n, is_core});
  else if (is_core && !it->second.core)
    it->second = {this->pages.size() - 1, n, is_core};
}

int thpdfnames::get_page(const std::string & dest) const {
  const auto it = this->dests.find(dest);
  return (it == this->dests.end()) ? -1 : this->pages[it->second.page].id;
}

void thpdfnames::write_resources(std::ostream & out) const {
  if (this->pages.empty()) return;
  // The text is never painted, one of the standard fonts is sufficient.
  // Fonts used by TeX need not contain all characters allowed in names.
  out << "\\immediate\\pdfobj{ << /Type /Font /Subtype /Type1 /BaseFont /Courier /Encoding /WinAnsiEncoding >> }\n"
         "\\newcount\\THnamefont\\THnamefont=\\pdflastobj\n";
}

void thpdfnames::write_page(std::ostream & out, int id) const {
  const auto p = std::find_if(this->pages.begin(), this->pages.end(), [id](const page & i) { return i.id == id; });
  if (p == this->pages.end()) return;

  std::map<std::pair<long, long>, int> lines;
  // the box is larger than the map, because some viewers don't find clipped text
  const double border = std::max(-p->margin, 0.0) + 10 * NAME_SIZE;
  for (std::size_t i = 0; i < p->names.size(); i++) {
    if (i % NAMES_IN_BOX == 0)
      out << "\\setbox\\xxx=\\hbox to " << bp(p->w + 2 * border) << "bp{\\PL{q 3 Tr /ThF " << bp(NAME_SIZE) << " Tf " <<
             bp(100 * NAME_ADVANCE / (0.6 * NAME_SIZE)) << " Tz}%\n";
    const auto & n = p->names[i];
    double x = n.x - p->x, y = n.y - p->y;
    // names of equated stations are placed below each other
    const int line = lines[{std::lround(x), std::lround(y)}]++;
    // text starts at the station and doesn't run out of the page
    x = std::max(std::min(x, p->w - NAME_ADVANCE * static_cast<double>(n.name.size())), 0.0);
    y -= (0.35 + line) * NAME_SIZE;
    out << "\\PL{BT 1 0 0 1 " << bp(x + border) << " " << bp(y) << " Tm (" << thpdfnames_string(n.name) << ") Tj ET}%\n";
    if ((i + 1) % NAMES_IN_BOX == 0 || i + 1 == p->names.size())
      out << "\\PL{Q}\\hfill}\\ht\\xxx=" << bp(p->h + border) << "bp\\dp\\xxx=" << bp(border) << "bp\n"
             "\\immediate\\pdfxform resources{/Font << /ThF \\the\\THnamefont\\space 0 R >>}"
             "\\xxx\\smash{\\PB{" << bp(-border) << "}{0}{\\pdflastxform}}%\n";
  }

  // TeX keeps all destinations in memory until the page is finished. There is no box for each
  // of them: height and depth are relative to the lower edge of the page.
  std::size_t count = 0, memory = 0;
  for (const auto & [dest, d] : this->dests) {
    if (d.page != static_cast<std::size_t>(p - this->pages.begin())) continue;
    const std::string left = bp(d.place.x - p->x - VIEW_SIZE / 2);
    const double y = d.place.y - p->y;
    out << "\\kern" << left << "bp\\pdfdest name {" << thpdfnames_string(dest) << "} fitr width " << bp(VIEW_SIZE) <<
           "bp height " << bp(y + VIEW_SIZE / 2) << "bp depth " << bp(VIEW_SIZE / 2 - y) << "bp\\kern-" << left << "bp\n";
    count++;
    memory += dest.size() + 18;  // characters and nodes
  }
  if (memory > TEX_MEMORY)
    thwarning(std::format("searchable-names: {} names on one page may exceed the memory of pdfTeX"
      " -- if the export fails, use an atlas", count));
}

thpdfnames_collector::thpdfnames_collector() {
  const auto & stations = thdb.db1d.station_vec;
  for (std::size_t i = 0; i < stations.size(); i++)
    this->equates[stations[i].uid].push_back(i + 1);
}

void thpdfnames_collector::add_station(std::vector<thpdfname> & dest, unsigned long id, double x, double y) const {
  if (id == 0) return;
  auto & stations = thdb.db1d.station_vec;
  const auto it = this->equates.find(stations[id - 1].uid);
  if (it == this->equates.end()) return;

  for (const auto i : it->second) {
    auto & st = stations[i - 1];
    if (st.is_temporary()) continue;
    thpdfname n;
    n.name = thobjectname_print_full_name(st.name, st.survey, -1);
    // Destinations without a survey could be the same as the names of atlas pages.
    n.dest = (n.name.find('@') == n.name.npos) ? "station:" + n.name : n.name;
    n.x = x;
    n.y = y;
    dest.push_back(std::move(n));
  }
}

std::vector<thpdfname> thpdfnames_collector::get_names(thscrap * scrap, const thexpmapmpxs * out,
  double shift_x, double shift_y) const
{
  std::vector<thpdfname> res;
  const auto transform = [&](double x, double y) {
    const double pos[] = {thxmmxst(out, x, y)};
    return std::pair(pos[0] + shift_x, pos[1] + shift_y);
  };

  // stations of the centreline
  for (const auto * lp = scrap->get_polygon(); lp != nullptr; lp = lp->next_item) {
    if (lp->lnio) continue;
    const auto [x, y] = transform(lp->stx, lp->sty);
    this->add_station(res, lp->station_name.id, x, y);
  }

  // stations drawn in the scrap
  for (auto * obj = scrap->fs2doptr; obj != nullptr; obj = obj->nscrapoptr) {
    if ((obj->get_class_id() != TT_POINT_CMD) || ((obj->tags & TT_2DOBJ_TAG_VISIBILITY_ON) == 0)) continue;
    auto * pt = dynamic_cast<thpoint*>(obj);
    if (pt->type != TT_POINT_TYPE_STATION) continue;
    const auto [x, y] = transform(pt->point->xt, pt->point->yt);
    this->add_station(res, pt->station_name.id, x, y);
  }
  return res;
}
