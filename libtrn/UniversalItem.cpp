/* UniversalItem.cpp
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#include <trn/UniversalItem.h>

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

// return a description of the article
// do this better later, like the code in sadesc.cpp
std::string UniversalItem::univ_article_desc() const
{
    const UniversalVirtualArticle &art = article();
    std::string                    from = art.from.empty() ? "<No Author> " : compress_from(art.from, 16);
    if (from.size() > 16)
    {
        from.resize(16);
    }

    std::string subject;
    if (art.subj.empty())
    {
        subject = "<No Subject>";
    }
    else if (art.subj.size() >= 4 && art.subj[0] == 'R' && art.subj[1] == 'e' //
             && art.subj[2] == ':' && art.subj[3] == ' ')
    {
        subject = ">";
        subject += art.subj.substr(4, 54);
    }
    else
    {
        subject = art.subj.substr(0, 55);
    }
    if (subject.size() > 55)
    {
        subject.resize(55);
    }

    std::string description = fmt::format("[{:3}] {:>16} {}", m_score, from, subject);
    for (char &ch : description)
    {
        if (ch == Ctl('h') || ch == '\t' || ch == '\n' || ch == '\r')
        {
            ch = ' ';
        }
    }
    if (description.size() > 70)
    {
        description.resize(70);
    }
    return description;
}

UniversalNewsgroup &UniversalItem::group()
{
    assert(std::holds_alternative<UniversalNewsgroup>(m_data));
    return std::get<UniversalNewsgroup>(m_data);
}

const UniversalNewsgroup &UniversalItem::group() const
{
    assert(std::holds_alternative<UniversalNewsgroup>(m_data));
    return std::get<UniversalNewsgroup>(m_data);
}

UniversalVirtualGroup &UniversalItem::vgroup()
{
    assert(std::holds_alternative<UniversalVirtualGroup>(m_data));
    return std::get<UniversalVirtualGroup>(m_data);
}

const UniversalVirtualGroup &UniversalItem::vgroup() const
{
    assert(std::holds_alternative<UniversalVirtualGroup>(m_data));
    return std::get<UniversalVirtualGroup>(m_data);
}

UniversalVirtualArticle &UniversalItem::article()
{
    assert(std::holds_alternative<UniversalVirtualArticle>(m_data));
    return std::get<UniversalVirtualArticle>(m_data);
}

const UniversalVirtualArticle &UniversalItem::article() const
{
    assert(std::holds_alternative<UniversalVirtualArticle>(m_data));
    return std::get<UniversalVirtualArticle>(m_data);
}

UniversalConfigFileData &UniversalItem::config_file()
{
    assert(std::holds_alternative<UniversalConfigFileData>(m_data));
    return std::get<UniversalConfigFileData>(m_data);
}

const UniversalConfigFileData &UniversalItem::config_file() const
{
    assert(std::holds_alternative<UniversalConfigFileData>(m_data));
    return std::get<UniversalConfigFileData>(m_data);
}

UniversalGroupMaskData &UniversalItem::group_mask()
{
    assert(std::holds_alternative<UniversalGroupMaskData>(m_data));
    return std::get<UniversalGroupMaskData>(m_data);
}

const UniversalGroupMaskData &UniversalItem::group_mask() const
{
    assert(std::holds_alternative<UniversalGroupMaskData>(m_data));
    return std::get<UniversalGroupMaskData>(m_data);
}

UniversalTextFile &UniversalItem::text_file()
{
    assert(std::holds_alternative<UniversalTextFile>(m_data));
    return std::get<UniversalTextFile>(m_data);
}

const UniversalTextFile &UniversalItem::text_file() const
{
    assert(std::holds_alternative<UniversalTextFile>(m_data));
    return std::get<UniversalTextFile>(m_data);
}

std::string &UniversalItem::debug_string()
{
    assert(std::holds_alternative<UniversalDebugData>(m_data));
    return std::get<UniversalDebugData>(m_data).text;
}

const std::string &UniversalItem::debug_string() const
{
    assert(std::holds_alternative<UniversalDebugData>(m_data));
    return std::get<UniversalDebugData>(m_data).text;
}

HelpLocation &UniversalItem::help_location()
{
    assert(std::holds_alternative<HelpLocation>(m_data));
    return std::get<HelpLocation>(m_data);
}

HelpLocation UniversalItem::help_location() const
{
    assert(std::holds_alternative<HelpLocation>(m_data));
    return std::get<HelpLocation>(m_data);
}

std::string_view UniversalItem::univ_key_help_mode_str() const
{
    switch (help_location())
    {
    case UHELP_PAGE:
        return "Article Pager Mode";

    case UHELP_ART:
        return "Article Display/Selection Mode";

    case UHELP_NG:
        return "Newsgroup Browse Mode";

    case UHELP_NGSEL:
        return "Newsgroup Selector";

    case UHELP_ADDSEL:
        return "Add-Newsgroup Selector";

    case UHELP_SUBS:
        return "Escape Substitutions";

    case UHELP_ARTSEL:
        return "Thread/Subject/Article Selector";

    case UHELP_MULTIRC:
        return "Newsrc Selector";

    case UHELP_OPTIONS:
        return "Option Selector";

    case UHELP_SCANART:
        return "Article Scan Mode";

    case UHELP_UNIV:
        return "Universal Selector";

    default:
        return {};
    }
}
