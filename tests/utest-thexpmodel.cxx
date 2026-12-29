#include "thexpmodel.h"
#include "thdataleg.h"
#include "thdate.h"
#include "thdb1d.h"
#include "lxFile.h"
#include "img.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

TEST_CASE("Survex export preserves leg styles")
{
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_NORMAL) == img_STYLE_NORMAL);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_DIVING) == img_STYLE_DIVING);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_CARTESIAN) == img_STYLE_CARTESIAN);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_CYLPOLAR) == img_STYLE_CYLPOLAR);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_NOSURVEY) == img_STYLE_NOSURVEY);

  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_DIMS) == img_STYLE_NORMAL);
  CHECK(thexpmodel::get_survex_style(TT_DATATYPE_UNKNOWN) == img_STYLE_NORMAL);
}

TEST_CASE("lox export: dates and loop error of a shot")
{
  lxFileShot shot;
  thdate survey, explo;
  thdb1d_loop loop;

  survey.parse("2019.05.04 - 2020.05");
  explo.parse("1887");
  loop.id = 3;
  loop.src_length = 35.75;
  loop.err_dx = -0.6;
  loop.err_dy = 0.8;
  loop.err_dz = -2.4;
  loop.err_length = 2.6;
  thexpmodel::set_lox_shot_data(shot, survey, explo, &loop);
  CHECK(shot.m_date.m_survey[0].m_size == 20190504);
  CHECK(shot.m_date.m_survey[1].m_size == 20200500);
  CHECK(shot.m_date.m_explo[0].m_size == 18870000);
  CHECK(shot.m_date.m_explo[1].m_size == 18870000);
  CHECK(shot.m_loop.m_id.m_size == 3);
  CHECK(shot.m_loop.m_length.m_num == 35.75);
  CHECK(shot.m_loop.m_error.m_num == 2.6);
  CHECK(shot.m_loop.m_errorH.m_num == 1.0);
  CHECK(shot.m_loop.m_errorV.m_num == 2.4);

  // nothing is left from the shot before
  thexpmodel::set_lox_shot_data(shot, thdate(), thdate(), nullptr);
  CHECK(shot.m_date.m_survey[0].m_size == 0);
  CHECK(shot.m_date.m_survey[1].m_size == 0);
  CHECK(shot.m_date.m_explo[0].m_size == 0);
  CHECK(shot.m_loop.m_id.m_size == 0);
  CHECK(shot.m_loop.m_error.m_num == 0.0);
}
