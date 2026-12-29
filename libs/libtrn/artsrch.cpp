/* artsrch.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/artsrch.h>

#include <config/typedef.h>

#include <fmt/format.h>

#include <cctype>
#include <cstdio>
#include <string_view>

ArticleSearchContext   g_art_search;
const std::string_view g_scope_str{"sfHhbBa"}; //
bool           g_kill_thru_kludge{true};    // -k

// search for an article containing some pattern

ArtSearchResult art_search(std::string_view command, bool get_cmd, const std::function<void(ArticleNum)> &progress)
{
    return g_art_search.search_impl(command, get_cmd, progress);
}
