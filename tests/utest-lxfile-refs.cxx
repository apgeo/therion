#include "lxFile.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>

namespace {

lxFileDataPtr make_ptr(lxFileSizeT position, lxFileSizeT size)
{
  lxFileDataPtr ptr;
  ptr.m_position = position;
  ptr.m_size = size;
  return ptr;
}

// A file in the temp directory, with a name unique to this run.
std::string lox_name()
{
  static const std::string path = (std::filesystem::temp_directory_path() /
    ("utest-lxfile-refs-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".lox")).string();
  return path;
}

}

TEST_CASE("lxFileData pointers outside the data")
{
  lxFileData data;
  const lxFileDataPtr abc = data.AppendStr("abc");
  const uint8_t raw[] = {'d', 'e', 'f'};
  const lxFileDataPtr def = data.AppendData(raw, sizeof(raw));
  REQUIRE(data.m_data.size() == 7);

  CHECK(std::string(data.GetString(abc)) == "abc");
  CHECK(data.GetData(abc) == data.m_data.data());

  // past the end of the data
  CHECK(data.GetData(make_ptr(8, 4)) == nullptr);
  CHECK(data.GetData(make_ptr(0xfffffff0, 0x20)) == nullptr);
  CHECK(std::string(data.GetString(make_ptr(1000, 2))) == "");
  CHECK(data.GetTmpFile(make_ptr(5, 100)) == nullptr);

  // a string without a terminating zero before the end of the data
  CHECK(std::string(data.GetString(def)) == "");
  CHECK(std::string(data.GetString(make_ptr(5, 4))) == "");

  // a string that ends with a zero inside the data, whatever its size says
  CHECK(std::string(data.GetString(make_ptr(0, 2))) == "abc");
  CHECK(std::string(data.GetString(make_ptr(1, 100))) == "bc");
}

TEST_CASE("lxFile::ImportLOX references that are not there")
{
  const std::string fn = lox_name();
  lxFile out;
  lxFileSurvey * sv = out.NewSurvey();
  sv->m_namePtr = out.m_surveysData.AppendStr("test");
  for (int i = 0; i < 4; i++) {
    lxFileStation * st = out.NewStation();
    st->m_namePtr = out.m_stationsData.AppendStr(std::to_string(i + 1).c_str());
    st->m_c[0] = 10.0 * i;
  }
  lxFileShot * sh = out.NewShot();
  sh->m_from = 0;
  sh->m_to = 1;

  // scrap: three points and one triangle; like therion, the points,
  // triangles and altitudes are stored as raw arrays
  const double pts[9] = {0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0};
  const uint32_t tri[3] = {0, 1, 2};
  lxFileScrap sc;
  sc.m_numPoints = 3;
  sc.m_pointsPtr = out.m_scrapsData.AppendData(reinterpret_cast<const uint8_t *>(pts), sizeof(pts));
  sc.m_num3Angles = 1;
  sc.m_3AnglesPtr = out.m_scrapsData.AppendData(reinterpret_cast<const uint8_t *>(tri), sizeof(tri));
  out.m_scraps.push_back(sc);

  // surface: 2 x 2 altitudes
  const double alt[4] = {0.0, 0.0, 0.0, 5.0};
  lxFileSurface sf;
  sf.m_width = 2;
  sf.m_height = 2;
  sf.m_dataPtr = out.m_surfacesData.AppendData(reinterpret_cast<const uint8_t *>(alt), sizeof(alt));
  out.m_surfaces.push_back(sf);

  // surface texture
  const uint8_t img[] = {1, 2, 3, 4, 5, 6, 7, 8};
  lxFileSurfaceBitmap bm;
  bm.m_type = LXFILE_BITMAP_JPEG;
  bm.m_dataPtr = out.m_surfaceBitmapsData.AppendData(img, sizeof(img));
  out.m_surfaceBitmaps.push_back(bm);

  lxFile lox;

  SECTION("valid references")
  {
    out.ExportLOX(fn.c_str());
    lox.ImportLOX(fn.c_str());
    CHECK(lox.m_error.empty());
    CHECK(lox.m_stations.size() == 4);
    CHECK(lox.m_shots.size() == 1);
    CHECK(lox.m_scraps.size() == 1);
    CHECK(lox.m_surfaces.size() == 1);
    CHECK(lox.m_surfaceBitmaps.size() == 1);
  }

  SECTION("station and shot in a survey that is not there")
  {
    // loaded as before, shown under the first survey
    out.m_stations.back().m_surveyId = 5;
    out.m_shots.back().m_surveyId = 5;
    out.ExportLOX(fn.c_str());
    lox.ImportLOX(fn.c_str());
    CHECK(lox.m_error.empty());
    CHECK(lox.m_stations.size() == 4);
    CHECK(lox.m_shots.size() == 1);
  }

  SECTION("file without surveys")
  {
    out.m_surveys.clear();
    out.ExportLOX(fn.c_str());
    lox.ImportLOX(fn.c_str());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_stations.empty());
    CHECK(lox.m_shots.empty());
    CHECK(lox.m_scraps.empty());
  }

  SECTION("file without stations")
  {
    out.m_stations.clear();
    out.ExportLOX(fn.c_str());
    lox.ImportLOX(fn.c_str());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_shots.empty());
  }

  SECTION("shots to a station that is not there")
  {
    // without passage dimensions: loaded as before
    sh = out.NewShot();
    sh->m_from = 1;
    sh->m_to = 0x7fffffff;
    // with passage dimensions: left out
    sh = out.NewShot();
    sh->m_from = 0x7fffffff;
    sh->m_to = 2;
    sh->m_sectionType = LXFILE_SHOT_SECTION_OVAL;
    out.ExportLOX(fn.c_str());
    lox.ImportLOX(fn.c_str());
    CHECK(!lox.m_error.empty());
    REQUIRE(lox.m_shots.size() == 2);
    CHECK(lox.m_shots.back().m_to.m_size == 0x7fffffff);
  }

  SECTION("scrap triangle with a point that is not there")
  {
    const uint32_t bad[3] = {0, 1, 3};
    sc.m_3AnglesPtr = out.m_scrapsData.AppendData(reinterpret_cast<const uint8_t *>(bad), sizeof(bad));
    out.m_scraps.push_back(sc);
    out.ExportLOX(fn.c_str());
    lox.ImportLOX(fn.c_str());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_scraps.size() == 1);
  }

  SECTION("scrap with more points than data")
  {
    sc.m_numPoints = 5;
    out.m_scraps.push_back(sc);
    out.ExportLOX(fn.c_str());
    lox.ImportLOX(fn.c_str());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_scraps.size() == 1);
  }

  SECTION("scrap data outside the data block")
  {
    sc.m_pointsPtr.m_position = 0x7ffffff0;
    out.m_scraps.push_back(sc);
    out.ExportLOX(fn.c_str());
    lox.ImportLOX(fn.c_str());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_scraps.size() == 1);
  }

  SECTION("surface larger than its data")
  {
    out.m_surfaces.front().m_width = 0x10000;
    out.m_surfaces.front().m_height = 0x10000;
    out.ExportLOX(fn.c_str());
    lox.ImportLOX(fn.c_str());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_surfaces.empty());
  }

  SECTION("second surface larger than its data")
  {
    // loch shows only the first surface: loaded as before
    lxFileSurface big = out.m_surfaces.front();
    big.m_width = 0x10000;
    big.m_height = 0x10000;
    out.m_surfaces.push_back(big);
    out.ExportLOX(fn.c_str());
    lox.ImportLOX(fn.c_str());
    CHECK(lox.m_error.empty());
    CHECK(lox.m_surfaces.size() == 2);
  }

  SECTION("station name outside the data")
  {
    out.m_stations.back().m_namePtr.m_position = 1000;
    out.ExportLOX(fn.c_str());
    lox.ImportLOX(fn.c_str());
    CHECK(!lox.m_error.empty());
    REQUIRE(lox.m_stations.size() == 4);
    CHECK(std::string(lox.m_stationsData.GetString(lox.m_stations.back().m_namePtr)) == "");
  }

  SECTION("texture outside the data")
  {
    out.m_surfaceBitmaps.front().m_dataPtr.m_size = 100;
    out.ExportLOX(fn.c_str());
    lox.ImportLOX(fn.c_str());
    CHECK(!lox.m_error.empty());
    REQUIRE(lox.m_surfaceBitmaps.size() == 1);
    CHECK(lox.m_surfaceBitmapsData.GetTmpFile(lox.m_surfaceBitmaps.front().m_dataPtr) == nullptr);
  }

  std::remove(fn.c_str());
}
