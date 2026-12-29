/* trn/ngsrch.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TRN_NGSRCH_H
#define TRN_NGSRCH_H

#include <trn/NewsgroupSearchContext.h>

#include <string_view>

struct NewsgroupData;

extern NewsgroupSearchContext g_ng_search;

std::string_view newsgroup_comp(CompiledRegex &compex, std::string_view pattern, bool re, bool fold);

#endif
