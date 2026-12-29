#include "thcheck.h"
#include "tharea.h"
#include "thcomment.h"
#include "thconfig.h"
#include "thdata.h"
#include "thdatabase.h"
#include "therion.h"
#include "thexception.h"
#include "thgrade.h"
#include "thimport.h"
#include "thjoin.h"
#include "thlayout.h"
#include "thline.h"
#include "thlog.h"
#include "thlogfile.h"
#include "thlookup.h"
#include "thmap.h"
#include "thpoint.h"
#include "thscan.h"
#include "thscrap.h"
#include "thsurface.h"
#include "thsurvey.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <set>
#include <vector>

bool thcheck_mode = false;

bool thcheck_quiet = false;

namespace {

thcheck_names check_names;  // names lost because of an error
bool check_follow_on = false;  // the next error is a follow-on
std::set<std::string> check_reported;  // texts of the printed errors
std::set<std::string> check_not_shown;  // texts of the follow-on errors

void report(std::string_view text, std::string_view message, const thdiag_info & info)
{
  const bool follow_on = check_follow_on || thcheck_quiet;
  check_follow_on = false;
  // e.g. the same recursion found from several maps
  if (check_reported.contains(std::string(text)))
    return;
  // an error can be a follow-on only if there is another one
  if (follow_on && thcheck_failed()) {
    if (!check_not_shown.emplace(text).second)
      return;
    get_thdiag().add(thdiag_severity::error, message, info, true);
    thlog(std::format("{}not shown, probably caused by the errors above: error -- {}\n", thtext_inline ? "\n" : "", text));
    return;
  }
  check_reported.emplace(text);
  threport_error(text, message, info);
}

std::string count(size_t n, std::string_view what)
{
  return std::format("{} {}{}", n, what, n == 1 ? "" : "s");
}

}

void thcheck_finish(std::string_view not_checked)
{
  size_t errors = 0, warnings = 0, follow_ons = 0;
  for (const auto & r : get_thdiag().get_records()) {
    if (r.follow_on)
      follow_ons++;
    else if (r.severity == thdiag_severity::error)
      errors++;
    else
      warnings++;
  }
  if (thtext_inline)
    thprint("\n");
  thtext_inline = false;
  // the result is printed also in the quiet mode
  thverbose_mode = true;
  if (follow_ons > 0) {
    std::string where = "use --diagnostics to see them";
    if (get_thlogfile().get_logging() && (get_thlogfile().get_fileh() != nullptr))
      where = std::format("see {}", get_thlogfile().get_file_name());
    else if (get_thdiag().has_output_file())
      where = "see the --diagnostics file";
    thprint2err(std::format("{} not shown, probably caused by the errors above ({})\n", count(follow_ons, "more error"), where));
  }
  if (!not_checked.empty())
    thprint2err(std::format("not completely checked because of the errors above: {}\n", not_checked));
  thprint(std::format("check done -- {}, {}\n", count(errors, "error"), count(warnings, "warning")));
  thexit(errors > 0 ? EXIT_FAILURE : EXIT_SUCCESS);
}

void thcheck_error(std::exception_ptr e)
{
  try {
    std::rethrow_exception(e);
  }
  catch (const thexception & te) {
    if (!thcheck_mode)
      throw;
    report(te.what(), te.get_message(), te.get_info());
  }
  catch (const std::exception & se) {
    if (!thcheck_mode)
      throw;
    report(se.what(), se.what(), {});
  }
}

void thcheck_error(const thdiag_info & src, const std::exception & e)
{
  const thexception located(src, e);
  if (!thcheck_mode)
    throw located;
  report(located.what(), located.get_message(), located.get_info());
}

void thcheck_error(const thdiag_info & info, std::string_view message)
{
  if (!thcheck_mode)
    therror(info, message);
  report(info.text_prefix() + std::string(message), message, info);
}

bool thcheck_failed()
{
  return !check_reported.empty();
}

void thcheck_follow_on()
{
  check_follow_on = true;
}

namespace {

// number of letters to change, insert, remove or swap with the next one
size_t distance(std::string_view a, std::string_view b)
{
  std::vector<std::vector<size_t>> d(a.size() + 1, std::vector<size_t>(b.size() + 1));
  for (size_t i = 0; i <= a.size(); i++)
    for (size_t j = 0; j <= b.size(); j++) {
      if ((i == 0) || (j == 0)) {
        d[i][j] = i + j;
        continue;
      }
      d[i][j] = std::min({d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1)});
      if ((i > 1) && (j > 1) && (a[i - 1] == b[j - 2]) && (a[i - 2] == b[j - 1]))
        d[i][j] = std::min(d[i][j], d[i - 2][j - 2] + 1);
    }
  return d[a.size()][b.size()];
}

size_t max_distance(std::string_view word)
{
  return std::min<size_t>(2, word.size() / 3);
}

}

const char * thcheck_similar(std::string_view word, const thstok * table)
{
  const thstok * best = nullptr;
  size_t best_distance = max_distance(word) + 1;
  bool ambiguous = false;
  for (; table->s != nullptr; table++) {
    // comparing long words, which are something else, would be slow
    if (word.size() > std::string_view(table->s).size() + 2)
      continue;
    const size_t d = distance(word, table->s);
    // a right command in a wrong place
    if (d == 0)
      return nullptr;
    if (d < best_distance) {
      best = table;
      best_distance = d;
      ambiguous = false;
    }
    else if ((best != nullptr) && (d == best_distance) && (table->tok != best->tok))
      ambiguous = true;
  }
  return ((best != nullptr) && !ambiguous) ? best->s : nullptr;
}

bool thcheck_is_keyword(const char * word)
{
  if (thconfig_is_command(word))
    return true;
  for (const thstok * table : {thtt_commands, thtt_dataobject_opt, thtt_2ddataobject_opt, thtt_area_opt,
      thtt_comment_opt, thtt_data_opt, thtt_grade_opt, thtt_import_opt, thtt_join_opt, thtt_layout_opt,
      thtt_line_opt, thtt_lookup_opt, thtt_map_opt, thtt_point_opt, thtt_scan_opt, thtt_scrap_opt,
      thtt_surface_opt, thtt_survey_opt, thtt_layout_ccrit})
    for (; table->s != nullptr; table++)
      if (strcmp(word, table->s) == 0)
        return true;
  return false;
}

bool thcheck_similar(std::string_view word, std::string_view keyword)
{
  return (word.size() <= keyword.size() + 2) && (distance(word, keyword) <= max_distance(word));
}

void thcheck_names_lost(thsurvey * srv, unsigned kinds)
{
  if (!thcheck_mode || (srv == nullptr))
    return;
  check_names.add(srv->get_full_name(), kinds);
  // objects are stored in the survey that holds the name space
  if (srv->get_nss() != nullptr)
    check_names.add(srv->get_nss()->get_full_name(), kinds);
}

void thcheck_names_lost(unsigned kinds)
{
  thcheck_names_lost(thdb.get_current_survey(), kinds);
}

bool thcheck_has_lost_names(thsurvey * srv, unsigned kinds)
{
  return (srv != nullptr) && check_names.contains(srv->get_full_name(), kinds);
}

void thcheck_names_lost_everywhere(unsigned kinds)
{
  check_names.add_all(kinds);
}

void thcheck_lookup(bool found, const char * sn, thsurvey * ps, unsigned kinds)
{
  if (!thcheck_mode)
    return;
  if (found) {
    check_follow_on = false;
    return;
  }
  std::string survey = (sn != nullptr) ? sn : "";
  if (const std::string parent = (ps != nullptr) ? ps->get_full_name() : ""; !parent.empty()) {
    if (!survey.empty())
      survey += ".";
    survey += parent;
  }
  check_follow_on = check_names.may_be_lost(survey, kinds, [](std::string_view name) {
    return thdb.survey_map.find(name) != thdb.survey_map.end();
  });
}

void thcheck_names::add(std::string_view survey, unsigned kinds)
{
  this->lost[std::string(survey)] |= kinds;
}

void thcheck_names::add_all(unsigned kinds)
{
  this->lost_everywhere |= kinds;
}

bool thcheck_names::contains(std::string_view survey, unsigned kinds) const
{
  const auto it = this->lost.find(survey);
  return ((this->lost_everywhere | (it != this->lost.end() ? it->second : 0)) & kinds) != 0;
}

bool thcheck_names::may_be_lost(std::string_view survey, unsigned kinds,
  const std::function<bool(std::string_view)> & exists) const
{
  // full names go from the innermost survey to the outermost one
  while (!survey.empty() && !exists(survey)) {
    const auto dot = survey.find('.');
    survey = (dot == std::string_view::npos) ? std::string_view() : survey.substr(dot + 1);
    kinds = THCHECK_SURVEY;
  }
  return this->contains(survey, kinds);
}
