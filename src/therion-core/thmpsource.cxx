/**
 * @file thmpsource.cxx
 */

#include "thmpsource.h"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <format>
#include <fstream>
#include <print>
#include <vector>

namespace fs = std::filesystem;

static constexpr std::string_view MARK_SCRAP = "%scrap: ";
static constexpr std::string_view MARK_OBJECT = "%object: ";
static constexpr std::string_view MARK_END_SCRAP = "%end scrap";
static constexpr std::string_view MARK_END_OBJECT = "%end object";
static constexpr std::string_view SEPARATOR = " -- ";

void thmpsource_begin_scrap(FILE * mpf, std::string_view source, std::string_view name)
{
  std::print(mpf, "{}{}{}{}\n", MARK_SCRAP, source, SEPARATOR, name);
}

void thmpsource_end_scrap(FILE * mpf)
{
  std::print(mpf, "{}\n", MARK_END_SCRAP);
}

void thmpsource_begin_object(FILE * mpf, std::string_view source, std::string_view name)
{
  std::print(mpf, "{}{}{}{}\n", MARK_OBJECT, source, SEPARATOR, name);
}

void thmpsource_end_object(FILE * mpf)
{
  std::print(mpf, "{}\n", MARK_END_OBJECT);
}

static void read_line(std::istream & is, std::string & line)
{
  line.clear();
  std::getline(is, line);
  if (line.ends_with('\r'))
    line.pop_back();
}

// read a positive number after the given prefix, return 0 if there is none
static long read_number(std::string_view line, std::string_view prefix)
{
  long num = 0;
  if (line.starts_with(prefix)) {
    line.remove_prefix(prefix.size());
    std::from_chars(line.data(), line.data() + line.size(), num);
  }
  return num > 0 ? num : 0;
}

std::string thmpsource_find(std::istream & log, std::istream & mpf, const std::function<bool(long)> & is_written)
{
  // an error starts with "! " and shows the line where it was found as
  // "l.<number> <text read so far>", a long text is cut to "...<end of text>"
  if (!log) // MetaPost did not start
    return "";
  std::string line, text;
  bool error = false;
  long error_line = 0;
  while (log && (error_line == 0)) {
    read_line(log, line);
    if (line.starts_with("! "))
      error = true;
    else if (error && ((error_line = read_number(line, "l.")) > 0))
      text = line.substr(std::min(line.find(' '), line.size() - 1) + 1);
  }
  if (error && (error_line == 0))
    return "";

  std::string scrap, object;
  bool found = false;
  for (long num = 1; mpf && !found; num++) {
    read_line(mpf, line);
    if (line.starts_with(MARK_SCRAP)) {
      scrap = line.substr(MARK_SCRAP.size());
      object.clear();
    } else if (line.starts_with(MARK_OBJECT))
      object = line.substr(MARK_OBJECT.size());
    else if (line == MARK_END_OBJECT)
      object.clear();
    else if (line == MARK_END_SCRAP) {
      scrap.clear();
      object.clear();
    } else if (!error) {
      const long figure = read_number(line, "beginfig(");
      found = (figure > 0) && !is_written(figure);
    }
    if (error && (num == error_line)) {
      // the number belongs to another file if the text is not the same
      if (text.starts_with("...") ? (line.find(text.substr(3)) == std::string::npos) : !line.starts_with(text))
        return "";
      found = true;
    }
  }

  const auto scrap_sep = scrap.rfind(SEPARATOR);
  if (!found || (scrap_sep == std::string::npos))
    return "";
  const auto scrap_name = scrap.substr(scrap_sep + SEPARATOR.size());
  const auto object_sep = object.rfind(SEPARATOR);
  if (object_sep == std::string::npos)
    return std::format("{} -- error while drawing scrap {}", scrap.substr(0, scrap_sep), scrap_name);
  return std::format("{} -- error while drawing {} in scrap {}", object.substr(0, object_sep),
    object.substr(object_sep + SEPARATOR.size()), scrap_name);
}

void thmpsource_clean(const fs::path & dir)
{
  std::error_code ec;
  std::vector<fs::path> old_files;
  for (fs::directory_iterator it(dir, ec), end; !ec && (it != end); it.increment(ec)) {
    const auto name = it->path().filename().u8string();
    if ((name == u8"data.log") || (name.starts_with(u8"data.") && (name.size() > 5) &&
        (name.find_first_not_of(u8"0123456789", 5) == name.npos)))
      old_files.push_back(it->path());
  }
  for (const auto & file : old_files) {
    if (fs::is_regular_file(file, ec))
      fs::remove(file, ec);
  }
}

std::string thmpsource_error(int retcode)
{
  std::ifstream log("data.log"), mpf("data.mp");
  const auto source = thmpsource_find(log, mpf, [](long figure) {
    std::error_code ec;
    return fs::exists(std::format("data.{}", figure), ec);
  });
  return std::format("{}{}metapost exit code -- {}", source, source.empty() ? "" : SEPARATOR, retcode);
}
