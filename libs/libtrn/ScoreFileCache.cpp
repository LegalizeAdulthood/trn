/* ScoreFileCache.cpp
 *
 * A simple "proof of concept" scoring file for headers.
 * (yeah, right. :)
 */
// This file Copyright 1992, 1993 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/ScoreFileCache.h>

#include "scorefile-private.h"
#include <cctype>
#include <charconv>
#include <config/common.h>
#include <config/env.h>
#include <config/string_case_compare.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fmt/format.h>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <trn/cache.h>
#include <trn/CompiledRegex.h> // regex matches
#include <trn/head.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rt-util.h>
#include <trn/score.h> // shared stuff...
#include <trn/scorefile-internal.h>
#include <trn/size_cast.h>
#include <trn/string-algos.h>
#include <trn/terminal.h> // finish_command()
#include <trn/url.h>
#include <trn/util.h>
#include <util/env.h> // get_val
#include <util/util2.h>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

static bool sf_is_url(std::string_view name)
{
    return string_case_equal(name.substr(0, 4), "URL:");
}

bool sf_default_url_get(std::string_view url, const fs::path &outfile)
{
    return url_get(url, outfile);
}

// returns file number
// if file number is negative, the file does not exist or cannot be opened
int ScoreFileCache::open_file(std::string_view name)
{
    std::size_t i;

    if (name.empty())
    {
        return 0; // unable to open
    }
    const std::string name_text{name};
    for (i = 0; i < files.size(); i++)
    {
        if (files[i].fname == name_text)
        {
            if (!files[i].exists) // nonexistent
            {
                return -1; // no such file
            }
            return static_cast<int>(i);
        }
    }
    files.push_back(ScoreFile{});
    i = files.size() - 1;
    ScoreFile &file = files[i];
    file.fname = name_text;

    std::string   temp_name;
    std::ifstream input;
    if (sf_is_url(name_text))
    {
        temp_name = temp_filename();
        if (!url_getter(std::string_view{name_text}.substr(4), temp_name))
        {
            return -1;
        }
        input.open(temp_name);
    }
    else
    {
        input.open(fs::path{name_text});
    }
    if (!input)
    {
        return -1;
    }
    file.exists = true;
    std::string line;
    line.reserve(LINE_BUF_LEN);
    while (std::getline(input, line))
    {
        file.lines.push_back(line);
    }
    input.close();
    if (!temp_name.empty())
    {
        std::error_code error;
        fs::remove(temp_name, error);
    }
    return static_cast<int>(i);
}

void ScoreFileCache::file_clear()
{
    files.clear();
}
