#include "thcheck.h"
#include "thdiag.h"
#include "therion.h"

#include <format>
#include <string>

bool thcheck_mode = false;

namespace {

std::string count(size_t n, std::string_view what)
{
  return std::format("{} {}{}", n, what, n == 1 ? "" : "s");
}

}

void thcheck_finish(std::string_view not_checked)
{
  size_t errors = 0, warnings = 0;
  for (const auto & r : get_thdiag().get_records()) {
    if (r.severity == thdiag_severity::error)
      errors++;
    else
      warnings++;
  }
  if (thtext_inline)
    thprint("\n");
  thtext_inline = false;
  // the result is printed also in the quiet mode
  thverbose_mode = true;
  if (!not_checked.empty())
    thprint2err(std::format("not completely checked because of the errors above: {}\n", not_checked));
  thprint(std::format("check done -- {}, {}\n", count(errors, "error"), count(warnings, "warning")));
  thexit(errors > 0 ? EXIT_FAILURE : EXIT_SUCCESS);
}
