/**
 * @file thmpsource.h
 * Finds the drawing that made MetaPost fail.
 */

#pragma once

#include <cstdio>
#include <filesystem>
#include <functional>
#include <istream>
#include <string>
#include <string_view>

/**
 * Write a comment to the MetaPost file: what follows draws the given scrap.
 *
 * @param source Source of the scrap ("file [line]").
 * @param name Full name of the scrap.
 */
void thmpsource_begin_scrap(FILE * mpf, std::string_view source, std::string_view name);

/// What follows does not belong to any scrap.
void thmpsource_end_scrap(FILE * mpf);

/**
 * What follows draws the given object of the current scrap.
 *
 * @param source Source of the object ("file [line]").
 * @param name What is drawn, e.g. "line".
 */
void thmpsource_begin_object(FILE * mpf, std::string_view source, std::string_view name);

/// What follows draws the current scrap, but none of its objects.
void thmpsource_end_object(FILE * mpf);

/**
 * Find out what was drawn when MetaPost failed.
 *
 * The first error in the log tells the line of the MetaPost file, and the
 * comments written above tell what this line belongs to. If there is no error
 * in the log (MetaPost crashed or was killed, the log may be empty then), the
 * first figure without an output file is the one that was not finished.
 *
 * @param log MetaPost log file. If it could not be opened, MetaPost did not
 *   start and nothing was drawn.
 * @param mpf MetaPost input file.
 * @param is_written Whether the figure with the given number was written.
 * @return "file [line] -- error while drawing ...", empty if not known.
 */
std::string thmpsource_find(std::istream & log, std::istream & mpf, const std::function<bool(long)> & is_written);

/**
 * Remove the log file and the figures of previous runs. To be called before
 * MetaPost, so that what is there after a failure is from this run (survex and
 * TeX write data.log, too).
 *
 * @param dir Directory with data.mp.
 */
void thmpsource_clean(const std::filesystem::path & dir);

/**
 * Message for a failed run of MetaPost on data.mp in the current directory.
 *
 * @param retcode Exit code of MetaPost.
 */
std::string thmpsource_error(int retcode);
