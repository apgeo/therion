#pragma once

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
