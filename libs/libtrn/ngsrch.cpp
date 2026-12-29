/* ngsrch.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson

#include <trn/ngsrch.h>

#include <config/common.h>
#include <trn/addng.h>
#include <trn/CompiledRegex.h>
#include <trn/final.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/ngstuff.h>
#include <trn/rcln.h>
#include <trn/rcstuff.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/terminal.h>

#include <fmt/format.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include <string_view>

NewsgroupSearchContext g_ng_search;

std::string_view newsgroup_comp(CompiledRegex &compex, std::string_view pattern, bool re, bool fold)
{
    if (pattern.empty())
    {
        if (!compex.compile("", re, fold).empty())
        {
            return "No previous search pattern";
        }
        return {}; // reuse old pattern
    }

    std::string ng_pattern;
    for (const char ch : pattern)
    {
        if (ch == '.')
        {
            ng_pattern.push_back('\\');
            ng_pattern.push_back(ch);
        }
        else if (ch == '?')
        {
            ng_pattern.push_back('.');
        }
        else if (ch == '*')
        {
            ng_pattern.push_back('.');
            ng_pattern.push_back(ch);
        }
        else
        {
            ng_pattern.push_back(ch);
        }
    }
    return compex.compile(ng_pattern, re, fold);
}
