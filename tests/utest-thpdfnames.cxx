#include "thpdfnames.h"

#include <limits>
#include <sstream>
#include <string>

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

namespace {

thpdfname make_name(const std::string & name, double x, double y)
{
    thpdfname n;
    n.name = name;
    n.dest = name;
    n.x = x;
    n.y = y;
    return n;
}

std::string page(const thpdfnames & names, int id)
{
    std::ostringstream s;
    names.write_page(s, id);
    return s.str();
}

bool contains(const std::string & str, const std::string & what)
{
    return str.find(what) != std::string::npos;
}

}

TEST_CASE("thpdfnames_string")
{
    CHECK(thpdfnames_string("A_1.bc-2@sub.cave_x") == "A_1.bc-2@sub.cave_x");
    CHECK(thpdfnames_string("1'+*,/") == "1'+*,/");
    CHECK(thpdfnames_string("(%#\\{") == "\\ne\\050\\ne\\045\\ne\\043\\ne\\134\\ne\\173");
    CHECK(thpdfnames_string("\xC3\xA1") == "\\ne\\303\\ne\\241");
}

TEST_CASE("thpdfnames: destination is on the page where the place is not in the overlap")
{
    // two neighbouring sheets 100 x 100 with overlap 10
    thpdfnames names;
    names.add_page(7, -10, -10, 120, 120, 10);
    names.add_name(make_name("1@s", 105, 50));
    names.add_name(make_name("2@s", 50, 50));
    names.add_name(make_name("3@s", 150, 50));
    names.add_name(make_name("4@s", 109, 50));
    names.add_page(8, 90, -10, 120, 120, 10);
    names.add_name(make_name("1@s", 105, 50));
    names.add_name(make_name("2@s", 50, 50));
    names.add_name(make_name("3@s", 150, 50));

    CHECK(names.get_page("1@s") == 8);
    CHECK(names.get_page("2@s") == 7);
    CHECK(names.get_page("3@s") == 8);
    CHECK(names.get_page("4@s") == 7);   // the other page doesn't show it
    CHECK(names.get_page("5@s") == -1);

    // position on the page: 115 (minus half of the view) and 60
    CHECK(contains(page(names, 7), "(1@s)"));
    CHECK_FALSE(contains(page(names, 7), "name {1@s}"));
    CHECK(contains(page(names, 8), "(1@s)"));
    CHECK(contains(page(names, 8), "\\kern-98.5bp\\pdfdest name {1@s} fitr width 227bp height 173.5bp depth 53.5bp\\kern--98.5bp"));
    CHECK_FALSE(contains(page(names, 7), "3@s"));
    CHECK(page(names, 9).empty());
}

TEST_CASE("thpdfnames: undefined coordinates are ignored")
{
    thpdfnames names;
    names.add_page(0, 0, 0, 100, 100, -10);
    names.add_name(make_name("1@s", std::numeric_limits<double>::quiet_NaN(), 0));
    names.add_name(make_name("2@s", -5, 105));
    names.add_name(make_name("3@s", -15, 0));
    CHECK(names.get_page("1@s") == -1);
    CHECK(names.get_page("2@s") == 0);
    CHECK(names.get_page("3@s") == -1);
}

TEST_CASE("thpdfnames: names at the same position")
{
    thpdfnames names;
    names.add_page(0, 0, 0, 100, 100, 0);
    names.add_name(make_name("1@a", 10, 50));
    names.add_name(make_name("1@a", 10.3, 49.4));  // the same station in the next scrap
    names.add_name(make_name("5@b", 10, 50));
    const auto s = page(names, 0);
    CHECK(s.find("(1@a)") == s.rfind("(1@a)"));
    CHECK(contains(s, "1 0 0 1 50 48.6 Tm (1@a)"));
    CHECK(contains(s, "1 0 0 1 50 44.6 Tm (5@b)"));
}

TEST_CASE("thpdfnames: many names")
{
    thpdfnames names;
    names.add_page(0, 0, 0, 1000, 1000, 0);
    for (int i = 0; i < 12000; i++)
        names.add_name(make_name(std::to_string(i) + "@s", i % 100 * 10, i / 100 * 5));
    const auto s = page(names, 0);

    // glyphs of Courier have to be wider than 3 bp: 0.6 * 4 * 129.17 / 100
    CHECK(contains(s, "/ThF 4 Tf 129.17 Tz"));

    // more smaller boxes
    std::size_t boxes = 0, texts = 0;
    for (auto i = s.find("\\pdfxform"); i != s.npos; i = s.find("\\pdfxform", i + 1)) boxes++;
    for (auto i = s.find(") Tj"); i != s.npos; i = s.find(") Tj", i + 1)) texts++;
    CHECK(boxes == 3);
    CHECK(texts == 12000);
}
