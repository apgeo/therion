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

namespace {

void write_file(const std::string& name, const std::string& content)
{
    std::ofstream f(name, std::ios::binary);
    f << content;
}

std::vector<std::string> read_lines(const std::string& name)
{
    thinput inp;
    inp.set_file_name(name.c_str());
    inp.reset();
    std::vector<std::string> lines;
    const char * ln;
    while ((ln = inp.read_line()) != nullptr)
        lines.emplace_back(ln);
    return lines;
}

}

TEST_CASE("thinput: line continuation")
{
    const std::string fname = "utest-thinput-cont.th";
    write_file(fname, "survey s \\\n  -title x \\\n  -entrance 1\n\nendsurvey\n");
    const auto lines = read_lines(fname);
    REQUIRE(lines.size() == 2);
    REQUIRE(lines[0] == "survey s   -title x   -entrance 1");
    REQUIRE(lines[1] == "endsurvey");
    std::filesystem::remove(fname);
}

TEST_CASE("thinput: line continuation with CRLF line ends")
{
    const std::string fname = "utest-thinput-cont-crlf.th";
    write_file(fname, "survey s \\\r\n  -title x\r\n\r\nendsurvey \\\r\n\r\n");
    const auto lines = read_lines(fname);
    REQUIRE(lines.size() == 2);
    REQUIRE(lines[0] == "survey s   -title x");
    REQUIRE(lines[1] == "endsurvey ");
    std::filesystem::remove(fname);
}

TEST_CASE("thinput: line continuation followed by an empty line")
{
    const std::string fname = "utest-thinput-cont-empty.th";
    write_file(fname, "survey s \\\n\n-title x\n");
    const auto lines = read_lines(fname);
    REQUIRE(lines.size() == 2);
    REQUIRE(lines[0] == "survey s ");
    REQUIRE(lines[1] == "-title x");
    std::filesystem::remove(fname);
}

TEST_CASE("thinput: line continuation on the last line of a file")
{
    const std::string fname = "utest-thinput-cont-eof.th";

    SECTION("with a final newline") {
        write_file(fname, "survey s\nendsurvey \\\n");
        const auto lines = read_lines(fname);
        REQUIRE(lines.size() == 2);
        REQUIRE(lines[0] == "survey s");
        REQUIRE(lines[1] == "endsurvey ");
    }

    SECTION("without a final newline") {
        write_file(fname, "survey s\nendsurvey \\");
        const auto lines = read_lines(fname);
        REQUIRE(lines.size() == 2);
        REQUIRE(lines[0] == "survey s");
        REQUIRE(lines[1] == "endsurvey ");
    }

    std::filesystem::remove(fname);
}

TEST_CASE("thinput: line continuation does not reach past an included file")
{
    const std::string fname = "utest-thinput-cont-main.th";
    const std::string iname = "utest-thinput-cont-inc.th";
    write_file(fname, "survey s\ninput " + iname + "\nendsurvey\n");

    SECTION("with a final newline") {
        write_file(iname, "centreline \\\n");
        const auto lines = read_lines(fname);
        REQUIRE(lines.size() == 3);
        REQUIRE(lines[0] == "survey s");
        REQUIRE(lines[1] == "centreline ");
        REQUIRE(lines[2] == "endsurvey");
    }

    SECTION("followed by an empty line") {
        write_file(iname, "centreline \\\n\nendcentreline\n");
        const auto lines = read_lines(fname);
        REQUIRE(lines.size() == 4);
        REQUIRE(lines[0] == "survey s");
        REQUIRE(lines[1] == "centreline ");
        REQUIRE(lines[2] == "endcentreline");
        REQUIRE(lines[3] == "endsurvey");
    }

    SECTION("without a final newline") {
        write_file(iname, "centreline \\");
        const auto lines = read_lines(fname);
        REQUIRE(lines.size() == 3);
        REQUIRE(lines[0] == "survey s");
        REQUIRE(lines[1] == "centreline ");
        REQUIRE(lines[2] == "endsurvey");
    }

    std::filesystem::remove(fname);
    std::filesystem::remove(iname);
}
