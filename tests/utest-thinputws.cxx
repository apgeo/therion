#include "thinput.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

// UTF-8 byte order mark
#define BOM "\xef\xbb\xbf"

namespace {

const std::string fname = "utest-thinputws.th";

std::vector<std::string> read_lines(const std::string& content, bool cmd_sensitive = true)
{
    {
        std::ofstream f(fname, std::ios::binary);
        f << content;
    }
    thinput inp;
    inp.set_cmd_sensitivity(cmd_sensitive);
    inp.set_file_name(fname.c_str());
    inp.reset();
    std::vector<std::string> lines;
    const char * ln;
    while ((ln = inp.read_line()) != nullptr)
        lines.emplace_back(ln);
    std::filesystem::remove(fname);
    return lines;
}

using lines_t = std::vector<std::string>;

}

TEST_CASE("thinput: UTF-8 byte order mark at the beginning of a file")
{
    REQUIRE(read_lines(BOM "\nsurvey s\n") == lines_t{"survey s"});
    REQUIRE(read_lines(BOM "# comment\nsurvey s\n") == lines_t{"survey s"});
    REQUIRE(read_lines(BOM "survey s\n") == lines_t{"survey s"});
    REQUIRE(read_lines(BOM "\n# comment\nlanguage en\n", false) == lines_t{"language en"});
    REQUIRE(read_lines(BOM "# comment\nlanguage en\n", false) == lines_t{"language en"});
}
