#include "thpdfnames.h"
#include "thtexfonts.h"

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

TEST_CASE("thpdfnames_plain_text")
{
    CHECK(thpdfnames_plain_text("a<br>b<thsp>c") == "a b c");
    CHECK(thpdfnames_plain_text("<center><size:80%><it>text") == "text");
    CHECK(thpdfnames_plain_text("depth < 10 m") == "depth < 10 m");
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

namespace {

// station which is written only because of its bookmark
thpdfname make_station(const std::string & name, double x, unsigned group, const std::string & text)
{
    auto n = make_name(name, x, 10);
    n.searchable = false;
    n.bookmarks = group;
    n.text = text;
    return n;
}

// continuation drawn in the scrap, with its nearest station
thpdfname make_point(unsigned id, double x, const std::string & text, const std::string & station)
{
    auto n = make_station("", x, TT_PDFBOOKMARK_CONTINUATIONS, text);
    n.dest = "point:" + std::to_string(id);
    n.point = id;
    n.station = station;
    return n;
}

std::string bookmarks(const thpdfnames & names)
{
    std::ostringstream s;
    names.write_bookmarks(s, 0);
    return s.str();
}

// the bookmark exists and has exactly this title
bool has_title(const std::string & str, const std::string & title)
{
    return contains(str, "\\ne\\376\\ne\\377" + utf2texoctal(title) + "}");
}

}

TEST_CASE("thpdfnames: bookmarks")
{
    thpdfnames names;
    names.add_page(0, 0, 0, 500, 100, 0);
    names.add_name(make_station("2@s", 10, TT_PDFBOOKMARK_COMMENTS, ""));
    names.add_name(make_station("5@s", 30, TT_PDFBOOKMARK_NONE, ""));
    names.add_name(make_station("1@s", 20, TT_PDFBOOKMARK_CONTINUATIONS, "wetter crawl"));
    names.add_name(make_point(7, 21, "wet", "1@s"));
    names.add_name(make_point(8, 22, "", "1@s"));
    names.add_name(make_point(9, 23, "wetter crawl", "1@s"));
    names.add_name(make_point(10, 400, "far", "1@s"));
    names.add_name(make_point(11, 11, "other group", "2@s"));

    const auto s = bookmarks(names);
    INFO(s);
    CHECK(contains(s, "count -3 "));
    CHECK(contains(s, "\\pdfoutline goto name {2@s} count -1 "));

    // points close to a station from the same group are listed together with it, no text is lost or repeated
    CHECK(contains(s, "\\pdfoutline goto name {1@s} count 0 "));
    CHECK(has_title(s, "wetter crawl, wet (1@s)"));
    CHECK_FALSE(contains(s, "num 7 "));
    CHECK_FALSE(contains(s, "num 8 "));
    CHECK_FALSE(contains(s, "num 9 "));

    // other points have their own bookmarks
    CHECK(contains(s, "\\pdfoutline goto num 10 count 0 "));
    CHECK(has_title(s, "far (1@s)"));
    CHECK(contains(s, "\\pdfoutline goto num 11 count 0 "));
    CHECK(has_title(s, "other group (2@s)"));

    // no invisible text, destinations only for the bookmarks
    const auto p = page(names, 0);
    CHECK_FALSE(contains(p, "pdfxform"));
    CHECK(contains(p, "\\pdfdest name {1@s} fitr"));
    CHECK(contains(p, "\\pdfdest num 10 fitr"));
    CHECK_FALSE(contains(p, "num 7 "));
    CHECK_FALSE(contains(p, "5@s"));
    CHECK(names.get_page("5@s") == -1);
}

TEST_CASE("thpdfnames: bookmarks of points name only the stations which are in the PDF")
{
    auto unlisted = make_station("5@s", 30, TT_PDFBOOKMARK_NONE, "");

    thpdfnames names;
    names.add_page(0, 0, 0, 100, 100, 0);
    names.add_name(unlisted);
    names.add_name(make_point(1, 31, "lead", "5@s"));
    names.add_name(make_point(2, 80, "outside", "6@s"));
    names.add_name(make_station("6@s", 300, TT_PDFBOOKMARK_CONTINUATIONS, ""));
    names.add_name(make_point(3, 90, "alone", ""));
    auto s = bookmarks(names);
    INFO(s);
    CHECK(has_title(s, "lead"));
    CHECK(has_title(s, "outside"));
    CHECK(has_title(s, "alone"));
    CHECK_FALSE(contains(s, utf2texoctal("@")));

    // the same station with searchable-names on
    unlisted.searchable = true;
    names = {};
    names.add_page(0, 0, 0, 100, 100, 0);
    names.add_name(unlisted);
    names.add_name(make_point(1, 31, "lead", "5@s"));
    s = bookmarks(names);
    CHECK(has_title(s, "lead (5@s)"));
}

TEST_CASE("thpdfnames: a point isn't listed with a station on other page")
{
    // two neighbouring sheets 100 x 100 with overlap 10
    thpdfnames names;
    for (int i = 0; i < 2; i++) {
        names.add_page(i, i * 100 - 10, -10, 120, 120, 10);
        names.add_name(make_station("1@s", 95, TT_PDFBOOKMARK_CONTINUATIONS, "crawl"));
        names.add_name(make_point(1, 90, "same page", "1@s"));
        names.add_name(make_point(2, 105, "next page", "1@s"));
    }
    const auto s = bookmarks(names);
    INFO(s);
    CHECK(has_title(s, "crawl, same page (1@s)"));
    CHECK(has_title(s, "next page (1@s)"));
    CHECK(contains(page(names, 1), "\\pdfdest num 2 fitr"));
}
