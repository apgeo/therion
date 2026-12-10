#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include "lxImgIO.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

void write_file(const char * name, const std::vector<unsigned char> & bytes)
{
    FILE * f = fopen(name, "wb");
    REQUIRE(f != nullptr);
    if (!bytes.empty())
        REQUIRE(fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size());
    fclose(f);
}

std::vector<unsigned char> read_file(const char * name)
{
    std::vector<unsigned char> bytes;
    FILE * f = fopen(name, "rb");
    REQUIRE(f != nullptr);
    int c = 0;
    while ((c = fgetc(f)) != EOF)
        bytes.push_back(static_cast<unsigned char>(c));
    fclose(f);
    return bytes;
}

lxImageRGB test_image()
{
    lxImageRGB img(4, 2);
    for (size_t i = 0; i < img.data.size(); i += 3) {
        img.data[i] = 200;
        img.data[i + 1] = 100;
        img.data[i + 2] = 50;
    }
    return img;
}

}

TEST_CASE("lxRead_JPEG_file")
{
    const char * jpg = "utest-lximgio.jpg";
    const char * bad = "utest-lximgio-bad.jpg";

    SECTION("valid JPEG")
    {
        REQUIRE(lxWrite_JPEG_file(jpg, 90, test_image()));
        lxImageRGB img = lxRead_JPEG_file(jpg);
        CHECK(img.width == 4);
        CHECK(img.height == 2);
        REQUIRE(img.data.size() == 3 * 4 * 2);
        CHECK(std::abs(img.data[0] - 200) <= 8);
        CHECK(std::abs(img.data[1] - 100) <= 8);
        CHECK(std::abs(img.data[2] - 50) <= 8);
    }

    SECTION("PNG data")
    {
        write_file(bad, {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R'});
        lxImageRGB img = lxRead_JPEG_file(bad);
        CHECK(img.width == 0);
        CHECK(img.data.empty());
        CHECK(std::string(lxImgIOError) == "error reading JPEG file");
    }

    SECTION("empty file passed as an open stream")
    {
        write_file(bad, {});
        FILE * f = fopen(bad, "rb");
        REQUIRE(f != nullptr);
        lxImageRGB img = lxRead_JPEG_file("", f);
        CHECK(img.width == 0);
        CHECK(img.data.empty());
    }

    SECTION("truncated JPEG, then a valid one")
    {
        REQUIRE(lxWrite_JPEG_file(jpg, 90, test_image()));
        std::vector<unsigned char> bytes = read_file(jpg);
        REQUIRE(bytes.size() > 30);
        bytes.resize(30);
        write_file(bad, bytes);
        lxImageRGB img = lxRead_JPEG_file(bad);
        CHECK(img.width == 0);
        CHECK(img.data.empty());

        img = lxRead_JPEG_file(jpg);
        CHECK(img.width == 4);
        CHECK(img.height == 2);
    }

    std::remove(jpg);
    std::remove(bad);
}
