/* artsrch.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/artsrch.h>

#include <config/common.h>
#include <trn/artio.h>
#include <trn/bits.h>
#include <trn/cache.h>
#include <trn/CompiledRegex.h>
#include <trn/final.h>
#include <trn/head.h>
#include <trn/intrp.h>
#include <trn/kfile.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/ngstuff.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/rthread.h>
#include <trn/terminal.h>
#include <trn/trn.h>

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include <string_view>



ArticleSearchContext   g_art_search;
const std::string_view g_scope_str{"sfHhbBa"}; //
bool           g_kill_thru_kludge{true};    // -k

// search for an article containing some pattern

ArtSearchResult art_search(std::string_view command, bool get_cmd, const std::function<void(ArticleNum)> &progress)
{
    return g_art_search.search_impl(command, get_cmd, progress);
}
