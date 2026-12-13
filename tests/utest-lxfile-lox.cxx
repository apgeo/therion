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
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

// A file in the temp directory, with a name unique to this run.
const char * lox_name()
{
  static const std::string path = (std::filesystem::temp_directory_path() /
    ("utest-lxfile-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".lox")).string();
  return path.c_str();
}

// One survey, three stations in a line and two shots between them.
std::vector<char> make_lox()
{
  lxFile lox;
  lxFileSurvey * sv = lox.NewSurvey();
  sv->m_parent = 0;
  sv->m_namePtr = lox.m_surveysData.AppendStr("test");
  for (int i = 0; i < 3; i++) {
    lxFileStation * st = lox.NewStation();
    st->m_surveyId = 0;
    st->m_namePtr = lox.m_stationsData.AppendStr(std::to_string(i + 1).c_str());
    st->m_c[0] = 10.0 * i;
  }
  for (int i = 0; i < 2; i++) {
    lxFileShot * sh = lox.NewShot();
    sh->m_from = i;
    sh->m_to = i + 1;
    sh->m_surveyId = 0;
  }
  lox.ExportLOX(lox_name());
  REQUIRE(lox.m_error.empty());
  std::ifstream f(lox_name(), std::ios::binary);
  return std::vector<char>(std::istreambuf_iterator<char>(f), {});
}

void write_lox(const std::vector<char> & data)
{
  FILE * f = fopen(lox_name(), "wb");
  REQUIRE(f != nullptr);
  REQUIRE(fwrite(data.data(), 1, data.size(), f) == data.size());
  fclose(f);
}

uint32_t get_u32(const std::vector<char> & data, size_t pos)
{
  REQUIRE(pos + 4 <= data.size());
  uint32_t v = 0;
  for (size_t i = 0; i < 4; i++)
    v |= uint32_t(uint8_t(data[pos + i])) << (8 * i);
  return v;
}

void set_u32(std::vector<char> & data, size_t pos, uint32_t v)
{
  REQUIRE(pos + 4 <= data.size());
  for (size_t i = 0; i < 4; i++)
    data[pos + i] = char((v >> (8 * i)) & 0xff);
}

// Offset of the n-th chunk header (type, record bytes, record count, data bytes).
size_t chunk_offset(const std::vector<char> & data, int n)
{
  size_t pos = 0;
  for (int i = 0; i < n; i++)
    pos += 16 + get_u32(data, pos + 4) + get_u32(data, pos + 12);
  return pos;
}

}

TEST_CASE("lxFile::ImportLOX")
{
  std::vector<char> data = make_lox();
  REQUIRE(get_u32(data, chunk_offset(data, 0)) == 1);  // surveys
  REQUIRE(get_u32(data, chunk_offset(data, 1)) == 2);  // stations
  REQUIRE(get_u32(data, chunk_offset(data, 2)) == 3);  // shots
  REQUIRE(chunk_offset(data, 3) == data.size());
  lxFile lox;

  SECTION("valid file")
  {
    lox.ImportLOX(lox_name());
    CHECK(lox.m_error.empty());
    CHECK(lox.m_surveys.size() == 1);
    REQUIRE(lox.m_stations.size() == 3);
    CHECK(lox.m_stations.back().m_c[0].m_num == 20.0);
    CHECK(std::string(lox.m_stationsData.GetString(lox.m_stations.back().m_namePtr)) == "3");
    REQUIRE(lox.m_shots.size() == 2);
    CHECK(lox.m_shots.back().m_to.m_size == 2);
  }

  SECTION("record count larger than the records")
  {
    set_u32(data, chunk_offset(data, 0) + 8, 100);
    write_lox(data);
    lox.ImportLOX(lox_name());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_surveys.empty());
  }

  SECTION("huge record count")
  {
    set_u32(data, chunk_offset(data, 1) + 8, 0xffffffff);
    write_lox(data);
    lox.ImportLOX(lox_name());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_stations.empty());
  }

  SECTION("record size larger than the file")
  {
    const size_t pos = chunk_offset(data, 1);
    set_u32(data, pos + 4, 52 * 0x1000000);
    set_u32(data, pos + 8, 0x1000000);
    write_lox(data);
    lox.ImportLOX(lox_name());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_stations.empty());
  }

  SECTION("data size larger than the file")
  {
    set_u32(data, chunk_offset(data, 1) + 12, 0xf0000000);
    write_lox(data);
    lox.ImportLOX(lox_name());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_stations.empty());
  }

  SECTION("truncated file")
  {
    data.resize(chunk_offset(data, 2) + 20);
    write_lox(data);
    lox.ImportLOX(lox_name());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_stations.size() == 3);
    CHECK(lox.m_shots.empty());
  }

  SECTION("record count that wraps around when multiplied by the record size")
  {
    set_u32(data, chunk_offset(data, 1) + 8, 0x40000003);
    write_lox(data);
    lox.ImportLOX(lox_name());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_stations.empty());
  }

  SECTION("empty chunk with a payload")
  {
    // an empty station chunk whose record bytes are the station chunk
    const size_t pos = chunk_offset(data, 1);
    std::vector<char> hdr(16);
    set_u32(hdr, 0, 2);
    set_u32(hdr, 4, uint32_t(chunk_offset(data, 2) - pos));
    data.insert(data.begin() + pos, hdr.begin(), hdr.end());
    write_lox(data);
    lox.ImportLOX(lox_name());
    CHECK(!lox.m_error.empty());
    CHECK(lox.m_stations.empty());
  }

  std::remove(lox_name());
}

TEST_CASE("lxFile::ImportLOX all record types")
{
  lxFile out;
  lxFileSurvey * sv = out.NewSurvey();
  sv->m_namePtr = out.m_surveysData.AppendStr("test");
  sv->m_titlePtr = out.m_surveysData.AppendStr("Test");
  for (int i = 0; i < 3; i++) {
    lxFileStation * st = out.NewStation();
    st->m_namePtr = out.m_stationsData.AppendStr(std::to_string(i + 1).c_str());
    st->m_c[0] = 10.0 * i;
  }
  lxFileShot * sh = out.NewShot();
  sh->m_from = 0;
  sh->m_to = 1;
  sh->m_fLRUD[0] = 1.0;

  // scrap: three points and one triangle; like therion, the points,
  // triangles and altitudes are stored as raw arrays
  const double pts[9] = {0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0};
  const uint32_t tri[3] = {0, 1, 2};
  lxFileScrap sc;
  sc.m_id = 0;
  sc.m_surveyId = 0;
  sc.m_numPoints = 3;
  sc.m_pointsPtr = out.m_scrapsData.AppendData(reinterpret_cast<const uint8_t *>(pts), sizeof(pts));
  sc.m_num3Angles = 1;
  sc.m_3AnglesPtr = out.m_scrapsData.AppendData(reinterpret_cast<const uint8_t *>(tri), sizeof(tri));
  out.m_scraps.push_back(sc);

  // surface: 2 x 2 grid of altitudes
  const double alt[4] = {0.0, 0.0, 0.0, 5.0};
  lxFileSurface sf;
  sf.m_id = 0;
  sf.m_width = 2;
  sf.m_height = 2;
  sf.m_calib[2] = 1.0;
  sf.m_calib[5] = 1.0;
  sf.m_dataPtr = out.m_surfacesData.AppendData(reinterpret_cast<const uint8_t *>(alt), sizeof(alt));
  out.m_surfaces.push_back(sf);

  // surface bitmap: the image bytes are not decoded by the loader
  const uint8_t img[] = {1, 2, 3, 4, 5, 6, 7, 8};
  lxFileSurfaceBitmap bm;
  bm.m_surfaceId = 0;
  bm.m_type = LXFILE_BITMAP_JPEG;
  bm.m_calib[2] = 1.0;
  bm.m_dataPtr = out.m_surfaceBitmapsData.AppendData(img, sizeof(img));
  out.m_surfaceBitmaps.push_back(bm);

  out.ExportLOX(lox_name());
  REQUIRE(out.m_error.empty());

  lxFile lox;
  lox.ImportLOX(lox_name());
  CHECK(lox.m_error.empty());
  CHECK(lox.m_surveys.size() == 1);
  CHECK(lox.m_stations.size() == 3);
  CHECK(lox.m_shots.size() == 1);
  REQUIRE(lox.m_scraps.size() == 1);
  CHECK(lox.m_scraps.front().m_numPoints.m_size == 3);
  CHECK(lox.m_scraps.front().m_num3Angles.m_size == 1);
  REQUIRE(lox.m_surfaces.size() == 1);
  CHECK(lox.m_surfaces.front().m_width.m_size == 2);
  CHECK(lox.m_surfaces.front().m_calib[5].m_num == 1.0);
  REQUIRE(lox.m_surfaceBitmaps.size() == 1);
  CHECK(lox.m_surfaceBitmaps.front().m_dataPtr.m_size.m_size == sizeof(img));
  CHECK(lox.m_surveysData.m_data == out.m_surveysData.m_data);
  CHECK(lox.m_stationsData.m_data == out.m_stationsData.m_data);
  CHECK(lox.m_scrapsData.m_data == out.m_scrapsData.m_data);
  CHECK(lox.m_surfacesData.m_data == out.m_surfacesData.m_data);
  CHECK(lox.m_surfaceBitmapsData.m_data == out.m_surfaceBitmapsData.m_data);

  std::remove(lox_name());
}

TEST_CASE("lxFile::InterpolateMissingLRUD")
{
  lxFile lox;
  for (int i = 0; i < 3; i++) {
    lxFileStation * st = lox.NewStation();
    st->m_c[0] = 10.0 * i;
  }
  lxFileShot * sh = lox.NewShot();
  sh->m_from = 0;
  sh->m_to = 1;

  SECTION("valid ids")
  {
    lox.InterpolateMissingLRUD();
    CHECK(lox.m_shots.front().m_sectionType.m_size == LXFILE_SHOT_SECTION_OVAL);
    CHECK(lox.m_shots.front().m_fLRUD[0].m_num > 0.0);
  }

  SECTION("station id larger than the number of stations")
  {
    lox.m_stations.back().m_id = 100000;
    sh = lox.NewShot();
    sh->m_from = 1;
    sh->m_to = 100000;
    lox.InterpolateMissingLRUD();
    CHECK(lox.m_shots.front().m_sectionType.m_size == LXFILE_SHOT_SECTION_OVAL);
    CHECK(lox.m_shots.back().m_sectionType.m_size == LXFILE_SHOT_SECTION_OVAL);
    CHECK(lox.m_shots.back().m_tLRUD[0].m_num > 0.0);
  }

  SECTION("shot to a station that does not exist")
  {
    sh = lox.NewShot();
    sh->m_from = 0x7fffffff;
    sh->m_to = 2;
    lox.InterpolateMissingLRUD();
    CHECK(lox.m_shots.front().m_sectionType.m_size == LXFILE_SHOT_SECTION_OVAL);
    CHECK(lox.m_shots.back().m_sectionType.m_size == LXFILE_SHOT_SECTION_NONE);
  }
}
