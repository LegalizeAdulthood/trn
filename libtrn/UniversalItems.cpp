/* UniversalItems.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/UniversalItems.h>

#include <algorithm>
#include <cassert>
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
#include <trn/final.h>
#include <trn/head.h>
#include <trn/help.h>
#include <trn/ng.h>
#include <trn/ngdata.h>
#include <trn/rcstuff.h>
#include <trn/rt-page.h>
#include <trn/rt-select.h>
#include <trn/rt-util.h>
#include <trn/score.h>
#include <trn/string-algos.h>
#include <trn/terminal.h>
#include <trn/trn.h>
#include <trn/univ.h>
#include <trn/url.h>
#include <trn/util.h>
#include <util/env.h>
#include <util/util2.h>
#include <utility>

namespace fs = std::filesystem;

UniversalItems::UniversalItems(UniversalItem *first) :
    m_first{g_univ.position(first)}
{
}

UniversalItemIterator UniversalItems::begin() const
{
    return UniversalItemIterator{m_first < g_univ.items.size() ? &g_univ.items[m_first] : nullptr};
}

UniversalItemIterator UniversalItems::end() const
{
    return UniversalItemIterator{nullptr};
}
