#include "thlookup.h"
#include "thlayout.h"
#include "thscrap.h"
#include "thsurvey.h"
#include "thparse.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <string>
#include <vector>

namespace {

void set_survey(thsurvey & srv, unsigned long id, thsurvey * father)
{
  srv.id = id;
  srv.fsptr = father;
}

// surveys of the legend rows, in row order
std::vector<const thdataobject*> row_surveys(const thlookup & lkp)
{
  std::vector<const thdataobject*> refs;
  for(const auto & row : lkp.m_table)
    refs.push_back(row.m_ref);
  return refs;
}

std::vector<double> color_of(thlookup & lkp, thsurvey & srv)
{
  thscrap scrap;
  scrap.fsptr = &srv;
  lkp.color_scrap(&scrap);
  return {scrap.clr.R, scrap.clr.G, scrap.clr.B};
}

}

TEST_CASE("survey is a map colouring criterion")
{
  CHECK(thmatch_token("survey", thtt_layout_ccrit) == TT_LAYOUT_CCRIT_SURVEY);
  CHECK(thmatch_token("surveys", thtt_layout_ccrit) == TT_LAYOUT_CCRIT_SURVEY);
  CHECK(thmatch_token("scraps", thtt_layout_ccrit) == TT_LAYOUT_CCRIT_SCRAP);
  CHECK(thmatch_token("topo-date", thtt_layout_ccrit) == TT_LAYOUT_CCRIT_TOPODATE);
  CHECK(std::string(thmatch_string(TT_LAYOUT_CCRIT_SURVEY, thtt_layout_ccrit)) == "survey");
}

TEST_CASE("automatic survey colouring groups scraps where their surveys differ")
{
  thsurvey root, cave, upper, lower, upper_side, other;
  set_survey(root, 1, nullptr);
  set_survey(cave, 2, &root);
  set_survey(upper, 3, &cave);
  set_survey(upper_side, 4, &upper);
  set_survey(lower, 5, &cave);
  set_survey(other, 6, &root);

  thlookup lkp;
  lkp.m_type = TT_LAYOUT_CCRIT_SURVEY;

  SECTION("sub-surveys of the common survey, in definition order") {
    lkp.add_auto_survey_items({&lower, &upper_side, &upper, &lower});
    lkp.postprocess();
    CHECK(row_surveys(lkp) == std::vector<const thdataobject*>{&upper, &lower});
    CHECK(color_of(lkp, upper_side) == color_of(lkp, upper));
    CHECK(color_of(lkp, upper) != color_of(lkp, lower));
  }

  SECTION("scraps directly in the common survey keep their own row") {
    lkp.add_auto_survey_items({&cave, &lower});
    lkp.postprocess();
    CHECK(row_surveys(lkp) == std::vector<const thdataobject*>{&cave, &lower});
    CHECK(color_of(lkp, cave) != color_of(lkp, lower));
  }

  SECTION("one survey only") {
    lkp.add_auto_survey_items({&upper_side, &upper_side});
    CHECK(row_surveys(lkp) == std::vector<const thdataobject*>{&upper_side});
  }

  SECTION("different top level surveys") {
    lkp.add_auto_survey_items({&lower, &other, nullptr, &root});
    CHECK(row_surveys(lkp) == std::vector<const thdataobject*>{&cave, &other});
  }

  SECTION("colour given to a survey in the selection is kept") {
    lower.selected_color = thlayout_color(0.1, 0.2, 0.3);
    lower.selected_color.defined = 1;
    lkp.add_auto_survey_items({&upper, &lower});
    lkp.postprocess();
    CHECK(color_of(lkp, lower) == std::vector<double>{0.1, 0.2, 0.3});
  }
}

TEST_CASE("survey lookup: the closest listed survey wins")
{
  thsurvey root, cave, upper, upper_side, lower;
  set_survey(root, 1, nullptr);
  set_survey(cave, 2, &root);
  set_survey(upper, 3, &cave);
  set_survey(upper_side, 4, &upper);
  set_survey(lower, 5, &cave);

  thlookup lkp;
  lkp.m_type = TT_LAYOUT_CCRIT_SURVEY;
  lkp.add_auto_item(&cave, thlayout_color(1.0, 0.0, 0.0));
  lkp.add_auto_item(&upper, thlayout_color(0.0, 1.0, 0.0));
  for(auto & row : lkp.m_table)
    row.m_color.defined = 1;

  CHECK(color_of(lkp, upper_side) == std::vector<double>{0.0, 1.0, 0.0});
  CHECK(color_of(lkp, lower) == std::vector<double>{1.0, 0.0, 0.0});
}
