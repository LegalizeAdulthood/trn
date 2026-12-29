/* ScoreRules.cpp
 *
 * A simple "proof of concept" scoring file for headers.
 * (yeah, right. :)
 */
// This file Copyright 1992, 1993 by Clifford A. Adams
// Copyright (c) 2026, Richard Thomson

#include <trn/ScoreRules.h>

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

void ScoreRules::free_patterns()
{
    for (int i = 0; i < num_entries; i++)
    {
        if (entries[i].compex != nullptr)
        {
            entries[i].compex->free_compex();
            delete entries[i].compex;
        }
    }
}

void ScoreRules::clear_lists()
{
    entries.clear();
    num_entries = 0;
    extra_headers.clear();
}

void ScoreRules::grow()
{
    append(ScoreFileEntry{});
}

void ScoreRules::append(ScoreFileEntry entry)
{
    entries.push_back(std::move(entry));
    num_entries = size_cast<int>(entries);
}

void ScoreRules::begin_file(std::string_view filename, int level)
{
    append(ScoreFileEntry{SF_FILE_MARK_START, level, std::string{filename}, {}, nullptr, 0});
}

void ScoreRules::end_file(std::string_view filename, int level)
{
    append(ScoreFileEntry{SF_FILE_MARK_END, level, std::string{filename}, {}, nullptr, 0});
}

// Returns -1 if no matching extra header found, otherwise returns offset
// into the extra_headers array.
//
// header name, without ':' character
int ScoreRules::check_extra_headers(std::string_view head)
{
    std::string lower_head{head};

    // convert to lower case
    for (char &ch : lower_head)
    {
        if (std::isalpha(ch) && std::isupper(ch))
        {
            ch = static_cast<char>(std::tolower(ch)); // convert to lower case
        }
    }
    for (std::size_t i = 0; i < extra_headers.size(); i++)
    {
        if (lower_head == extra_headers[i])
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// adds the header to the list of known extra headers if it is not already
// known.
//
// new header name, without ':' character
void ScoreRules::add_extra_header(std::string_view head)
{
    // check to see if it's already known
    // first see if it is a known system header
    if (g_header_rules.set_line_type(head) != SOME_LINE)
    {
        return; // known types should be interpreted in normal way
    }
    // then check to see if it's a known extra header
    if (check_extra_headers(head) >= 0)
    {
        return;
    }

    std::string header_name{head};
    for (char &ch : header_name)
    {
        if (std::isalpha(ch) && std::isupper(ch))
        {
            ch = static_cast<char>(std::tolower(ch)); // convert to lower case
        }
    }
    extra_headers.push_back(header_name);
}

// const std::string& text; // string to match on
//  int ind;                 // index into entries
int ScoreRules::match(const std::string &text, int ind)
{
    if (entries[ind].flags & 1) // pattern style match
    {
        if (entries[ind].compex != nullptr)
        {
            // we have a good pattern
            if (entries[ind].compex->execute(text))
            {
                return true;
            }
        }
        return false;
    }
    // default case
    const std::string &s1 = entries[ind].str1;
    const std::string &s2 = entries[ind].str2;
    const std::size_t  first = text.find(s1);
    return first != std::string::npos && (s2.empty() || text.find(s2, first + s1.size()) != std::string::npos);
}

ScoreRules::ExcludeResult ScoreRules::exclude_file(std::string_view fname)
{
    int start;
    int end;

    for (start = 0; start < num_entries; start++)
    {
        if (entries[start].head_type == SF_FILE_MARK_START && std::string_view{entries[start].str1} == fname)
        {
            break;
        }
    }
    if (start == num_entries)
    {
        return ExcludeResult::NOT_INCLUDED;
    }
    for (end = start + 1; end < num_entries; end++)
    {
        if (entries[end].head_type == SF_FILE_MARK_END && std::string_view{entries[end].str1} == fname)
        {
            break;
        }
    }
    if (end == num_entries)
    {
        return ExcludeResult::INCOMPLETE;
    }

    entries.erase(entries.begin() + start, entries.begin() + end + 1);
    num_entries = size_cast<int>(entries);
    return ExcludeResult::REMOVED;
}
