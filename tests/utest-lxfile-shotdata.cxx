#include "lxFile.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <bit>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

// A file in the temp directory, with a name unique to this run.
const std::string & lox_name()
{
  static const std::string path = (std::filesystem::temp_directory_path() /
    ("utest-lxfile-shotdata-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".lox")).string();
  return path;
}

// Four stations and three shots without dates and loops.
lxFile make_model()
{
  lxFile lox;
  lox.NewSurvey()->m_parent = 0;
  for (int i = 0; i < 4; i++) {
    lxFileStation * st = lox.NewStation();
    st->m_surveyId = 0;
    st->m_c[0] = 10.0 * i;
  }
  for (int i = 0; i < 3; i++) {
    lxFileShot * sh = lox.NewShot();
    sh->m_from = i;
    sh->m_to = i + 1;
    sh->m_surveyId = 0;
  }
  return lox;
}

// The second shot has dates, the first and the third one are in a loop.
lxFile make_model_with_data()
{
  lxFile lox = make_model();
  lxFileShot_list::iterator sh = lox.m_shots.begin();
  sh->m_loop.m_id = 2;
  sh->m_loop.m_length = 120.5;
  sh->m_loop.m_error = 1.25;
  sh->m_loop.m_errorH = 0.75;
  sh->m_loop.m_errorV = 1.0;
  sh++;
  sh->m_date.m_survey[0] = 20190504;
  sh->m_date.m_survey[1] = 20190506;
  sh->m_date.m_explo[0] = 18870000;
  sh->m_date.m_explo[1] = 18870000;
  sh++;
  sh->m_loop.m_id = 5;
  sh->m_loop.m_length = 80.0;
  sh->m_loop.m_error = 1.5;
  return lox;
}

std::vector<char> save(lxFile lox)
{
  lox.ExportLOX(lox_name().c_str());
  REQUIRE(lox.m_error.empty());
  std::vector<char> data;
  {
    std::ifstream f(lox_name(), std::ios::binary);
    data.assign(std::istreambuf_iterator<char>(f), {});
  }
  std::filesystem::remove(lox_name());
  return data;
}

void load(lxFile & lox, const std::vector<char> & data)
{
  {
    std::ofstream f(lox_name(), std::ios::binary);
    f.write(data.data(), data.size());
  }
  lox.ImportLOX(lox_name().c_str());
  std::filesystem::remove(lox_name());
}

uint32_t get_u32(const std::vector<char> & data, size_t pos)
{
  REQUIRE(pos + 4 <= data.size());
  uint32_t v = 0;
  for (size_t i = 0; i < 4; i++)
    v |= uint32_t(uint8_t(data[pos + i])) << (8 * i);
  return v;
}

double get_f64(const std::vector<char> & data, size_t pos)
{
  return std::bit_cast<double>(uint64_t(get_u32(data, pos)) | (uint64_t(get_u32(data, pos + 4)) << 32));
}

void set_u32(std::vector<char> & data, size_t pos, uint32_t v)
{
  REQUIRE(pos + 4 <= data.size());
  for (size_t i = 0; i < 4; i++)
    data[pos + i] = char((v >> (8 * i)) & 0xff);
}

// Offset of the header of the shot chunk, the last chunk of the files here.
size_t shot_chunk(const std::vector<char> & data)
{
  size_t pos = 0;
  while (get_u32(data, pos) != 3)
    pos += 16 + get_u32(data, pos + 4) + get_u32(data, pos + 12);
  return pos;
}

// Bytes of the header and the records of a shot chunk with three shots.
constexpr size_t shot_records = 16 + 3 * 92;

bool has_data(lxFile & lox)
{
  for (lxFileShot & sh : lox.m_shots) {
    if ((sh.m_date.m_survey[0] != 0) || (sh.m_date.m_explo[0] != 0) || (sh.m_loop.m_id != 0))
      return true;
  }
  return false;
}

}

TEST_CASE("lxFilePrepDate")
{
  CHECK(lxFilePrepDate(2019, 5, 4) == 20190504);
  CHECK(lxFilePrepDate(2019, 5, -1) == 20190500);
  CHECK(lxFilePrepDate(1887, -1, -1) == 18870000);
  CHECK(lxFilePrepDate(-1, -1, -1) == 0);
  CHECK(lxFilePrepDate(20190504, -1, -1) == 0);
}

TEST_CASE("lox shot data: layout")
{
  SECTION("no data")
  {
    const std::vector<char> data = save(make_model());
    const size_t pos = shot_chunk(data);
    CHECK(get_u32(data, pos + 12) == 0);
    CHECK(data.size() == pos + shot_records);
  }

  SECTION("dates and loops")
  {
    const std::vector<char> data = save(make_model_with_data());
    size_t pos = shot_chunk(data);
    // the shot records are as they were, and all the data is in the data block
    CHECK(get_u32(data, pos + 4) == 3 * 92);
    CHECK(get_u32(data, pos + 8) == 3);
    CHECK(get_u32(data, pos + 12) == 16 + 3 * 16 + 16 + 3 * 36);
    CHECK(data.size() == pos + shot_records + 16 + 3 * 16 + 16 + 3 * 36);

    pos += shot_records;
    CHECK(get_u32(data, pos) == 7);
    CHECK(get_u32(data, pos + 4) == 3 * 16);
    CHECK(get_u32(data, pos + 8) == 3);
    CHECK(get_u32(data, pos + 12) == 0);
    CHECK(get_u32(data, pos + 16) == 0);
    CHECK(get_u32(data, pos + 32) == 20190504);
    CHECK(get_u32(data, pos + 36) == 20190506);
    CHECK(get_u32(data, pos + 40) == 18870000);
    CHECK(get_u32(data, pos + 44) == 18870000);

    pos += 16 + 3 * 16;
    CHECK(get_u32(data, pos) == 8);
    CHECK(get_u32(data, pos + 4) == 3 * 36);
    CHECK(get_u32(data, pos + 8) == 3);
    CHECK(get_u32(data, pos + 12) == 0);
    CHECK(get_u32(data, pos + 16) == 2);
    CHECK(get_f64(data, pos + 20) == 120.5);
    CHECK(get_f64(data, pos + 28) == 1.25);
    CHECK(get_f64(data, pos + 36) == 0.75);
    CHECK(get_f64(data, pos + 44) == 1.0);
    CHECK(get_u32(data, pos + 52) == 0);
    CHECK(get_u32(data, pos + 88) == 5);
  }
}

TEST_CASE("lox shot data: reading")
{
  std::vector<char> data = save(make_model_with_data());
  const size_t dates = shot_chunk(data) + shot_records;
  const size_t loops = dates + 16 + 3 * 16;
  lxFile lox;

  SECTION("valid file")
  {
    load(lox, data);
    CHECK(lox.m_error.empty());
    REQUIRE(lox.m_shots.size() == 3);
    lxFileShot_list::iterator sh = lox.m_shots.begin();
    CHECK(sh->m_date.m_survey[0].m_size == 0);
    CHECK(sh->m_loop.m_id.m_size == 2);
    CHECK(sh->m_loop.m_length.m_num == 120.5);
    CHECK(sh->m_loop.m_error.m_num == 1.25);
    CHECK(sh->m_loop.m_errorH.m_num == 0.75);
    CHECK(sh->m_loop.m_errorV.m_num == 1.0);
    sh++;
    CHECK(sh->m_date.m_survey[0].m_size == 20190504);
    CHECK(sh->m_date.m_survey[1].m_size == 20190506);
    CHECK(sh->m_date.m_explo[0].m_size == 18870000);
    CHECK(sh->m_date.m_explo[1].m_size == 18870000);
    CHECK(sh->m_loop.m_id.m_size == 0);
    sh++;
    CHECK(sh->m_loop.m_id.m_size == 5);
    CHECK(sh->m_loop.m_error.m_num == 1.5);
    // saved again as it was
    CHECK(save(lox) == data);
  }

  SECTION("several files loaded into one model")
  {
    load(lox, data);
    load(lox, save(make_model()));
    load(lox, data);
    REQUIRE(lox.m_shots.size() == 9);
    std::vector<uint32_t> date, loop;
    for (lxFileShot & sh : lox.m_shots) {
      date.push_back(sh.m_date.m_survey[0]);
      loop.push_back(sh.m_loop.m_id);
    }
    CHECK(date == std::vector<uint32_t>{0, 20190504, 0, 0, 0, 0, 0, 20190504, 0});
    CHECK(loop == std::vector<uint32_t>{2, 0, 5, 0, 0, 0, 7, 0, 10});
  }

  SECTION("chunk of an unknown type is skipped")
  {
    set_u32(data, dates, 99);
    load(lox, data);
    REQUIRE(lox.m_shots.size() == 3);
    CHECK(std::next(lox.m_shots.begin())->m_date.m_survey[0].m_size == 0);
    CHECK(lox.m_shots.back().m_loop.m_id.m_size == 5);
  }

  SECTION("longer records of a later version")
  {
    // 3 x 36 bytes with the loops read as 3 dates with more fields
    set_u32(data, loops, 7);
    set_u32(data, dates, 99);
    load(lox, data);
    REQUIRE(lox.m_shots.size() == 3);
    CHECK(lox.m_shots.front().m_date.m_survey[0].m_size == 2);
    CHECK(lox.m_shots.back().m_date.m_survey[0].m_size == 5);
  }

  SECTION("records for another number of shots are ignored")
  {
    set_u32(data, dates + 8, 2);
    set_u32(data, loops + 8, 4);
    load(lox, data);
    CHECK(lox.m_shots.size() == 3);
    CHECK(!has_data(lox));
  }

  SECTION("records shorter than they should be are ignored")
  {
    set_u32(data, dates + 4, 3 * 8);
    set_u32(data, dates + 12, 3 * 8);
    set_u32(data, loops + 4, 0);
    set_u32(data, loops + 12, 3 * 36);
    load(lox, data);
    CHECK(lox.m_shots.size() == 3);
    CHECK(!has_data(lox));
  }

  SECTION("sizes larger than the data block")
  {
    set_u32(data, dates + 4, 0xfffffff0);
    load(lox, data);
    CHECK(lox.m_shots.size() == 3);
    CHECK(!has_data(lox));
  }

  SECTION("data block that is not a chunk")
  {
    data.resize(dates + 10);
    set_u32(data, shot_chunk(data) + 12, 10);
    load(lox, data);
    CHECK(lox.m_shots.size() == 3);
    CHECK(!has_data(lox));
  }
}
