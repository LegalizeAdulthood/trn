/* trn/ScoreFileCache.h
 *
 */
// This file Copyright 1992 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_SCORE_FILE_CACHE_H
#define TRN_SCORE_FILE_CACHE_H

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

struct ScoreFile
{
    std::string              fname;
    std::vector<std::string> lines;
    bool                     exists{};
};

using ScoreFileUrlGetter = bool(std::string_view url, const std::filesystem::path &outfile);

struct ScoreFileCache
{
    void file_clear();

    // TODO: private
    int open_file(std::string_view name);

    std::vector<ScoreFile> files;
    ScoreFileUrlGetter    *url_getter{};
};

#endif
