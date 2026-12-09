#include "thselector.h"
#include "thconfig.h"
#include "thdatabase.h"
#include "thexception.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <string>
#include <vector>

namespace {

// Parse the arguments of one `select' line. The argument array is followed
// by a null pointer, so reading past its end fails visibly.
void parse_select(std::vector<std::string> words)
{
    thcfg.assign_db(&thdb);
    thselector sel;
    sel.assign_config(&thcfg);
    std::vector<char *> args;
    for (auto & w : words)
        args.push_back(w.data());
    args.push_back(nullptr);
    sel.parse_selection(false, int(words.size()), args.data());
}

// Error message of parse_select(), empty if the line was accepted.
std::string select_error(const std::vector<std::string> & words)
{
    try {
        parse_select(words);
    } catch (const thexception & e) {
        return e.what();
    }
    return "";
}

}

TEST_CASE("thselector: options with a value", "[thselector]")
{
    CHECK(select_error({"test"}) == "");
    CHECK(select_error({"test", "-recursive", "off"}) == "");
    CHECK(select_error({"test", "-color", "100 0 0"}) == "");
    CHECK(select_error({"test", "-map-level", "1"}) == "");
    CHECK(select_error({"test", "-map-level", "basic"}) == "");
    CHECK(select_error({"test", "-chapter-level", "2"}) == "");
    CHECK(select_error({"test", "-recursive", "maybe"}) == "logical value expected -- maybe");
}

TEST_CASE("thselector: option without a value", "[thselector]")
{
    CHECK(select_error({"test", "-recursive"}) == "missing value -- -recursive");
    CHECK(select_error({"test", "-color"}) == "missing value -- -color");
    CHECK(select_error({"test", "-colour"}) == "missing value -- -colour");
    CHECK(select_error({"test", "-map-level"}) == "missing value -- -map-level");
    CHECK(select_error({"test", "-chapter-level"}) == "missing value -- -chapter-level");
    CHECK(select_error({"test", "-recursive", "on", "-map-level"}) == "missing value -- -map-level");
}

TEST_CASE("thselector: invalid level", "[thselector]")
{
    CHECK(select_error({"test", "-map-level", "1.5"}) == "invalid map level -- 1.5");
    CHECK(select_error({"test", "-map-level", "-1"}) == "invalid map level -- -1");
    CHECK(select_error({"test", "-map-level", "1e30"}) == "invalid map level -- 1e30");
    CHECK(select_error({"test", "-chapter-level", "0"}) == "invalid chapter level -- 0");
    CHECK(select_error({"test", "-chapter-level", "1e30"}) == "invalid chapter level -- 1e30");
}
