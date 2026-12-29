#include "thmpsource.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

static const char * const mpfile =
  "def beginfig(expr c) =\n"           // 1
  "enddef;\n"                          // 2
  "beginfig(1);\n"                     // 3
  "p_legend(1);\n"                     // 4
  "endfig;\n"                          // 5
  "%scrap: cave.th [12] -- s1@test\n"  // 6
  "beginfig(2);\n"                     // 7
  "draw_upscrap(1)(1,((0,0)\n"         // 8
  "%object: cave.th [20] -- line\n"    // 9
  "l_pit(((0,0)\n"                     // 10
  " -- (10.00,0.00)\n"                 // 11
  "));\n"                              // 12
  "%end object\n"                      // 13
  "p_station(1);\n"                    // 14
  "endfig;\n"                          // 15
  "%end scrap\n"                       // 16
  "end;\n";                            // 17

static std::string find(const std::string & log, const long written = 100)
{
  std::istringstream logs(log), mpfs(mpfile);
  return thmpsource_find(logs, mpfs, [written](long figure) { return figure <= written; });
}

TEST_CASE("thmpsource_find: error in the log", "[thmpsource]")
{
  const std::string error = "This is MetaPost\n(data.mp [1]\n! Improper type.\n<to be read again> \n                   ;\n";
  const std::string line_source = "cave.th [20] -- error while drawing line in scrap s1@test";
  const std::string scrap_source = "cave.th [12] -- error while drawing scrap s1@test";

  CHECK(find(error + "l.12 ))\n       ;\n") == line_source);
  CHECK(find(error + "l.12 ))\r\n       ;\r\n") == line_source);
  // a long line is shortened from the left
  CHECK(find(error + "l.11 ...00,0.00\n               )\n") == line_source);
  CHECK(find(error + "l.8 draw_upscrap(1)\n") == scrap_source);
  CHECK(find(error + "l.14 p_station(1)\n") == scrap_source);
  // the first error counts
  CHECK(find(error + "l.12 ))\n! Next.\nl.8 draw\n") == line_source);

  // outside of all scraps
  CHECK(find(error + "l.4 p_legend(1)\n") == "");
  CHECK(find(error + "l.17 end\n") == "");
  // line numbers of another file
  CHECK(find(error + "l.12 xyz\n") == "");
  CHECK(find(error + "l.200 xyz\n") == "");
  // no line number, or no number of an error
  CHECK(find(error) == "");
  CHECK(find("l.12 ))\n") == "");
}

TEST_CASE("thmpsource_find: MetaPost stopped without an error", "[thmpsource]")
{
  const std::string log = "This is MetaPost\n";
  CHECK(find(log, 0) == "");
  CHECK(find(log, 1) == "cave.th [12] -- error while drawing scrap s1@test");
  CHECK(find(log, 2) == "");
  // nothing written to the log before MetaPost was killed
  CHECK(find("", 1) == "cave.th [12] -- error while drawing scrap s1@test");
}

TEST_CASE("thmpsource_find: MetaPost did not start", "[thmpsource]")
{
  std::ifstream log("no-such-file.log");
  std::istringstream mpfs(mpfile);
  CHECK(thmpsource_find(log, mpfs, [](long) { return false; }) == "");
}

TEST_CASE("thmpsource_clean", "[thmpsource]")
{
  namespace fs = std::filesystem;
  const fs::path dir = "utest-thmpsource";
  fs::remove_all(dir);
  REQUIRE(fs::create_directory(dir));
  for (const auto * name : {"data.log", "data.1", "data.23", "data.", "data.mp", "data.1bg", "data.tex", "xdata.1", "data.log1"})
    std::ofstream(dir / name) << "x";
  thmpsource_clean(dir);
  for (const auto * name : {"data.log", "data.1", "data.23"})
    CHECK_FALSE(fs::exists(dir / name));
  for (const auto * name : {"data.", "data.mp", "data.1bg", "data.tex", "xdata.1", "data.log1"})
    CHECK(fs::exists(dir / name));
  fs::remove_all(dir);
  CHECK_NOTHROW(thmpsource_clean(dir));
}

TEST_CASE("thmpsource: marks written to the file are found", "[thmpsource]")
{
  std::unique_ptr<FILE, int (*)(FILE *)> file(std::tmpfile(), &std::fclose);
  REQUIRE(file);
  thmpsource_begin_scrap(file.get(), "a -- b.th [1]", "s@x");
  std::fputs("beginfig(1);\n", file.get());
  thmpsource_begin_object(file.get(), "a -- b.th [2]", "point");
  std::fputs("p_a;\n", file.get());
  thmpsource_end_object(file.get());
  std::fputs("p_b;\n", file.get());
  thmpsource_end_scrap(file.get());
  std::fputs("p_c;\n", file.get());
  REQUIRE(std::fseek(file.get(), 0, SEEK_SET) == 0);
  std::string text;
  for (int c; (c = std::fgetc(file.get())) != EOF;)
    text += static_cast<char>(c);

  const auto source = [&text](const char * errline) {
    std::istringstream log(std::string("! E.\n") + errline), mpf(text);
    return thmpsource_find(log, mpf, [](long) { return true; });
  };
  CHECK(source("l.4 p_a") == "a -- b.th [2] -- error while drawing point in scrap s@x");
  CHECK(source("l.6 p_b") == "a -- b.th [1] -- error while drawing scrap s@x");
  CHECK(source("l.8 p_c") == "");
}
