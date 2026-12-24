#include "thresults.h"
#include "thdiag.h"
#include "thexception.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

std::string thresults_json_number(double x)
{
  if (!std::isfinite(x))
    return "null";
  return std::format("{}", x + 0.0);  // -0 is written as 0
}

namespace {

// Names of the groups in the document. The last one is written only on request.
constexpr std::array<std::string_view, 11> group_names = {
  "outputs", "coordinates", "undated_surveys", "loop_closure", "loops", "surveys",
  "projections", "scraps", "selection", "proj", "tools"
};
constexpr std::string_view group_tools = group_names.back();

/**
 * JSON object written on one line.
 */
class json_object {

  std::string text;

  public:

  json_object & raw(std::string_view key, std::string_view json)
  {
    this->text += std::format("{}{}: {}", this->text.empty() ? "" : ", ", thdiag_json_string(key), json);
    return *this;
  }

  json_object & add(std::string_view key, std::string_view value)
  {
    return this->raw(key, thdiag_json_string(value));
  }

  json_object & number(std::string_view key, double value)
  {
    return this->raw(key, thresults_json_number(value));
  }

  json_object & count(std::string_view key, std::size_t value)
  {
    return this->raw(key, std::format("{}", value));
  }

  json_object & add(const thresults_object & obj)
  {
    return this->add("name", obj.name).add("survey", obj.survey);
  }

  std::string str() const
  {
    return "{" + this->text + "}";
  }

};

// Array on one line.
template <typename T, typename F>
std::string json_list(const std::vector<T> & items, F && item_json)
{
  std::string out;
  for (const auto & item : items)
    out += std::format("{}{}", out.empty() ? "" : ", ", item_json(item));
  return "[" + out + "]";
}

// Array with one item on a line, as the value of a member of the results.
template <typename T, typename F>
std::string json_lines(const std::vector<T> & items, F && item_json)
{
  std::string out;
  for (const auto & item : items)
    out += std::format("{}\n      {}", out.empty() ? "" : ",", item_json(item));
  return items.empty() ? "[]" : "[" + out + "\n    ]";
}

std::string to_json(const thresults_output & o)
{
  json_object j;
  j.add("export", o.export_type);
  if (!o.format.empty())
    j.add("format", o.format);
  if (!o.file.empty())
    j.add("file", o.file);
  j.add("status", o.written ? "ok" : "failed");
  if (o.crc_ok.has_value())
    j.add("crc", *o.crc_ok ? "ok" : "failed");
  return j.str();
}

std::string to_json(const thresults_coordinates & c)
{
  return json_object()
    .add("output", c.output)
    .number("meridian_convergence", c.meridian_convergence)
    .raw("declinations", json_list(c.declinations, [](const auto & d) {
      return json_object().raw("year", std::format("{}", d.year)).number("value", d.value).str();
    })).str();
}

std::string to_json(const thresults_transformation & t)
{
  json_object j;
  j.add("from", t.from).add("to", t.to).add("chosen_by", t.custom ? "therion" : "proj");
  if (!t.description.empty())
    j.add("description", t.description);
  j.add("definition", t.definition).number("accuracy", t.accuracy);
  if (!t.area_of_use.empty())
    j.raw("area_of_use", json_list(t.area_of_use, thresults_json_number));
  return j.str();
}

std::string to_json(const thresults_loop & l)
{
  return json_object()
    .raw("stations", json_list(l.stations, [](const auto & s) {
      json_object j;
      j.add(s.station);
      if (s.equate)
        j.raw("equate", "true");
      return j.str();
    }))
    .count("legs", l.legs)
    .number("length", l.length)
    .number("error", l.error)
    .number("relative_error", l.length > 0.0 ? l.error / l.length : thresults_unknown)
    .raw("error_xyz", json_list(std::vector<double>{l.error_x, l.error_y, l.error_z}, thresults_json_number)).str();
}

std::string to_json(const thresults_altitude & a)
{
  return json_object().add(a.station).number("z", a.z).str();
}

std::string to_json(const thresults_survey & s)
{
  json_object j;
  j.add("name", s.name)
    .number("length", s.length)
    .number("length_duplicate", s.length_duplicate)
    .number("length_splay", s.length_splay)
    .number("length_surface", s.length_surface)
    .number("length_approximate", s.length_approximate)
    .number("length_explored", s.length_explored)
    .count("stations", s.stations)
    .count("shots", s.shots)
    .count("entrances", s.entrances);
  if (s.top.has_value())
    j.raw("top", to_json(*s.top));
  if (s.bottom.has_value())
    j.raw("bottom", to_json(*s.bottom));
  return j.str();
}

std::string to_json(const thresults_selected & s)
{
  json_object j;
  j.add(s.object);
  if (!s.title.empty())
    j.add("title", s.title);
  return j.number("z", s.z).str();
}

std::string to_json(const thresults_tool & t)
{
  json_object j;
  j.add("tool", t.tool);
  if (t.output.has_value())
    j.count("output", *t.output);
  j.add("status", t.ok ? "ok" : "failed");
  if (t.log.has_value())
    j.add("log", *t.log);
  if (!t.transcription.empty())
    j.add("transcription", t.transcription);
  return j.str();
}

std::string to_json(const thresults_selection & s)
{
  const auto item = [](const auto & i) { return to_json(i); };
  return json_object()
    .count("output", s.output)
    .add("projection", s.projection)
    .raw("maps", json_list(s.maps, item))
    .raw("scraps", json_list(s.scraps, item)).str();
}

}

void thresults::select_groups(std::string_view list)
{
  std::set<std::string, std::less<>> chosen;
  for (std::size_t pos = 0; pos <= list.size();) {
    const auto end = std::min(list.find(',', pos), list.size());
    const auto name = list.substr(pos, end - pos);
    if (name == "all" || name == "default") {
      for (const auto group : group_names)
        if (name == "all" || group != group_tools)
          chosen.emplace(group);
    }
    else if (std::find(group_names.begin(), group_names.end(), name) != group_names.end())
      chosen.emplace(name);
    else if (name != "none")
      throw thexception(std::format("unknown group of results -- \"{}\"", name));
    pos = end + 1;
  }
  this->groups = std::move(chosen);
}

bool thresults::is_selected(std::string_view group) const
{
  return this->groups ? this->groups->contains(group) : group != group_tools;
}

std::string thresults::to_json() const
{
  std::string out;
  const auto member = [&out, this](std::string_view key, std::string_view json) {
    if (!this->is_selected(key))
      return;
    out += std::format("{}\n    {}: {}", out.empty() ? "" : ",", thdiag_json_string(key), json);
  };
  const auto item = [](const auto & i) { return ::to_json(i); };

  if (this->outputs)
    member("outputs", json_lines(*this->outputs, item));
  if (this->coordinates)
    member("coordinates", ::to_json(*this->coordinates));
  if (this->undated_surveys)
    member("undated_surveys", json_list(*this->undated_surveys, thdiag_json_string));
  if (this->loop_closure)
    member("loop_closure", json_object()
      .add("method", this->loop_closure->method)
      .number("average_relative_error", this->loop_closure->average_relative_error).str());
  if (this->loops)
    member("loops", json_lines(*this->loops, item));
  if (this->surveys)
    member("surveys", json_lines(*this->surveys, item));
  if (this->projections)
    member("projections", json_lines(*this->projections, [](const auto & p) {
      return json_object().add("projection", p.projection).number("average_distortion", p.average_distortion).str();
    }));
  if (this->scraps)
    member("scraps", json_lines(*this->scraps, [](const auto & s) {
      return json_object().add("projection", s.projection).add(s.scrap)
        .number("average_distortion", s.average_distortion)
        .number("maximal_distortion", s.maximal_distortion).str();
    }));
  if (this->selection)
    member("selection", json_lines(*this->selection, item));
  if (this->proj)
    member("proj", json_object()
      .add("version", this->proj->version)
      .raw("transformations", json_lines(this->proj->transformations, item)).str());
  if (this->tools)
    member("tools", json_lines(*this->tools, item));

  return out.empty() ? out : "{" + out + "\n  }";
}
