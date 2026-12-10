#include "lxFile.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <cmath>
#include <cstdio>
#include <string>

namespace {

void write_file(const char * name, const std::string & text)
{
    FILE * f = fopen(name, "wb");
    REQUIRE(f != nullptr);
    REQUIRE(fwrite(text.data(), 1, text.size(), f) == text.size());
    fclose(f);
}

}

TEST_CASE("lxFile::ImportPLT")
{
    const char * fn = "utest-lxfile.plt";
    lxFile plt;

    SECTION("last line ends with a newline")
    {
        write_file(fn, "M 0 0 0 S1 P 1 1 1 1\n"
                       "D 10 0 0 S2 P 1 1 1 1\n");
        plt.ImportPLT(fn);
        CHECK(plt.m_error.empty());
        REQUIRE(plt.m_stations.size() == 2);
        CHECK(std::fabs(plt.m_stations.back().m_c[1] - 3.048) < 1e-9);
        REQUIRE(plt.m_shots.size() == 1);
        CHECK(plt.m_shots.front().m_sectionType.m_size == LXFILE_SHOT_SECTION_OVAL);
    }

    SECTION("no newline at the end")
    {
        write_file(fn, "M 0 0 0 S1 P 1 1 1 1\n"
                       "D 10 0 0 S2 P 1 1 1 1");
        plt.ImportPLT(fn);
        CHECK(plt.m_stations.size() == 2);
        REQUIRE(plt.m_shots.size() == 1);
        CHECK(plt.m_shots.front().m_sectionType.m_size == LXFILE_SHOT_SECTION_OVAL);
    }

    SECTION("Compass file with tabs, CRLF line ends and an end-of-file mark")
    {
        write_file(fn, "Z\t0\t32.81\t0\t0\t0\t0\r\n"
                       "\r\n"
                       "STEST\r\n"
                       "NX\tD\t1\t1\t2000\tC\r\n"
                       "M\t0\t0\t0\tS1\tP\t1\t1\t1\t1\r\n"
                       "D\t10\t0\t0\tS2\tP\t1\t1\t1\t1\r\n"
                       "D\t20\t0\t0\tS3\tP\t1\t1\t1\t1\r\n"
                       "X\t0\t32.81\t0\t0\t0\t0\r\n"
                       "\x1a");
        plt.ImportPLT(fn);
        CHECK(plt.m_stations.size() == 3);
        REQUIRE(plt.m_shots.size() == 2);
        CHECK(plt.m_shots.back().m_sectionType.m_size == LXFILE_SHOT_SECTION_OVAL);
    }

    SECTION("blank lines, a short line and a station without passage data")
    {
        write_file(fn, "\n"
                       "M 0 0\n"
                       "\n"
                       "M 0 0 0 S1 P 1 1 1 1\n"
                       "D 10 0 0 S2\n");
        plt.ImportPLT(fn);
        CHECK(plt.m_stations.size() == 2);
        REQUIRE(plt.m_shots.size() == 1);
        CHECK(plt.m_shots.front().m_sectionType.m_size == LXFILE_SHOT_SECTION_NONE);
    }

    std::remove(fn);
}
