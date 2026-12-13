#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#else
#include <catch2/catch.hpp>
#endif
#include "icase.h"
#include "thchenc.h"
#include "thchencdata.h"
#include "thparse.h"
#include "thcsdata.h"
#include "thsvg.h"

#include <cmath>

using namespace std::string_literals;

TEST_CASE("icase_equal")
{
    const icase_equal comparator;
    REQUIRE(comparator("", ""));
    REQUIRE(comparator("hello", "hello"));
    REQUIRE(comparator("hello", "HELLO"s));
    REQUIRE(comparator("hElLo"s, "HELLO"));
    REQUIRE(comparator("HeLlo"s, "hello"s));

    REQUIRE_FALSE(comparator("hello", "world"));
    REQUIRE_FALSE(comparator("hello", "world!"));
    REQUIRE_FALSE(comparator("hello"s, "WORLD"s));
}

TEST_CASE("icase_less")
{
    const icase_less comparator;
    REQUIRE(comparator("hello", "world"));
    REQUIRE(comparator("hello", "World"));
    REQUIRE(comparator("Hello", "world"));
    REQUIRE(comparator("Hello", "World"));
    REQUIRE_FALSE(comparator("hello", "aworld"s));
    REQUIRE_FALSE(comparator("hello"s, "HELLO"));
    REQUIRE_FALSE(comparator("HELLO"s, "hello"s));
}

TEST_CASE("thstok")
{
    SECTION("case sensitive")
    {
        static const thstok test_data[] = {
            {"IJTSK03", TTCS_IJTSK03},
            {"JTSK", TTCS_JTSK},
            {"JTSK03", TTCS_JTSK03},
            {"LAT-LONG", TTCS_LAT_LONG},
            {"LONG-LAT", TTCS_LONG_LAT},
            {"OSGB:HA", TTCS_OSGB_HA},
            {"OSGB:HB", TTCS_OSGB_HB},
            {"OSGB:HC", TTCS_OSGB_HC},
            {"OSGB:HD", TTCS_OSGB_HD},
            {nullptr, TTCS_UNKNOWN}};

        SECTION("missing key") 
        {
            REQUIRE(thcasematch_token("not there", test_data) == TTCS_UNKNOWN);
        }

        auto values = GENERATE(from_range(std::begin(test_data), std::end(test_data)-1));
        REQUIRE(thcasematch_token(values.s, test_data) == values.tok);
    }

    SECTION("case insensitive")
    {
        static const thstok test_data[] = {
            {"IJTSK03", TTCS_IJTSK03},
            {"JTSK", TTCS_JTSK},
            {"JTSK03", TTCS_JTSK03},
            {"LAT-LONG", TTCS_LAT_LONG},
            {"local", TTCS_LOCAL},
            {"LONG-LAT", TTCS_LONG_LAT},
            {"OSGB:HA", TTCS_OSGB_HA},
            {"OSGB:HB", TTCS_OSGB_HB},
            {"OSGB:HC", TTCS_OSGB_HC},
            {"OSGB:HD", TTCS_OSGB_HD},
            {nullptr, TTCS_UNKNOWN}};

        SECTION("missing key")
        {
            REQUIRE(thcasematch_token("not there", test_data) == TTCS_UNKNOWN);
        }
        
        auto values = GENERATE(from_range(std::begin(test_data), std::end(test_data)-1));
        REQUIRE(thcasematch_token(values.s, test_data) == values.tok);
    }
}

TEST_CASE("sanitize_xml_id", "[string]")
{
    CHECK(sanitize_xml_id("") == "_");
    CHECK(sanitize_xml_id("1a") == "_1a");
    CHECK(sanitize_xml_id("a1") == "a1");
    CHECK(sanitize_xml_id(":a1_:") == ":a1_:");
    CHECK(sanitize_xml_id("@a/b") == "_a_b");
    CHECK(sanitize_xml_id("!@#$%^&*()[X]") == "___________X_");
}

TEST_CASE("thdecode")
{
    CHECK(thdecode(TT_UTF_8, "äbc") == "\xC3\xA4" "bc");
    CHECK(thdecode(TT_ISO8859_1, "äbc") == "\xE4" "bc");
}

TEST_CASE("thencode")
{
    CHECK(thencode("äbc", TT_UTF_8) == "\xC3\xA4" "bc");
    CHECK(thencode("\xE4" "bc", TT_ISO8859_1) == "\xC3\xA4" "bc");
}

TEST_CASE("thdecode_tex")
{
    CHECK(thdecode_tex("") == "");
    CHECK(thdecode_tex("plain text") == "plain text");
    CHECK(thdecode_tex(R"(%_&$#@~`^*\{}|")") == R"(\%\_\&\$\#\@\~\`\^\*\\\{\}\|\")");
    CHECK(thdecode_tex("room_1 & 50%") == R"(room\_1 \& 50\%)");
    CHECK(thdecode_tex("caf\xC3\xA9") == "caf\xC3\xA9");
}

TEST_CASE("thdecode_sql")
{
    CHECK(thdecode_sql("") == "NULL");
    CHECK(thdecode_sql("SELECT Lorem FROM Ipsum;") == "'SELECT Lorem FROM Ipsum;'");
    CHECK(thdecode_sql("Let's test quotes.") == "'Let''s test quotes.'");
    CHECK(thdecode_sql("'''''") == "''''''''''''");
}

TEST_CASE("thdecode_mp")
{
    CHECK(thdecode_mp("") == "");
    CHECK(thdecode_mp("plain text") == "plain text");
    CHECK(thdecode_mp("a\tb\nc") == "a b c");
    CHECK(thdecode_mp("say \"hello\"") == "say \"&dtto&\"hello\"&dtto&\"");
    CHECK(thdecode_mp("caf\xC3\xA9") == "caf\xC3\xA9");
    CHECK(thdecode_mp("caf\xC3\xA9\t\"x\"\nend") == "caf\xC3\xA9 \"&dtto&\"x\"&dtto&\" end");
}

TEST_CASE("thdecode_arg")
{
    CHECK(thdecode_arg("") == "");
    CHECK(thdecode_arg("plain-argument") == "plain-argument");
    CHECK(thdecode_arg("caf\xC3\xA9") == "caf\xC3\xA9");
    CHECK(thdecode_arg("with space") == R"("with space")");
    CHECK(thdecode_arg(R"(say "hello")") == R"("say ""hello""")");
    CHECK(thdecode_arg("line\tbreak\n") == "\"line\tbreak\n\"");
    CHECK(thdecode_arg("control\x01byte") == "\"control\x01byte\"");
}

// value parsed by thparse_double_dms(), NaN if it is not a number
static double dms_value(const char * src)
{
    int sv = TT_SV_UNKNOWN;
    double dv = 0.0;
    thparse_double_dms(sv, dv, src);
    return (sv == TT_SV_NUMBER) ? dv : std::nan("");
}

TEST_CASE("thparse_double_dms")
{
    CHECK(dms_value("12") == 12.0);
    CHECK(dms_value("-12.5") == -12.5);
    CHECK(dms_value("1:30") == 1.5);
    CHECK(dms_value("-1:30") == -1.5);
    CHECK(dms_value("1:30:36") == 1.5 + 36.0 / 3600.0);
    CHECK(dms_value("-1:30:36") == -1.5 - 36.0 / 3600.0);

    // zero degrees: the sign of the degree part applies to minutes and seconds
    CHECK(dms_value("0:30") == 0.5);
    CHECK(dms_value("+0:30") == 0.5);
    CHECK(dms_value("-0:30") == -0.5);
    CHECK(dms_value("0:30:36") == 0.5 + 36.0 / 3600.0);
    CHECK(dms_value("-0:30:36") == -0.5 - 36.0 / 3600.0);
    CHECK(dms_value("0:0:36") == 36.0 / 3600.0);
    CHECK(dms_value("+0:0:36") == 36.0 / 3600.0);
    CHECK(dms_value("-0:0:36") == -36.0 / 3600.0);

    // degrees outside the int range
    CHECK(dms_value("1e10:30") == 1e10 + 0.5);

    // invalid
    CHECK(std::isnan(dms_value("0.5:30")));
    CHECK(std::isnan(dms_value("0:30.5:36")));
    CHECK(std::isnan(dms_value("0:-30")));
    CHECK(std::isnan(dms_value("0:30:-36")));
    CHECK(std::isnan(dms_value("0:30:36:1")));
}
