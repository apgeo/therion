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

// UTF-8 encoded characters used below
#define ZCARON "\xc5\xbd"
#define IACUTE "\xc3\xad"
#define YACUTE "\xc3\xbd"
#define EACUTE "\xc3\xa9"
#define NBSP "\xc2\xa0"  // no-break space
#define ZWSP "\xe2\x80\x8b"  // zero width space
#define IDSP "\xe3\x80\x80"  // ideographic space
#define BOM "\xef\xbb\xbf"  // byte order mark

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

TEST_CASE("thinput: trailing non-ASCII letters are kept")
{
    REQUIRE(read_lines("survey t -title " ZCARON "ab" IACUTE "\n"
                       "team Mal" YACUTE " \t\r\n") ==
            lines_t{"survey t -title " ZCARON "ab" IACUTE, "team Mal" YACUTE});
}

TEST_CASE("thinput: trailing Unicode white space is trimmed")
{
    REQUIRE(read_lines("team Mal" YACUTE NBSP "\n") == lines_t{"team Mal" YACUTE});
    REQUIRE(read_lines("1 2 10 0 0" ZWSP "\n") == lines_t{"1 2 10 0 0"});
    REQUIRE(read_lines("endsurvey " IDSP NBSP " " BOM "\r\n") == lines_t{"endsurvey"});
    // a line of white space only is an empty line
    REQUIRE(read_lines(NBSP "\nendsurvey\n") == lines_t{"endsurvey"});
    // line continuation followed by white space
    REQUIRE(read_lines("survey s \\" NBSP "\n-title x\n") == lines_t{"survey s -title x"});
    // a character ending in the same byte as a no-break space is kept
    REQUIRE(read_lines("x \xe0\xa0\xa0\n") == lines_t{"x \xe0\xa0\xa0"});
}

TEST_CASE("thinput: trailing white space in an 8-bit encoding")
{
    // ISO 8859-2: Z with caron = 0xAE, i acute = 0xED, no-break space = 0xA0
    REQUIRE(read_lines("encoding iso8859-2\nsurvey t -title \xae" "ab\xed\xa0\n") ==
            lines_t{"survey t -title \xae" "ab\xed"});
    // 0xC2 is a letter here, only the no-break space is trimmed
    REQUIRE(read_lines("encoding iso8859-2\nteam x\xc2\xa0\n") == lines_t{"team x\xc2"});
}

TEST_CASE("thinput: UTF-8 byte order mark at the beginning of a file")
{
    REQUIRE(read_lines(BOM "\nsurvey s\n") == lines_t{"survey s"});
    REQUIRE(read_lines(BOM "# comment\nsurvey s\n") == lines_t{"survey s"});
    REQUIRE(read_lines(BOM "survey s\n") == lines_t{"survey s"});
    REQUIRE(read_lines(BOM "\n# comment\nlanguage en\n", false) == lines_t{"language en"});
    REQUIRE(read_lines(BOM "# comment\nlanguage en\n", false) == lines_t{"language en"});
}

TEST_CASE("thinput: comment detection without command sensitivity")
{
    // a line starting with a non-ASCII character followed by '#' is not a comment
    REQUIRE(read_lines("# comment\n" EACUTE "#1\n  # comment\n" NBSP "# comment\n", false) ==
            lines_t{EACUTE "#1"});
}
