#pragma once

#include "thdiag.h"
#include "thstok.h"

#include <exception>
#include <functional>
#include <map>
#include <string>
#include <string_view>

/**
 * Whether therion only checks the input. Set by the --check option.
 * Test it before writing any file outside the temporary directory.
 */
extern bool thcheck_mode;

/**
 * Print the result of the check and terminate the program.
 *
 * @param not_checked What was not (completely) checked because of an error;
 *   empty if the check is complete.
 */
[[noreturn]] void thcheck_finish(std::string_view not_checked = {});

/**
 * Check mode: errors are follow-ons of an error reported before; do not print
 * them.
 */
extern bool thcheck_quiet;

/**
 * Check mode: name of a survey without a valid name. Not a valid name itself.
 */
inline constexpr const char * thcheck_unnamed = "?";

/**
 * Check mode: number of wrong lines reported one after another in the body of
 * a command; there may be many of the same kind.
 */
inline constexpr int thcheck_max_body_errors = 5;

/**
 * Handle an error from which therion can recover.
 *
 * Normal run: throw the exception again.
 * Check mode: report the error and return.
 *
 * @param e Exception, as returned by std::current_exception() in a catch block.
 */
void thcheck_error(std::exception_ptr e);

/**
 * Handle an error from which therion can recover.
 *
 * Normal run: throw e, located at the given place in the input.
 * Check mode: report the located error and return.
 */
void thcheck_error(const thdiag_info & src, const std::exception & e);

/**
 * Handle an error from which therion can recover.
 *
 * Normal run: report the error and terminate the program (see therror).
 * Check mode: report the error and return.
 */
void thcheck_error(const thdiag_info & info, std::string_view message);

/**
 * Whether an error was reported in check mode.
 */
bool thcheck_failed();

/**
 * Mark the next error passed to thcheck_error as a follow-on of an error
 * reported before: it is written into the log and the diagnostics file, but
 * not printed.
 */
void thcheck_follow_on();

/**
 * Return the keyword of the table for which the misspelled word was probably
 * meant, or nullptr if there is none or if it is not clear which one. At most
 * one letter in three may be wrong, and not more than two.
 */
const char * thcheck_similar(std::string_view word, const thstok * table);

/**
 * Whether the word is a command or option of the source files or of the
 * configuration file. In a wrong place it is misplaced, not misspelled.
 */
bool thcheck_is_keyword(const char * word);

/**
 * Whether the word was probably meant to be the given keyword.
 */
bool thcheck_similar(std::string_view word, std::string_view keyword);

/**
 * Kinds of names, which may be combined.
 */
enum thcheck_kind : unsigned {
  THCHECK_STATION = 1,
  THCHECK_SURVEY = 2,
  THCHECK_SCRAP = 4,
  THCHECK_MAP = 8,
  THCHECK_ITEM = 16,  ///< Point, line or area.
  THCHECK_ANY = 31,
};

/**
 * Note that names of the given survey may be missing because of an error,
 * so that later "does not exist" errors for them are follow-ons.
 *
 * @param srv Survey.
 * @param kinds Kinds of the names, see thcheck_kind.
 */
void thcheck_names_lost(class thsurvey * srv, unsigned kinds);

/**
 * Note that names in the survey which is currently read may be missing.
 */
void thcheck_names_lost(unsigned kinds);

/**
 * Whether names of the given survey may be missing.
 */
bool thcheck_has_lost_names(class thsurvey * srv, unsigned kinds);

/**
 * Note that names may be missing in any survey, e.g. because the begin and end
 * of surveys do not match.
 */
void thcheck_names_lost_everywhere(unsigned kinds);

/**
 * A name was looked for in survey sn (relative to survey ps). If it was not
 * found and may be missing only because of an error reported before, the next
 * error is a follow-on; otherwise it is not.
 *
 * @param kinds Kinds of objects the name may refer to.
 */
void thcheck_lookup(bool found, const char * sn, class thsurvey * ps, unsigned kinds);

/**
 * Surveys whose names may be missing because of an error in the input.
 * Surveys are given by their full names; the top level survey is "".
 */
class thcheck_names {

  std::map<std::string, unsigned, std::less<>> lost;  ///< Kinds of the lost names of a survey.
  unsigned lost_everywhere = 0;  ///< Kinds of names which may be missing in any survey.

  public:

  /**
   * Names of the survey may be missing.
   */
  void add(std::string_view survey, unsigned kinds);

  /**
   * Names may be missing in any survey.
   */
  void add_all(unsigned kinds);

  /**
   * Whether names of the survey itself may be missing.
   */
  bool contains(std::string_view survey, unsigned kinds) const;

  /**
   * Whether a name that was not found in the survey may be missing because of
   * an error. If the survey does not exist, the answer depends on the nearest
   * survey around it that does: the missing survey should have been there.
   *
   * @param survey Full survey name.
   * @param kinds Kinds of objects the name may refer to.
   * @param exists Function which returns whether a survey exists.
   */
  bool may_be_lost(std::string_view survey, unsigned kinds,
    const std::function<bool(std::string_view)> & exists) const;

};
