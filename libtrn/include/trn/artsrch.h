/* trn/artsrch.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_ARTSRCH_H
#define TRN_ARTSRCH_H

#include <trn/ArticleSearchContext.h>
#include <trn/head.h>

#include <functional>
#include <string>
#include <string_view>

extern ArticleSearchContext   g_art_search;
extern const std::string_view g_scope_str; //
extern bool           g_kill_thru_kludge; // -k

ArtSearchResult art_search(std::string_view command, bool get_cmd,
                           const std::function<void(ArticleNum)> &progress = {});

#endif
